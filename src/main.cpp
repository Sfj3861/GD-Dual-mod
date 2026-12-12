#include <Geode/Geode.hpp>
#include <Geode/modify/CCScene.hpp>
#include <Geode/modify/CCTouch.hpp>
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
        if (landscape) return { size.width / 2.f, size.height, 0.f, 0.f, true };
        return { size.width, size.height / 2.f, 0.f, size.height / 2.f, false };
    }


    CCPoint mapSplitTouchPoint(CCPoint point) {
        auto mod = Mod::get();
        auto director = CCDirector::get();
        if (!mod || !director ||
            !mod->getSettingValue<bool>("activate") ||
            !mod->getSettingValue<bool>("second_view")) return point;

        const auto size = director->getWinSize();
        if (size.width <= 0.f || size.height <= 0.f) return point;

        // The captured image is displayed at half scale in each viewport.
        // Convert the visible point back into the original full-screen
        // coordinate system so existing GD controls keep their exact layout.
        if (size.width >= size.height) {
            const float halfWidth = size.width * 0.5f;
            point.x = point.x < halfWidth
                ? point.x * 2.f
                : (point.x - halfWidth) * 2.f;
            point.y = (point.y - size.height * 0.25f) * 2.f;
        } else {
            point.x = (point.x - size.width * 0.25f) * 2.f;
            point.y = point.y >= size.height * 0.5f
                ? (point.y - size.height * 0.5f) * 2.f
                : point.y * 2.f;
        }
        return point;
    }

    void logDisplaySize(CCSize size, const char* stage) {
        if (size.width <= 0.f || size.height <= 0.f) return;
        log::info("GD Dual: {} display {}x{} ({}).", stage,
            static_cast<int>(size.width), static_cast<int>(size.height),
            size.width >= size.height ? "landscape" : "portrait");
    }
}

