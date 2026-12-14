#include <Geode/Geode.hpp>

using namespace geode::prelude;

// GD Dual must not create a second Geometry Dash process or pretend that a
// mirrored framebuffer is a second game. Android 2.2091 does not expose the
// stock PlayLayer factory/initializer through the generated bindings, so the
// secondary side must be implemented as an in-process lightweight runtime.
//
// Until that runtime can load, update and render its own level safely, keep
// the normal GD render loop completely untouched.

$on_mod(Loaded) {
    const bool enabled = Mod::get()->getSettingValue<bool>("activate");
    const bool secondView = Mod::get()->getSettingValue<bool>("second_view");

    log::info("GD Dual loaded (Android64 / GD 2.2091).");
    log::info("Activation setting: {}", enabled ? "enabled" : "disabled");

    if (secondView) {
        log::warn(
            "Second view was requested, but no independent Android simulation "
            "is available yet. Refusing to draw a visual mirror."
        );
    }

    log::info(
        "Runtime strategy: one GD process, one normal engine loop, "
        "shared assets where safe, and a lightweight secondary simulation."
    );
}
