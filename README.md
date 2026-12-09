# GD Dual

Private experimental Geometry Dash / Geode project, targeting Android first.

## Current milestone: EXP-01

This first commit is a minimal Geode project scaffold. It adds a **DUAL** button to the main menu and opens an informational popup.

It does **not** implement:
- a second Geometry Dash instance;
- a second level renderer;
- alternate level loading or ID mapping;
- screen recording;
- FPS unlocking or FPS guarantees.

Those features are intentionally not claimed as working until their technical feasibility has been tested.

## Architecture being investigated

Preferred direction: one Geometry Dash process and one gameplay simulation, with a secondary visual representation for the alternate layout. This should avoid the cost and synchronization problems of running two complete game instances.

The first technical research milestone is to establish whether the Android build of the targeted Geode/Geometry Dash combination can safely render a second view or render texture without interfering with the original scene.

## Build

Use the Geode CLI and Android NDK:

```sh
geode sdk install-binaries -p android64
geode build -p android64
```

The packaged `.geode` file should be produced in the Android build directory. Install it through the normal Geode mod installation workflow.

## Compatibility warning

The manifest currently uses an Android GD wildcard because the exact version string supplied during planning ("2.291") has not yet been verified against a published Geode SDK/bindings target. A wildcard is not proof of compatibility. Before installing, verify the actual Geometry Dash version and matching Geode release. The SDK target in `mod.json` must also match the installed Geode SDK used to build the mod.

## Performance target

The project target is to keep gameplay at or above 90 FPS on the target tablet when possible, with FPS unlocking enabled. This is a measurement goal, not a guarantee. Performance must be benchmarked against the unmodified game using the same level, device state, and refresh-rate settings.
