#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>

using namespace geode::prelude;

// First implementation milestone:
// two side-by-side presentations of the same captured PlayLayer scene.
// This does NOT yet instantiate or simulate a second level.
class $modify(GDDualPlayLayer, PlayLayer) {
    struct Fields {
        CCRenderTexture* renderTexture = nullptr;
        CCSprite* leftView = nullptr;
        CCSprite* rightView = nullptr;
        CCNode* overlay = nullptr;

        ~Fields() {
            if (renderTexture) {
                renderTexture->release();
            }
        }
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto mod = Mod::get();
        if (!mod->getSettingValue<bool>("enabled")) return;
        if (!mod->getSettingValue<bool>("second_view")) return;
        if (!this->getParent() || m_fields->overlay) return;

        auto winSize = CCDirector::get()->getWinSize();
        const float panelWidth = winSize.width / 2.f;
        const float panelHeight = winSize.height * 0.72f;
        const float controlsHeight = winSize.height - panelHeight;

        const int textureWidth = std::max(1, static_cast<int>(winSize.width));
        const int textureHeight = std::max(1, static_cast<int>(winSize.height));

        m_fields->renderTexture = CCRenderTexture::create(textureWidth, textureHeight);
        if (!m_fields->renderTexture) {
            log::error("GD Dual: could not create the gameplay render texture.");
            return;
        }
        m_fields->renderTexture->retain();

        auto texture = m_fields->renderTexture->getSprite()->getTexture();
        m_fields->leftView = CCSprite::createWithTexture(texture);
        m_fields->rightView = CCSprite::createWithTexture(texture);
        if (!m_fields->leftView || !m_fields->rightView) {
            log::error("GD Dual: could not create both view sprites.");
            return;
        }

        m_fields->leftView->setFlipY(true);
        m_fields->rightView->setFlipY(true);

        m_fields->overlay = CCNode::create();
        m_fields->overlay->setContentSize(winSize);
        m_fields->overlay->setAnchorPoint({0.f, 0.f});
        m_fields->overlay->setPosition({0.f, 0.f});
        m_fields->overlay->setZOrder(200000);
        m_fields->overlay->setID("gd-dual-split-screen"_spr);

        // Only cover the gameplay region. The original bottom control area
        // remains visible and interactive beneath the two previews.
        auto leftPanel = CCLayerColor::create({8, 10, 16, 255});
        leftPanel->setContentSize({panelWidth, panelHeight});
        leftPanel->setPosition({0.f, controlsHeight});
        m_fields->overlay->addChild(leftPanel, 0);

        auto rightPanel = CCLayerColor::create({8, 10, 16, 255});
        rightPanel->setContentSize({panelWidth, panelHeight});
        rightPanel->setPosition({panelWidth, controlsHeight});
        m_fields->overlay->addChild(rightPanel, 0);

        auto separator = CCLayerColor::create({55, 60, 70, 255});
        separator->setContentSize({2.f, panelHeight});
        separator->setPosition({panelWidth - 1.f, controlsHeight});
        m_fields->overlay->addChild(separator, 1);

        const float scale = std::min(
            panelWidth / winSize.width,
            panelHeight / winSize.height
        );
        auto placeView = [&](CCSprite* sprite, float centerX) {
            sprite->setScale(scale);
            sprite->setPosition({
                centerX,
                controlsHeight + panelHeight / 2.f
            });
            m_fields->overlay->addChild(sprite, 2);
        };

        placeView(m_fields->leftView, panelWidth / 2.f);
        placeView(m_fields->rightView, panelWidth * 1.5f);

        this->getParent()->addChild(m_fields->overlay);
        this->schedule(schedule_selector(GDDualPlayLayer::updateDualViews));
        log::info("GD Dual: split-screen duplicate-view layout initialized.");
    }

    void updateDualViews(float) {
        if (!m_fields->renderTexture || !m_fields->overlay) return;

        auto director = CCDirector::get();
        auto scene = director ? director->m_pRunningScene : nullptr;
        if (!scene) return;

        // Hide our own presentation while capturing to avoid feedback.
        m_fields->overlay->setVisible(false);
        m_fields->renderTexture->beginWithClear(0.f, 0.f, 0.f, 1.f);
        scene->visit();
        m_fields->renderTexture->end();
        m_fields->overlay->setVisible(true);
    }
};
