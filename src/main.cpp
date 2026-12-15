#include <Geode/Geode.hpp>
#include "dual/SecondarySimulation.hpp"
#include "dual/SecondaryRenderBridge.hpp"

using namespace geode::prelude;

static_assert(sizeof(gddual::DualSimulationPair) > 0);

$on_mod(Loaded) {
    const bool enabled = Mod::get()->getSettingValue<bool>("activate");
    const bool secondView = Mod::get()->getSettingValue<bool>("second_view");
    const int originalScale = Mod::get()->getSettingValue<int>("original_scale");
    const int cloneScale = Mod::get()->getSettingValue<int>("clone_scale");

    log::info("GD Dual loaded (Android64 / GD 2.2091).");
    log::info("Activation setting: {}", enabled ? "enabled" : "disabled");
    log::info("Configured uniform render scales: original={}%, clone={}%.", originalScale, cloneScale);
    log::info("Independent simulation core: compiled (two isolated states, fixed-step update, shared jump input).");

    if (enabled && secondView) {
        if (gddual::SecondaryRenderBridge::install()) {
            log::info("Secondary Cocos2d overlay installed; waiting for decoded level data.");
        } else {
            log::error("Could not install the secondary Cocos2d overlay.");
        }
    } else if (secondView) {
        log::warn("Second view is selected but GD Dual is disabled.");
    }

    log::info(
        "The overlay renders SecondarySimulation snapshots only. It does not mirror "
        "the active PlayLayer or create a second PlayLayer."
    );
}
