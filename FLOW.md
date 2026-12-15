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
- Three-finger horizontal drag changes brush diameter (right increases); vertical drag changes brush opacity (up increases). After a small threshold, the axis locks until release. Settings are clamped and shown via Krita's floating messages.
- Finger painting defaults to off on Android. It can be enabled in Krita's general touch settings for penless devices.
- The right-side Flow Quick Tools toolbar includes one-tap access to the native color selector, layers and brush preset dockers, common tools, eraser, undo and redo. It can be hidden in the toolbar menu. Existing desktop UI remains available.
- Larger default layer thumbnails, visibility toggles and layer controls on Android.
- Android stylus barrel-button presses toggle Krita's eraser mode through either native stylus button events or the F21 key path used by some OPPO/OnePlus pens. Input-device haptic feedback is adjustable from 0–100% in Tablet Settings and never falls back to vibrating the tablet body.

The toolbar is a first pass using the existing dockers. A floating color panel, reworked layer panel with swipe actions, persistent independent eraser preset, configurable gesture sensitivity and full tablet-centric workspace are still planned. Device-specific timing and pen events need real hardware testing.

## APK builds

Actions → **Android arm64 preview** → Run workflow. The first import workflow also starts the Android build automatically. A successful build artifact contains the APK and logs. The initial build encountered a container startup issue documented in the [build guide](flow/BUILD_AND_TEST.md#21-first-build-incident). It uses KDE's Android SDK 36 / Qt5 container and pinned dependency-management and CI utility repositories. Dependency packages are downloaded from KDE's public package infrastructure; the container tag tracks KDE's image. The build needs substantial disk space and compilation time. No test on an actual Tab S11 Ultra has been completed yet.

### Signing

Without repository Actions secrets, the build uses a disposable Android debug signing key. Consecutive builds may therefore require uninstalling the prior preview. To enable seamless updates, configure these four repository Actions secrets using a private keystore:

- `FLOW_KEYSTORE_BASE64`
- `FLOW_KEYSTORE_PASSWORD`
- `FLOW_KEY_ALIAS`
- `FLOW_KEY_PASSWORD`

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
