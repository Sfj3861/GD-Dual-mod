#include <Geode/Geode.hpp>

using namespace geode::prelude;

// The experimental global framebuffer renderer has been disabled.
//
// On Geometry Dash 2.2091 Android, the previous post-draw hook could leave
// the game's presented frame black. Until the Android presentation pipeline
// is verified, GD Dual deliberately does not hook CCDirector::drawScene,
// alter the framebuffer, or intercept touch input.
//
// This keeps the original Geometry Dash rendering and controls untouched.
// The split-screen and touch adaptation settings remain available in the
// configuration, but they are intentionally inactive in this safety build.

$on_mod(Loaded) {
    log::info("GD Dual: modo seguro activo; renderizado y entrada originales preservados.");
}
