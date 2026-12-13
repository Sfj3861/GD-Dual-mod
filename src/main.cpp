#include <Geode/Geode.hpp>

using namespace geode::prelude;

// Safe diagnostic build:
// The previous experimental compositor copied and cleared the active
// framebuffer from CCDirector::drawScene. On Android this can target the
// wrong framebuffer and leave the game displaying a black frame.
// Keep the mod loadable while the rendering integration is redesigned.
$on_mod(Loaded) {
    log::info("GD Dual: safe diagnostic mode loaded; experimental framebuffer composition is disabled.");
}
