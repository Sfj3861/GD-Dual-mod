#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    struct GDDualLayout {
        float width;
        float height;
        float left;
        float bottom;
        bool sideBySide;
    };

    GDDualLayout calculateLayout(CCSize size) {
        const bool landscape = size.width >= size.height;
        if (landscape) {
            return { size.width / 2.f, size.height, 0.f, 0.f, true };
        }
        return { size.width, size.height / 2.f, 0.f, size.height / 2.f, false };
    }

    void logDisplaySize(CCSize size, const char* stage) {
        if (size.width <= 0.f || size.height <= 0.f) return;
        const float ratio = size.width / size.height;
        log::info(
            "GD Dual: {} display {}x{} (aspect {:.3f}:1, {}).",
            stage,
            static_cast<int>(size.width),
            static_cast<int>(size.height),
            ratio,
            ratio >= 1.f ? "landscape" : "portrait"
        );
    }
}

// Detect the display as soon as Geode loads. The dimensions are checked
// again when gameplay starts because the GL view may not exist yet here.
$on_mod(Loaded) {
    auto director = CCDirector::get();
    if (director) {
        logDisplaySize(director->getWinSize(), "Geode startup");
    }
}

class GDDualLevelLoader : public CCNode, public LevelDownloadDelegate {
public:
    static GDDualLevelLoader* create(int levelID) {
        auto ret = new GDDualLevelLoader();
        if (ret->init(levelID)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    ~GDDualLevelLoader() override {
        auto manager = GameLevelManager::sharedState();
        restoreDelegate();
        if (m_loadedLevel) m_loadedLevel->release();
    }

    void levelDownloadFinished(GJGameLevel* level) override {
        restoreDelegate();
        if (!level) {
            log::error("GD Dual: alternate level download returned no level.");
            return;
        }
        if (m_loadedLevel) m_loadedLevel->release();
        m_loadedLevel = level;
        m_loadedLevel->retain();
        log::info("GD Dual: alternate level {} downloaded successfully ({}).",
            m_requestedLevelID, level->m_levelName);
        // This stage fetches and caches the alternate data. It does not yet
        // create a second PlayLayer or replace the active gameplay scene.
    }

    void levelDownloadFailed(int response) override {
        restoreDelegate();
        log::error("GD Dual: could not download alternate level {} (response {}).",
            m_requestedLevelID, response);
    }

private:
    int m_requestedLevelID = 0;
    LevelDownloadDelegate* m_previousDelegate = nullptr;
    GJGameLevel* m_loadedLevel = nullptr;

    void restoreDelegate() {
        auto manager = GameLevelManager::sharedState();
        if (manager && manager->m_levelDownloadDelegate == this) {
            manager->m_levelDownloadDelegate = m_previousDelegate;
        }
    }

    bool init(int levelID) {
        if (!CCNode::init() || levelID <= 0) return false;
        m_requestedLevelID = levelID;
        auto manager = GameLevelManager::sharedState();
        if (!manager) return false;
        m_previousDelegate = manager->m_levelDownloadDelegate;
        manager->m_levelDownloadDelegate = this;
        manager->downloadLevel(levelID, false, 0);
        log::info("GD Dual: requesting alternate level {}.", levelID);
        return true;
    }
};

class $modify(GDDualPlayLayer, PlayLayer) {
    struct Fields {
        CCRenderTexture* renderTexture = nullptr;
        CCSprite* leftView = nullptr;
        CCSprite* rightView = nullptr;
        CCNode* overlay = nullptr;
        CCSize capturedSize = { 0.f, 0.f };
        GDDualLevelLoader* levelLoader = nullptr;
        bool alternateRequested = false;

        ~Fields() {
            if (renderTexture) {
                renderTexture->release();
            }
        }
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto mod = Mod::get();
        if (!mod->getSettingValue<bool>("activate")) return;
        if (!mod->getSettingValue<bool>("second_view")) return;
        if (!this->getParent() || m_fields->overlay) return;

        auto director = CCDirector::get();
        if (!director) return;

        auto winSize = director->getWinSize();
        if (winSize.width <= 0.f || winSize.height <= 0.f) return;

        logDisplaySize(winSize, "gameplay");

        // Match the loaded level against up to 30 configurable pairs.
        // This downloads the alternate level data only; a second PlayLayer
        // and its independent renderer are still a separate implementation task.
        if (!m_fields->alternateRequested && m_level) {
            for (int i = 1; i <= 30; ++i) {
                auto suffix = fmt::format("{:02}", i);
                auto sourceKey = fmt::format("origen_{}", suffix);
                auto alternateKey = fmt::format("alternativa_{}", suffix);
                const int sourceID = mod->getSettingValue<int>(sourceKey);
                const int alternateID = mod->getSettingValue<int>(alternateKey);
                if (sourceID > 0 && alternateID > 0 && m_level->m_levelID == sourceID) {
                    m_fields->alternateRequested = true;
                    m_fields->levelLoader = GDDualLevelLoader::create(alternateID);
                    if (m_fields->levelLoader) {
                        this->getParent()->addChild(m_fields->levelLoader);
                        log::info("GD Dual: pair {} matched ({} -> {}); alternate download requested.",
                            i, sourceID, alternateID);
                    }
                    break;
                }
            }
        }

        if (!createDualPresentation(winSize)) return;

        this->getParent()->addChild(m_fields->overlay);
        this->schedule(schedule_selector(GDDualPlayLayer::updateDualViews));
        log::info("GD Dual: full-frame dual presentation initialized.");
    }

    bool createDualPresentation(CCSize winSize) {
        const auto layout = calculateLayout(winSize);
        const int textureWidth = std::max(1, static_cast<int>(std::ceil(winSize.width)));
        const int textureHeight = std::max(1, static_cast<int>(std::ceil(winSize.height)));

        m_fields->renderTexture = CCRenderTexture::create(textureWidth, textureHeight);
        if (!m_fields->renderTexture) {
            log::error("GD Dual: could not create the gameplay render texture.");
            return false;
        }
        m_fields->renderTexture->retain();
        m_fields->capturedSize = winSize;

        auto texture = m_fields->renderTexture->getSprite()->getTexture();
        m_fields->leftView = CCSprite::createWithTexture(texture);
        m_fields->rightView = CCSprite::createWithTexture(texture);
        if (!m_fields->leftView || !m_fields->rightView) {
            log::error("GD Dual: could not create both view sprites.");
            return false;
        }

        m_fields->leftView->setFlipY(true);
        m_fields->rightView->setFlipY(true);

        m_fields->overlay = CCNode::create();
        m_fields->overlay->setContentSize(winSize);
        m_fields->overlay->setAnchorPoint({ 0.f, 0.f });
        m_fields->overlay->setPosition({ 0.f, 0.f });
        m_fields->overlay->setZOrder(200000);
        m_fields->overlay->setID("gd-dual-split-screen"_spr);

        auto leftPanel = CCLayerColor::create({ 8, 10, 16, 255 });
        leftPanel->setContentSize({ layout.width, layout.height });
        leftPanel->setPosition({ layout.left, layout.bottom });
        m_fields->overlay->addChild(leftPanel, 0);

        auto rightPanel = CCLayerColor::create({ 8, 10, 16, 255 });
        if (layout.sideBySide) {
            rightPanel->setContentSize({ layout.width, layout.height });
            rightPanel->setPosition({ layout.width, 0.f });
        } else {
            rightPanel->setContentSize({ layout.width, layout.height });
            rightPanel->setPosition({ 0.f, 0.f });
            leftPanel->setPosition({ 0.f, layout.height });
        }
        m_fields->overlay->addChild(rightPanel, 0);

        auto separator = CCLayerColor::create({ 55, 60, 70, 255 });
        if (layout.sideBySide) {
            separator->setContentSize({ 2.f, layout.height });
            separator->setPosition({ layout.width - 1.f, 0.f });
        } else {
            separator->setContentSize({ layout.width, 2.f });
            separator->setPosition({ 0.f, layout.height - 1.f });
        }
        m_fields->overlay->addChild(separator, 1);

        // Fit the complete captured frame into each panel. This preserves
        // the original aspect ratio and never crops or stretches gameplay.
        const float scale = std::min(
            layout.width / winSize.width,
            layout.height / winSize.height
        );

        auto placeView = [&](CCSprite* sprite, float x, float y) {
            sprite->setScale(scale);
            sprite->setPosition({ x, y });
            m_fields->overlay->addChild(sprite, 2);
        };

        if (layout.sideBySide) {
            placeView(m_fields->leftView, layout.width / 2.f, layout.height / 2.f);
            placeView(m_fields->rightView, layout.width * 1.5f, layout.height / 2.f);
        } else {
            placeView(m_fields->leftView, layout.width / 2.f, layout.height * 1.5f);
            placeView(m_fields->rightView, layout.width / 2.f, layout.height / 2.f);
        }

        return true;
    }

    void updateDualViews(float) {
        if (!m_fields->renderTexture || !m_fields->overlay) return;

        auto director = CCDirector::get();
        auto scene = director ? director->m_pRunningScene : nullptr;
        if (!scene) return;

        // If the device changes orientation or the game view is resized,
        // rebuild the presentation using the new full display dimensions.
        const auto currentSize = director->getWinSize();
        if (std::abs(currentSize.width - m_fields->capturedSize.width) > 1.f ||
            std::abs(currentSize.height - m_fields->capturedSize.height) > 1.f) {
            log::info("GD Dual: display size changed; rebuilding both views.");
            m_fields->overlay->removeFromParentAndCleanup(true);
            m_fields->overlay = nullptr;
            m_fields->leftView = nullptr;
            m_fields->rightView = nullptr;
            m_fields->renderTexture->release();
            m_fields->renderTexture = nullptr;

            if (!createDualPresentation(currentSize)) {
                this->unschedule(schedule_selector(GDDualPlayLayer::updateDualViews));
                return;
            }
            this->getParent()->addChild(m_fields->overlay);
        }

        // Hide our presentation while capturing to avoid recursive feedback.
        m_fields->overlay->setVisible(false);
        m_fields->renderTexture->beginWithClear(0.f, 0.f, 0.f, 1.f);
        scene->visit();
        m_fields->renderTexture->end();
        m_fields->overlay->setVisible(true);
    }
};