class GDDualScenePresentation : public CCNode {
public:
    static GDDualScenePresentation* create(CCScene* scene) {
        if (!scene) return nullptr;
        auto ret = new GDDualScenePresentation();
        if (ret->initWithScene(scene)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    ~GDDualScenePresentation() override {
        if (m_renderTexture) m_renderTexture->release();
    }

    bool initWithScene(CCScene* scene) {
        if (!CCNode::init()) return false;
        m_scene = scene;
        auto director = CCDirector::get();
        if (!director) return false;
        auto size = director->getWinSize();
        if (!createPresentation(size)) return false;
        this->schedule(schedule_selector(GDDualScenePresentation::updatePresentation));
        return true;
    }

private:
    CCScene* m_scene = nullptr;
    CCRenderTexture* m_renderTexture = nullptr;
    CCSprite* m_leftView = nullptr;
    CCSprite* m_rightView = nullptr;
    CCSize m_capturedSize = { 0.f, 0.f };

    bool createPresentation(CCSize winSize) {
        if (winSize.width <= 0.f || winSize.height <= 0.f) return false;
        const auto layout = calculateLayout(winSize);
        const int tw = std::max(1, static_cast<int>(std::ceil(winSize.width)));
        const int th = std::max(1, static_cast<int>(std::ceil(winSize.height)));

        m_renderTexture = CCRenderTexture::create(tw, th);
        if (!m_renderTexture) return false;
        m_renderTexture->retain();
        m_capturedSize = winSize;

        auto texture = m_renderTexture->getSprite()->getTexture();
        m_leftView = CCSprite::createWithTexture(texture);
        m_rightView = CCSprite::createWithTexture(texture);
        if (!m_leftView || !m_rightView) return false;
        m_leftView->setFlipY(true);
        m_rightView->setFlipY(true);

        this->setContentSize(winSize);
        this->setAnchorPoint({ 0.f, 0.f });
        this->setPosition({ 0.f, 0.f });
        this->setZOrder(200000);
        this->setID("gd-dual-split-screen"_spr);

        auto leftPanel = CCLayerColor::create({ 8, 10, 16, 255 });
        leftPanel->setContentSize({ layout.width, layout.height });
        leftPanel->setPosition({ layout.left, layout.bottom });
        this->addChild(leftPanel, 0);

        auto rightPanel = CCLayerColor::create({ 8, 10, 16, 255 });
        rightPanel->setContentSize({ layout.width, layout.height });
        rightPanel->setPosition(layout.sideBySide
            ? CCPoint{ layout.width, 0.f } : CCPoint{ 0.f, 0.f });
        this->addChild(rightPanel, 0);
        if (!layout.sideBySide) leftPanel->setPosition({ 0.f, layout.height });

        auto separator = CCLayerColor::create({ 55, 60, 70, 255 });
        separator->setContentSize(layout.sideBySide
            ? CCSize{ 2.f, layout.height } : CCSize{ layout.width, 2.f });
        separator->setPosition(layout.sideBySide
            ? CCPoint{ layout.width - 1.f, 0.f }
            : CCPoint{ 0.f, layout.height - 1.f });
        this->addChild(separator, 1);

        const float scale = std::min(layout.width / winSize.width,
                                     layout.height / winSize.height);
        m_leftView->setScale(scale);
        m_rightView->setScale(scale);
        m_leftView->setPosition(layout.sideBySide
            ? CCPoint{ layout.width / 2.f, layout.height / 2.f }
            : CCPoint{ layout.width / 2.f, layout.height * 1.5f });
        m_rightView->setPosition(layout.sideBySide
            ? CCPoint{ layout.width * 1.5f, layout.height / 2.f }
            : CCPoint{ layout.width / 2.f, layout.height / 2.f });
        this->addChild(m_leftView, 2);
        this->addChild(m_rightView, 2);
        return true;
    }

    void updatePresentation(float) {
        auto mod = Mod::get();
        if (!mod || !mod->getSettingValue<bool>("activate") ||
            !mod->getSettingValue<bool>("second_view")) {
            this->setVisible(false);
            return;
        }
        this->setVisible(true);
        auto director = CCDirector::get();
        if (!director || !m_scene || !m_renderTexture) return;

        const auto size = director->getWinSize();
        if (std::abs(size.width - m_capturedSize.width) > 1.f ||
            std::abs(size.height - m_capturedSize.height) > 1.f) {
            this->removeAllChildrenWithCleanup(true);
            m_leftView = nullptr;
            m_rightView = nullptr;
            m_renderTexture->release();
            m_renderTexture = nullptr;
            if (!createPresentation(size)) {
                this->unschedule(schedule_selector(GDDualScenePresentation::updatePresentation));
                return;
            }
        }

        this->setVisible(false);
        m_renderTexture->beginWithClear(0.f, 0.f, 0.f, 1.f);
        m_scene->visit();
        m_renderTexture->end();
        this->setVisible(true);
    }
};

// Install the split presentation on every scene, including the first menu scene.
// This makes it independent of PlayLayer and therefore active before a level opens.
class $modify(GDDualScene, CCScene) {
    void onEnter() {
        CCScene::onEnter();
        auto mod = Mod::get();
        if (!mod || !mod->getSettingValue<bool>("activate") ||
            !mod->getSettingValue<bool>("second_view")) return;
        if (this->getChildByID("gd-dual-split-screen"_spr)) return;

        auto presentation = GDDualScenePresentation::create(this);
        if (presentation) {
            this->addChild(presentation, 200000);
            logDisplaySize(CCDirector::get()->getWinSize(), "scene entered");
        }
    }
};

};

// Map touch coordinates from either half-screen viewport back to the
// original full-screen coordinates used by Geometry Dash hit testing.
class $modify(GDDualTouch, CCTouch) {
    CCPoint getLocation() const {
        return mapSplitTouchPoint(CCTouch::getLocation());
    }

    CCPoint getPreviousLocation() const {
        return mapSplitTouchPoint(CCTouch::getPreviousLocation());
    }

    CCPoint getStartLocation() const {
        return mapSplitTouchPoint(CCTouch::getStartLocation());
    }

    CCPoint getDelta() const {
        auto delta = CCTouch::getDelta();
        auto mod = Mod::get();
        auto director = CCDirector::get();
        if (!mod || !director ||
            !mod->getSettingValue<bool>("activate") ||
            !mod->getSettingValue<bool>("second_view")) return delta;
        return { delta.x * 2.f, delta.y * 2.f };
    }
};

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
        if (manager && manager->m_levelDownloadDelegate == this)
            manager->m_levelDownloadDelegate = m_previousDelegate;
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
        GDDualLevelLoader* levelLoader = nullptr;
        bool alternateRequested = false;
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        auto mod = Mod::get();
        if (!mod || !mod->getSettingValue<bool>("activate") || !m_level) return;
        if (m_fields->alternateRequested) return;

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
};
