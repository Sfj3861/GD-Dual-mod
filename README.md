# GD Dual

Experimental Geometry Dash / Geode mod for Android64.

## Project requirements

- Geometry Dash Android 2.2091.
- Geode v6.0.0.
- Android64 build.
- Mod ID: `sfj3861.gddual`.

## Current implementation: split-screen duplicate view

The current development build removes the extra button from the Geometry Dash main menu and creates two equal-sized, side-by-side views while a level is running:

- Left: alternate presentation.
- Right: original presentation.
- The lower 28% of the screen is left uncovered for the original control area.
- No decorative labels are drawn over the gameplay.

At this milestone, both views display the same captured scene and therefore the same level, player, attempt and simulation. The layout is a visual duplication prototype, not two independent levels.

## Planned functionality

### Mode A — duplicate current level

Both panels display the current level. This is the first implementation milestone.

### Mode B — paired level IDs

The intended configuration will allow associations such as:

| Entered level (right) | Alternate level (left) |
|---:|---:|
| 12345 | 67890 |

Entering the right-hand ID should load the associated alternate level in the left-hand view. This requires a separate visual level instance/renderer and lifecycle management; it is **not implemented yet**. A second copy of the captured texture cannot provide this functionality.

## Technical architecture and constraints

The current prototype uses one `PlayLayer` and a `CCRenderTexture` to capture the running scene, then presents that texture in two sprites. The overlay is hidden during capture to avoid capturing itself.

Known engineering risks that still require device testing:

- Calling `scene->visit()` during a scheduled update may have rendering/timing implications.
- The render texture and both sprite presentations may be GPU-expensive.
- The captured scene is not yet isolated into a gameplay-only render pass.
- The lower control area remains the original game's visible control region; it is not a custom control system.
- Device rotation, aspect ratios, pause/retry/exit transitions and cleanup need testing.

Do not treat a successful CI build as proof that the mod installs or works in Geometry Dash.

## Performance target

The target is at least 90 sustained FPS with no artificial frame-rate cap. This is a target to measure on real hardware, not a guarantee.

## Build

The GitHub Actions workflow builds the official Geode Android64 package. Install the resulting `.geode` through Geode and test it in Geometry Dash Android 2.2091.
