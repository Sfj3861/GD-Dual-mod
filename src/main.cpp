#include <Geode/Geode.hpp>

using namespace geode::prelude;

// GD Dual is being developed in phases. The first target is a global
// presentation split that applies to every Geometry Dash scene.
//
// Do not attach the presentation to PlayLayer: menus, editor, dialogs and
// gameplay all share the same application renderer. A PlayLayer-only hook
// cannot satisfy the global split requirement.
//
// The old alternate-level downloader was removed from this phase because it
// only downloaded metadata and never created or rendered a second simulation.
// Likewise, the previous CCRenderTexture scene duplication and global touch
// remapping were intentionally removed; neither implemented a reliable split.

$on_mod(Loaded) {
    log::info("GD Dual loaded. Global presentation split is not active yet.");
}
