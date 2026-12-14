#include <Geode/Geode.hpp>

using namespace geode::prelude;

// Performance-first baseline.
//
// The previous implementation copied the complete framebuffer to a texture
// every frame and drew that same image twice. It was only a visual mirror,
// not a second gameplay simulation, and it added GPU bandwidth + draw calls.
// Keep the render loop untouched until a genuine secondary simulation exists.

$on_mod(Loaded) {
    log::info(
        "GD Dual: performance-first baseline loaded. "
        "No per-frame rendering hook or framebuffer copy is active."
    );
    log::warn(
        "GD Dual: independent Android PlayLayer creation is not implemented; "
        "the visual mirror has deliberately been removed."
    );
}
