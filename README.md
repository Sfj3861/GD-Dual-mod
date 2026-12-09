# GD Dual

Experimental Geometry Dash / Geode project targeting Android.

## Current milestone: EXP-02 — duplicate live view

The mod adds a VIEW 2 panel while a level is running. It captures the current scene into a Cocos2d render texture and displays that image as a second, continuously refreshed view.

Both views show the same level, same player, same attempt and same simulation. This is a visual duplication proof of concept; it does not create a second PlayLayer or an independent game simulation.

## Current limitations

- The second view is currently a small picture-in-picture panel, not the final side-by-side layout.
- Both views are identical. Alternate level IDs, ULDM/shitty layouts and per-level profiles are not implemented.
- The capture currently includes the visible game scene, not a separately isolated gameplay-only layer.
- Screen recording, completion blocking and performance tuning are not implemented.
- A 90 FPS minimum is a performance target to measure, not a guarantee.

## Architecture

One Geometry Dash process and one PlayLayer are used. The secondary view is produced with CCRenderTexture, refreshed from the running scene, then displayed as a sprite. The preview panel is hidden during capture to prevent recursive feedback.

This deliberately avoids running two complete Geometry Dash simulations.

## Build

Use the Geode CLI and Android NDK:

    geode sdk install-binaries -p android64
    geode build -p android64

The packaged .geode file should be produced in the Android build directory. Install it through Geode's normal mod installation workflow.

## Target

- Geometry Dash Android: 2.2091
- Geode: 6.0.0 or newer
- Build target: Android64
