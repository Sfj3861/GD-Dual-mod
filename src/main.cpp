#include <Geode/Geode.hpp>
#include "dual/SecondarySimulation.hpp"

using namespace geode::prelude;

// Compile-time guard: the independent simulation pair must remain part of
// the Android build even while the engine bridge is being developed.
static_assert(sizeof(gddual::DualSimulationPair) > 0);

$on_mod(Loaded) {
    const bool enabled = Mod::get()->getSettingValue<bool>("activate");
    const bool secondView = Mod::get()->getSettingValue<bool>("second_view");
    const int originalScale = Mod::get()->getSettingValue<int>("original_scale");
    const int cloneScale = Mod::get()->getSettingValue<int>("clone_scale");

    log::info("GD Dual loaded (Android64 / GD 2.2091).");
    log::info("Activation setting: {}", enabled ? "enabled" : "disabled");
    log::info("Configured uniform render scales: original={}%, clone={}%.", originalScale, cloneScale);
    log::info(
        "Independent simulation core: compiled (two isolated states, "
        "fixed-step update, shared jump input)."
    );

    if (secondView) {
        log::warn(
            "Second view requested, but the prototype is not connected to "
            "Geometry Dash level loading, rendering, or touch hooks yet. "
            "No visual mirror will be drawn."
        );
    }

    log::info(
        "Runtime: one GD process. The secondary simulation owns separate "
        "player, clock, camera, collision, death, and completion state."
    );
}
