#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(GDDualMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        if (!Mod::get()->getSettingValue<bool>("enabled")) {
            return true;
        }

        auto bottomMenu = this->getChildByID("bottom-menu");
        if (!bottomMenu) {
            log::warn("GD Dual: could not find the main-menu bottom-menu node.");
            return true;
        }

        auto label = CCLabelBMFont::create("DUAL", "bigFont.fnt");
        if (!label) {
            log::warn("GD Dual: could not create the menu button label.");
            return true;
        }

        label->setScale(0.45f);

        auto button = CCMenuItemLabel::create(
            label,
            this,
            menu_selector(GDDualMenuLayer::onGDDual)
        );

        if (!button) {
            log::warn("GD Dual: could not create the menu button.");
            return true;
        }

        button->setID("gd-dual-open"_spr);
        bottomMenu->addChild(button);
        bottomMenu->updateLayout();

        log::info("GD Dual EXP-01 initialized.");
        return true;
    }

    void onGDDual(CCObject*) {
        FLAlertLayer::create(
            "GD Dual · EXP-01",
            "The experimental Geode prototype is loaded.\n\n"
            "Current milestone: verify the Android build and create a safe "
            "secondary-rendering proof of concept.\n\n"
            "No second game instance or second level renderer is implemented yet.",
            "Close"
        )->show();
    }
};
