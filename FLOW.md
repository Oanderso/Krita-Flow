# Krita Flow

An independent Android-focused fork of KDE Krita. The first milestone is based on upstream tag `v6.0.5`, commit `1706bc8e0469b330017001fe9ddf89ddbfe15950` (Qt 5 for the Android build). It retains Krita's native brush, layer, document and rendering architecture. Upstream copyright and license files are preserved.

## Developer documentation

- [AGENTS.md](AGENTS.md) provides repository guidance for coding assistants and developers.
- [Design and source map](flow/DESIGN.md) explains the upstream delta, feature integration, invariants, and extension points.
- [Build and testing guide](flow/BUILD_AND_TEST.md) covers native Android compilation, APK signing, error diagnosis, and regression tests.

## Android controls

- Regular Krita Flow installs beside Preview and official Krita.
- Search All presets for **Pixel Perfect**. This preset and every brush tagged **Pixel Art** use a pixel-aligned freehand path with thin diagonal corners. Use a 1 px solid tip for a single-pixel line.
- Double-tap Brush or Eraser to open its selector. Triple-tap one chip for the native Brush Editor. Close the editor with X. Hold still for 450 ms on each preset to select it, then choose Apply Tag. Back cancels selection. Choose Move Brushes to drag presets to new positions, then Done Moving. A swipe scrolls while browsing. Order is shared across tag and search filters.
- A vertical three-finger swipe shows the active brush outline at canvas zoom with a pixel readout. Very large tips get a reduced example as well.
- Choose **File → Close Artwork** to close the current canvas. Krita prompts you to save unsaved changes.
- Selection outlines on Android animate briefly after a change, then stay visible while the canvas is idle.
- Flow keeps Krita’s thumbnail generator active while Layers is open.
- A dedicated default Android Canvas Input profile, **Krita Flow**. Desktop shortcuts remain available and users can return to Krita Default in Settings.
- Two-finger tap undo, three-finger tap redo, one-finger hold merged-color sampling and two-finger canvas navigation reuse Krita's existing recognizer.
- Drag three fingers right to raise opacity or left to lower it. Drag up to enlarge the brush or down to shrink it. The first dominant axis locks until release.
- Finger painting defaults to off on Android. It can be enabled in Krita's general touch settings for penless devices.
- Tap the canvas with five fingers to switch between Flow and the full Classic Krita workspace. Four fingers hide the controls and restore the previous mode on the next tap.
- Drag the grip above Size and Opacity to move both sliders together. The position persists across launches.
- Use Gradient, Transform, Lasso and Move directly from the tool bar. Tap Brush, Tools, Layers or the foreground swatch at upper right. Tap outside to dismiss. File also offers Classic mode.
- Larger default layer thumbnails, visibility toggles and layer controls on Android.
- Android stylus barrel-button presses switch between separate brush and eraser presets in Flow through either native stylus button events or the F21 key path used by some OPPO/OnePlus pens. Input-device haptic feedback is adjustable from 0–100% in Tablet Settings and never falls back to vibrating the tablet body.

The floating panels use the native Krita controls. Layer swipe actions and configurable gesture sensitivity remain planned. Test gesture timing and stylus events on hardware.

## Install or update on Android

Download the **Krita-Flow-arm64** artifact from a successful [Android workflow](https://github.com/Oanderso/Krita-Flow/actions/workflows/android.yml). Extract the whole ZIP into a new folder.

1. If the folder includes a signed APK, install that file. If it contains Make-APK.jar, use a trusted computer with a full JDK 17 or later. On Windows double-click **Make-APK.cmd**. On Linux or macOS run `java -jar Make-APK.jar` in the extracted folder.
2. Transfer **Krita-Flow-arm64.apk** to your tablet and tap to install. Keep Preview installed until you have checked the new app and your existing drawings.
3. For personal builds, back up the entire **.krita-flow-signing** folder in your home directory privately. Repeat step 1 for each update on the same computer and account. Restore both files first if moving computers. Losing the key prevents signing compatible updates.
4. To configure automatic repository signing, the repository owner may run [setup-updates.py](flow/setup-updates.py) on that same PC with GitHub CLI authenticated and the original signing files in place. Only switch to a downloaded signed release if the signing identity matches.

If Android gives a generic error, use [install-device.py](flow/install-device.py) with Android platform-tools and one authorized USB device. Run it beside the personal APK. It uses an in-place installation and reports the Android installer error without uninstalling anything.

## Back up or transfer settings

Open **Flow → File → Settings → Backup and Restore**. Apply settings first and save edits to individual presets. Choose **Export configuration ZIP** and use the Android picker to save outside the app folder. The ZIP is private data and may contain file paths. It does not include drawings.

Saved preferences, keyboard shortcuts, input profiles, Flow positions and preset order, tag files, palettes and workspaces are included. Leave the brush option on to include saved preset settings, tips, patterns and bundles. With it off, install matching resources separately. Unsaved brush edits and external folders are excluded.

Choose **Restore configuration ZIP** with a trusted file, confirm, save any open work, fully close the app and reopen. Existing files with matching names are replaced. Keep a separate backup of your old settings. The archive is limited to 30,000 files and 2 GiB expanded.

For an older Preview without the backup page, [migrate-preview.py](flow/migrate-preview.py) can attempt a read-only transfer. Close Preview fully after saving work. Use Python 3 and an authorized USB debugging connection with adb. Run `python flow/migrate-preview.py` from this checkout, copy the resulting ZIP from your home directory to the tablet, then restore it in regular Flow. Access depends on Preview being debuggable and the device allowing access to app-specific files. Check the transferred groups and profiles before retiring Preview.

## Device acceptance checklist

Samsung Galaxy Tab S11 Ultra (ARM64), then other Android tablets and touch-only devices:

1. Install alongside Krita, open/create a .kra file and draw a pressure-sensitive stroke. Save, close and reopen.
2. Try two-finger pinch/drag/rotation, 2-finger undo and 3-finger redo. Verify no unintended marks.
3. Drag three fingers horizontally in both directions, then vertically. Check axis lock, brush values, tap/drag isolation and cancellation when lifting a finger.
4. Long-hold a finger over a color and move it. Verify sampled foreground color and no painted mark.
5. Trigger the right-side toolbar and use each native docker, tool, eraser, undo/redo. Check portrait, landscape and Samsung DeX/resized window.
6. Tap layer visibility, reorder layers, adjust opacity and undo changes. Check sizing at different interface scales.
7. Hover with the S Pen and press the barrel button. Check the eraser indicator and `adb logcat -s krita.MainActivity`. If absent, run stylus diagnostics to establish the actual event route. Test contact and palm behavior.
8. Switch to the original Krita Default canvas profile and enable finger painting to check accessibility and other Android devices.

## Development

`bash flow/test-input.sh` runs the native C++ gesture math and profile checks on Linux. `flow/patches/0001-tablet-input.patch` is the initial patch against the pinned upstream revision and serves as the import record. Normal development after import should modify the source tree directly.

Upstream source: https://invent.kde.org/graphics/krita and https://github.com/KDE/krita. Build docs: https://docs.krita.org/en/untranslatable_pages/building/build_krita_for_android.html.
