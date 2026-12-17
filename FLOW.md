# Krita Flow

An independent Android-focused fork of KDE Krita. The first milestone is based on upstream tag `v6.0.5`, commit `1706bc8e0469b330017001fe9ddf89ddbfe15950` (Qt 5 for the Android build). It retains Krita's native brush, layer, document and rendering architecture. Upstream copyright and license files are preserved.

## Developer documentation

- [AGENTS.md](AGENTS.md) provides repository guidance for coding assistants and developers.
- [Design and source map](flow/DESIGN.md) explains the upstream delta, feature integration, invariants, and extension points.
- [Build and testing guide](flow/BUILD_AND_TEST.md) covers native Android compilation, APK signing, error diagnosis, and regression tests.

## First preview

- A separate Android application ID, `io.github.oanderso.kritaflow.debug` for debug previews, allows side-by-side installation with the official app.
- A dedicated default Android Canvas Input profile, **Krita Flow**. Desktop shortcuts remain available and users can return to Krita Default in Settings.
- Two-finger tap undo, three-finger tap redo, one-finger hold merged-color sampling and two-finger canvas navigation reuse Krita's existing recognizer.
- Drag three fingers right to raise opacity or left to lower it. Drag up to enlarge the brush or down to shrink it. The first dominant axis locks until release.
- Finger painting defaults to off on Android. It can be enabled in Krita's general touch settings for penless devices.
- Tap the canvas with five fingers to switch between Flow and the full Classic Krita workspace. Four fingers hide the controls and restore the previous mode on the next tap.
- Drag the grip above Size and Opacity to move both sliders together. The position persists across launches.
- Tap Brush, Tools, Layers or the foreground swatch at upper right. Tap outside to dismiss. File also offers Classic mode.
- Larger default layer thumbnails, visibility toggles and layer controls on Android.
- Android stylus barrel-button presses switch between separate brush and eraser presets in Flow through either native stylus button events or the F21 key path used by some OPPO/OnePlus pens. Input-device haptic feedback is adjustable from 0–100% in Tablet Settings and never falls back to vibrating the tablet body.

The floating panels use the native Krita controls. Layer swipe actions and configurable gesture sensitivity remain planned. Test gesture timing and stylus events on hardware.

## APK builds

Actions → **Android arm64 preview** → Run workflow. The first import workflow also starts the Android build automatically. A successful build artifact contains the APK and logs. The initial build encountered a container startup issue documented in the [build guide](flow/BUILD_AND_TEST.md#21-first-build-incident). It uses KDE's Android SDK 36 / Qt5 container and pinned dependency-management and CI utility repositories. Dependency packages are downloaded from KDE's public package infrastructure; the container tag tracks KDE's image. The build needs substantial disk space and compilation time. No test on an actual Tab S11 Ultra has been completed yet.

### Signing

Run [setup-updates.py](flow/setup-updates.py) once on a trusted PC with Python 3, Java keytool and an authenticated GitHub CLI. Back up the private .krita-flow-signing folder in your home directory. See the [signing guide](flow/BUILD_AND_TEST.md#3-package-identity-and-signing). Disposable builds remain available as test artifacts only. Export drawings and settings before migrating from older, differently signed previews.

The workflow signs the APK with that key and verifies its signature. Keep a backup of the keystore and never commit it to this public repository. Preview version codes use the workflow run number when provided. Verify that the resulting version code is suitable for an existing install when switching build paths. Install/update the same package ID with the same signer. APK signing does not affect the artwork format.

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
