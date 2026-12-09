#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>

using namespace geode::prelude;

class $modify(GDDualMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (!Mod::get()->getSettingValue<bool>("enabled")) return true;

        auto bottomMenu = this->getChildByID("bottom-menu");
        if (!bottomMenu) {
            log::warn("GD Dual: could not find the main-menu bottom-menu node.");
            return true;
        }

        auto label = CCLabelBMFont::create("DUAL", "bigFont.fnt");
        if (!label) return true;
        label->setScale(0.45f);

        auto button = CCMenuItemLabel::create(
            label, this, menu_selector(GDDualMenuLayer::onGDDual)
        );
        if (!button) return true;

        button->setID("gd-dual-open"_spr);
        bottomMenu->addChild(button);
        bottomMenu->updateLayout();
        log::info("GD Dual EXP-02 initialized.");
        return true;
    }

    void onGDDual(CCObject*) {
        FLAlertLayer::create(
            "GD Dual · EXP-02",
            "The duplicate-view experiment is enabled when you enter a level.\n\n"
            "A second live image of the same gameplay is shown in a small panel. "
            "Both views use the same PlayLayer and the same simulation.",
            "Close"
        )->show();
    }
};

class $modify(GDDualPlayLayer, PlayLayer) {
    struct Fields {
        CCRenderTexture* m_renderTexture = nullptr;
        CCSprite* m_renderTo = nullptr;
        CCNode* m_container = nullptr;

        ~Fields() {
            if (m_renderTexture) m_renderTexture->release();
        }
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        if (m_fields->m_renderTexture || !this->getParent()) return;

        auto winSize = CCDirector::get()->getWinSize();
        int width = std::max(1, static_cast<int>(winSize.width));
        int height = std::max(1, static_cast<int>(winSize.height));

        m_fields->m_renderTexture = CCRenderTexture::create(width, height);
        if (!m_fields->m_renderTexture) {
            log::error("GD Dual: failed to create the secondary render texture.");
            return;
        }
        m_fields->m_renderTexture->retain();

        m_fields->m_renderTo = CCSprite::createWithTexture(
            m_fields->m_renderTexture->getSprite()->getTexture()
        );
        if (!m_fields->m_renderTo) {
            log::error("GD Dual: failed to create the secondary view sprite.");
            return;
        }
        m_fields->m_renderTo->setFlipY(true);
        m_fields->m_renderTo->setScale(0.40f);

        auto scaledSize = m_fields->m_renderTo->getScaledContentSize();
        auto panelSize = CCSize(scaledSize.width + 16.f, scaledSize.height + 30.f);

        m_fields->m_container = CCNode::create();
        m_fields->m_container->setContentSize(panelSize);
        m_fields->m_container->setAnchorPoint({0.f, 0.f});
        m_fields->m_container->setPosition({
            12.f, winSize.height - panelSize.height - 12.f
        });
        m_fields->m_container->setZOrder(200000);
        m_fields->m_container->setID("gd-dual-second-view"_spr);

        auto background = CCLayerColor::create({18, 22, 30, 235});
        background->setContentSize(panelSize);
        background->setAnchorPoint({0.f, 0.f});
        background->setPosition({0.f, 0.f});
        m_fields->m_container->addChild(background, 0);

        m_fields->m_renderTo->setPosition({
            panelSize.width / 2.f, panelSize.height / 2.f - 7.f
        });
        m_fields->m_container->addChild(m_fields->m_renderTo, 1);

        auto title = CCLabelBMFont::create("VIEW 2", "bigFont.fnt");
        if (title) {
            title->setScale(0.28f);
            title->setPosition({panelSize.width / 2.f, panelSize.height - 12.f});
            m_fields->m_container->addChild(title, 2);
        }

        this->getParent()->addChild(m_fields->m_container);
        m_fields->m_renderTo->schedule(schedule_selector(GDDualPlayLayer::updateSecondView));
        log::info("GD Dual: secondary live view created.");
    }

    void updateSecondView(float) {
        if (!m_fields->m_renderTexture || !m_fields->m_container || !m_fields->m_renderTo) return;

        auto director = CCDirector::get();
        auto scene = director ? director->m_pRunningScene : nullptr;
        if (!scene) return;

        // Hide the preview during capture to prevent recursive feedback.
        m_fields->m_container->setVisible(false);
        m_fields->m_renderTexture->beginWithClear(0.f, 0.f, 0.f, 1.f);
        scene->visit();
        m_fields->m_renderTexture->end();
        m_fields->m_container->setVisible(true);

        m_fields->m_renderTo->setTexture(
            m_fields->m_renderTexture->getSprite()->getTexture()
        );
    }
};
