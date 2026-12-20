# Building and testing Krita Flow

This guide covers the native Android preview workflow and the regression checks needed for changes to the input system, interface, packaging or compatibility. See [DESIGN.md](DESIGN.md) for the source map and architecture.

## 1. Current build model

The Android app is Krita's native C++ application with a Java Android host. A normal Gradle build of the Java project by itself is insufficient because the packaging process needs cross-compiled Krita, Qt, KDE and other native dependencies.

Flow uses the upstream Android Qt 5 build route. Although the pinned upstream tag is `v6.0.5`, the Qt 5 binary reports the corresponding upstream version 5.3.5 at this source revision.

| Build component | Current configuration |
|---|---|
| GitHub Actions workflow | [Android arm64 preview](../.github/workflows/android.yml) |
| Hosted Linux runner | `ubuntu-24.04`, 360-minute job timeout |
| Container | `invent-registry.kde.org/sysadmin/ci-images/krita-android-sdk36-2204:latest` |
| Dependency management | [KDE krita-deps-management](https://invent.kde.org/packaging/krita-deps-management), pinned `3e9eb8a143c114aa33520421a67c8edfeef649ee` |
| CI utilities | [KDE krita-ci-utilities](https://invent.kde.org/packaging/krita-ci-utilities), pinned `b591f0ef834d061329707e8841b97ff6a0b3c48b` |
| Toolchain file | `/tmp/krita-deps-management/tools/android-toolchain-krita.cmake` |
| CI project and target | `krita`, `Android/arm64-v8a/Qt5/Shared` |
| Native build | `Release`, `BUILD_WITH_QT6=OFF`, `BUILD_TESTING=OFF`, `HIDE_SAFE_ASSERTS=OFF` |
| APK package type | Qt debug packaging task with FLOW_REGULAR=1, debugging disabled |
| Android application ID | `io.github.oanderso.kritaflow` |
| Artifact name | `Krita-Flow-arm64` |
| Artifact | Repository-signed APK or personal Make-APK kit |

The builder image tag and KDE-hosted binary dependency archives can change independently of the pinned source/utilities. This makes it possible for an unchanged Flow commit to experience a new dependency-fetch or build error. Treat reproducibility as an area for improvement. Record the builder image digest and dependency revisions when analyzing a new result.

## 2. Workflow operation

The complete source is already imported. The initial import workflow [run 49615243885](https://github.com/Oanderso/Krita-Flow/actions/runs/49615243885) completed the source import and passed the focused tests, but the first APK build stopped before native compilation. See the incident below and check the newest run for the retry result.

For routine development use [Actions → Android arm64 preview](https://github.com/Oanderso/Krita-Flow/actions/workflows/android.yml).

After a successful main build, the publication workflow releases a repository-signed APK to the stable tag only if the certificate and version pass continuity checks. The personal APK maker stays in the Actions artifact.

The workflow is triggered manually and by pushes to `main` affecting `libs/`, `krita/`, `plugins/`, `packaging/`, `flow/build-android.sh`, `flow/test-*` or `.github/workflows/android.yml`. It also supports a callable mode with a specific source ref so the import workflow can build the newly imported commit. A documentation-only commit does not trigger a native build.

```mermaid
flowchart TD
    A["Source checkout"] --> B["Focused gesture and profile tests"]
    B --> C["KDE SDK 36 container and dependencies"]
    C --> D["Native C++ configure, build and install"]
    D --> E["Upstream Android packaging"]
    E --> F["APK signing and verification"]
    F --> G["GitHub artifact"]
```

1. Checks out the selected source revision.
2. Runs `bash flow/test-input.sh`.
3. Frees unused preinstalled SDK space on the ephemeral CI runner. This cleanup is designed for that disposable runner and should not be copied to an ordinary workstation.
4. Launches the KDE Android builder container as root inside the disposable container with the checkout mounted at `/src` and output at `/out`. This explicitly selects an existing user and assigns `HOME=/root`. The default ABI is ARM64 and GitHub passes the workflow run number for the Android version code.
5. `flow/build-android.sh` sources `/var/lib/ci-files/setup-environment.sh` for the SDK/NDK environment, fetches the two pinned KDE tooling repositories, creates the Python virtual environment, generates `.kde-ci.yml` in the container's checked-out working tree, and calls KDE's native build driver.
6. The driver uses the KDE dependency package project `teams/ci-artifacts/krita-android-arm64-v8a` and the native toolchain to compile Krita. It uses an out-of-tree workdir.
7. The upstream `build-tools/ci-scripts/build-android-package.py` calls the native `create-apk` target, which prepares the Qt Android deployment and Gradle package.
8. The script expects exactly one built APK and copies it to the output folder, optionally signs it with the configured private key, and invokes `apksigner verify --verbose --print-certs`.
9. Successful builds upload the signed APK or personal signing kit. Failed builds upload diagnostic logs separately.

The in-container locations matter:

| Location | Use |
|---|---|
| `/src` | Complete tracked source checkout |
| `/tmp/flow-build/krita/_build` | Native CMake build |
| `/tmp/flow-build/krita/_install` | Native installed files/dependencies as configured by upstream CI tooling |
| `/tmp/flow-build/krita/_packaging` | Upstream packaging output |
| `/tmp/flow-cache/artifacts` | Downloaded dependency artifacts |
| `/tmp/flow-cache/ccache` | Native compiler cache |
| `/out/build-krita.log` | Native build log |
| `/out/build-apk.log` | Android packaging log |
| `/out/Krita-Flow-arm64-v8a.apk` | Intermediate APK before the signing route is selected |

The upstream `androiddeployqt` tooling expects dependency installation and compilation outside the source tree. Preserve that separation. The native build is CPU-, memory-, disk- and network-intensive and can take a substantial time on GitHub-hosted runners. Build directories are ephemeral. Check the cache upload log and the next run's cache hit statistics before estimating speedups.

### 2.1 First build incident

On 2026-12-15, [the initial Android job](https://github.com/Oanderso/Krita-Flow/actions/runs/49615243885/job/152796517416) downloaded the KDE SDK 36 image successfully. Docker then failed to start it with exit code 125 and the error `unable to find user user: no matching entries in passwd file`. The image configuration for the observed digest `sha256:f61760b1edbb88e23ecd9b2559736f72f0e37c565ad2eafb47a62f684ea301a2` declares `User=user`. No native compilation or APK packaging ran on that attempt.

The workflow now uses `docker run --user 0:0 -e HOME=/root` to run inside the ephemeral builder with a valid account. This matches the upstream developer Docker environment's use of root during setup. The source and Android toolchain are unchanged. The workflow now also triggers on build helper, input test and build workflow edits. Verify the subsequent run to confirm container startup and all downstream stages.

That retry reached 40% of native compilation and then correctly rejected `#include <kis_input_manager.h>` in `KisTouchGestureAction.cpp`: the header is private to the same source directory and is not exported through an angle-bracket include path. Flow now uses the local quoted include `"kis_input_manager.h"`. This is a build-visibility correction only; it does not change input behavior.

The next run completed native compilation and reached installation, then found five missing upstream `.directory` template metadata files. The initial source materialization omitted these hidden files even though their CMake install rules remained. Flow restores the exact files from pinned upstream commit `1706bc8e0469b330017001fe9ddf89ddbfe15950` under the animation, comics, design, DSLR and texture template directories.

The workflow now persists `/tmp/flow-cache` through GitHub Actions, including KDE dependency archives and a ccache limited to 3 GiB. Cache saving runs even after a later build-stage failure, so subsequent retries can reuse completed compilation. Cache keys are source-specific with a shared ARM64/toolchain restore prefix; major toolchain changes must increment the `v1` cache generation.

[Run 4](https://github.com/Oanderso/Krita-Flow/actions/runs/49634197225) completed native installation. Gradle compiled 14 duplicate Java classes because an empty Qt bundle path added the entire /src checkout alongside the deployed sources. packaging/android/apk/build.gradle now selects one Qt Java root for Java, AIDL and resources. Keep the APK and bundle paths mutually exclusive. Docker also wrote private dependency archives as root, so the Android workflow returns cache ownership to the runner before archiving, including after failed builds.

### 2.2 Local Linux build with Docker

From a complete fork checkout, with Docker installed, an equivalent unsigned-secret/debug-signing preview build can be attempted using the same upstream builder:

```bash
bash flow/test-input.sh
mkdir -p "$PWD/flow-output"
docker run --rm --user 0:0 -e HOME=/root \
  -v "$PWD:/src" \
  -v "$PWD/flow-output:/out" \
  -e KDECI_ANDROID_ABI=arm64-v8a \
  -w /src \
  invent-registry.kde.org/sysadmin/ci-images/krita-android-sdk36-2204:latest \
  bash /src/flow/build-android.sh
```

Prefer a clean disposable checkout because the upstream dependency generator updates the working copy of `.kde-ci.yml`, and a root container can leave root-owned generated files. The output directory is local. Keep APKs, dependencies and build products out of normal source commits. This command is derived from the workflow and should be verified on the actual build host before representing it as tested.

Official upstream reference: [Building Krita for Android](https://docs.krita.org/en/untranslatable_pages/building/build_krita_for_android.html).

## 3. Package identity and signing

The base application ID is `io.github.oanderso.kritaflow`. Only legacy Preview builds without FLOW_REGULAR add `.debug`. The nightly variant adds `.next`. The Gradle namespace and Java/JNI packages remain under `org.krita` to match Qt deployment and native class/symbol resolution. The Android manifest's document-saving service uses its fully qualified Java class name.

Use Python 3, Java keytool and GitHub CLI on a trusted computer with repository administration access. Run these commands from the checkout.

```sh
gh auth login
python flow/setup-updates.py
```

This creates a private PKCS12 key in ~/.krita-flow-signing and sets the four repository secrets over GitHub CLI stdin. Keep both files together in an encrypted backup. The script refuses to overwrite existing signing secrets. If interrupted during upload, finish the missing entries manually using the same key. Once configured it requests the Android workflow. Builds without credentials produce the offline APK maker described in [FLOW.md](../FLOW.md). The publisher checks the signing digest and increasing version against the last signed release. The first signed release establishes the baseline.

Legacy Preview builds used different disposable keys. The regular app can coexist with them. Export drawings, presets and settings before migrating. A new signer cannot replace a differently signed install in place. For subsequent matching releases, opening the new APK should offer Update. Never uninstall as an automated fallback.

For a connected USB debugging device, run `python flow/check-device.py` to check the installed app and collect diagnostics during a manual canvas test. Supply a path to a newer APK to try an in-place update first. The tool never uninstalls or clears app data. Review logs locally before sharing.

For stable updates, configure these four GitHub repository Actions secrets with the same private signing keystore across releases:

| Secret | Meaning |
|---|---|
| `FLOW_KEYSTORE_BASE64` | Base64-encoded keystore contents |
| `FLOW_KEYSTORE_PASSWORD` | Keystore password |
| `FLOW_KEY_ALIAS` | Signing key alias |
| `FLOW_KEY_PASSWORD` | Signing key password |

The build script decodes the keystore to a temporary file for signing and deletes it when done. Keep the original keystore privately backed up. If choosing a new key, package ID or build variant, consider the update consequences before distributing the APK. Never put credentials, the keystore, or its encoded representation into source or logs.

The Gradle version code is `6000000 + FLOW_BUILD_NUMBER` when the environment variable is present, otherwise the upstream version formula is used. The GitHub workflow passes `github.run_number`. Verify the actual versionCode is suitable for the installed version before distributing an upgrade. Run counters can differ between workflow paths and a local build uses the fallback formula.

APK verification on a development machine with Android SDK build-tools (set the path to the installed tools):

```bash
aapt dump badging Krita-Flow-arm64-v8a.apk
apksigner verify --verbose --print-certs Krita-Flow-arm64-v8a.apk
adb devices
adb install -r Krita-Flow-arm64-v8a.apk
```

Verify package ID, version code, label, ABI and certificate against the intended build. `adb install -r` attempts a replacement installation while retaining data. Do not recommend uninstalling or clearing the app as routine troubleshooting, since local preferences, brushes and app storage may be lost. Back up user artwork and settings before destructive device actions.

## 4. Diagnose build failures methodically

Check the failing workflow's job and exact source SHA before changing anything. A failed build is not necessarily a Flow code defect.

| Symptom | First inspection | Likely subsystem |
|---|---|---|
| Workflow queued or pending | Run status, jobs and step progression | Hosted runner and scheduling |
| Git or Docker fails before compilation | Builder registry access, git ref, container and available disk | CI tooling/network |
| Dependency archives unavailable or incompatible | Generated dependency config, package project, platform string, pinned dependency refs | KDE dependency infrastructure |
| CMake cannot find library or toolchain | SDK/NDK environment, Qt 5/Qt 6 setting, CMake configure log and install root | Native configuration |
| C++ compiler error | First error and file from `build-krita.log`, current upstream class signatures/includes | Native source |
| Qt/resource deployment error | Out-of-tree build/install paths and native target | Android deployment |
| Java/Gradle error | `build-apk.log`, Android manifest, SDK/NDK and Java/JNI class names | Android packaging |
| APK missing from artifact | Build and packaging exit codes, output location and expected exactly one APK | CI or packaging |
| APK signature verification fails | Signer configuration and build-tools version | Signing |
| APK fails to install | Package, ABI, versionCode, certificate and device's install error | Android package manager |
| APK installs but crashes | `adb logcat`, native stack, Qt resource loading and launch lifecycle | Runtime integration |
| Pen gesture fails after install | Actual Android generic input/Qt event route, profile selection and device firmware | Input dispatch |

Preserve relevant logs. Address the actual first failing step, then re-run the focused test and appropriate workflow. Avoid broad changes to the SDK/NDK, Qt version, package identity or painting engine solely to silence an unrelated issue. Pin or update dependencies deliberately and record the result.

## 5. Automated tests

From the root of a complete checkout:

```bash
bash flow/test-input.sh
git diff --check
```

The first command compiles `flow/test-brush-gesture.cpp` in C++17 with `-Wall -Wextra -Werror`, directly including the production helper `libs/ui/input/FlowBrushGesture.h`. It runs assertions for initial dead zone, ambiguous diagonal motion, dominant-axis selection, axis lock, logarithmic size response, minimum/maximum clamping, reset to a new gesture, opacity direction and clamping. It then parses the installed profile with Python and checks its name, version and key bindings for undo, redo, three-finger drag, long-touch sampling and combined navigation. Finally, it parses the Android manifest and tablet-settings UI and checks the stylus implementation boundaries: vibration permission, F21 routing, native eraser call, input-device vibrator use, debounce and bounded persistent strength.

This intentionally fast test does not require the Android SDK or Qt development environment. It is not an end-to-end Qt test. It does not verify action registration, matcher event sequencing, Android hardware signals, layer layout, pressure, autosave or release signing. Add focused assertions when changing gesture logic and profile serialization. If modifying native matcher behavior, investigate existing upstream tests under `libs/ui/tests/` and input-related test directories. Add event-level or document-model tests where applicable.

Useful source inspection:

```bash
git diff 6b16798901f00c3ee7691bfb4be5a215ef09e40d HEAD -- libs/ui/input
git diff --no-index krita/data/input/kritadefault.profile krita/data/input/kritaflow.profile
rg -n 'FlowAdjustBrush|FlowWorkspace|toggleFlowEraser' libs krita packaging
```

Do not conflate upstream tests with the standalone Flow test or assume the full upstream suite ran as part of the current preview workflow. The native build explicitly disables building tests.

## 6. Physical device regression matrix

Primary device is the Samsung Galaxy Tab S11 Ultra with its S Pen. Record the Android/One UI build, APK commit and version, signer, screen orientation, input profile and touch-painting setting. Then test a representative non-Samsung Android ARM64 tablet and a device without a pen if available.

Use a disposable test artwork. Keep existing user artwork and settings out of destructive regression checks.

| Area | Test | Pass condition |
|---|---|---|
| Coexistence | Install beside official Krita | Both apps launch with separate app storage and distinct package IDs |
| Updates | Install a newer preview with matching signer over an earlier preview | Settings and test document remain; APK updates without uninstall |
| Drawing | Draw pressure/tilt-sensitive lines, repeated starts/ends, fast strokes, hover | Correct pressure/tilt where supported, no unexpected marks, stalls or lost stroke ends |
| Pen versus fingers | Draw with pen while palm rests on screen, use first pen stroke after launch | Palm does not draw unexpectedly, stylus continues normally |
| Finger painting | Change setting to enabled on touch-only device | Finger painting works and multi-finger gestures remain usable |
| Input profile | Switch from Flow to Krita Default and back, edit a binding, restart | Selection and valid custom settings are retained |
| Undo/redo | Two-finger tap then three-finger tap across several distinct edits | Exactly one expected undo or redo per recognized tap |
| Tap/drag isolation | Stagger finger contacts, vary tap length, make an almost-stationary three-finger gesture | No unintended undo/redo during adjustment and no accidental stroke |
| Navigation | Two-finger pinch, pan and rotation, then draw | Native view transform behaves consistently, no unintended mark |
| Brush size | Three-finger drag up/down at several brush sizes | Up increases, down decreases, bounds respected, opacity unchanged |
| Brush opacity | Three-finger drag left/right at various opacity values | Right increases, left decreases, remains in 0–100%, diameter unchanged |
| Gesture isolation | Start diagonally, then move horizontally or vertically; change direction mid-gesture | Axis only locks after a clear direction and remains fixed |
| Gesture cancellation | Lift one finger early, add fourth finger, swap contacts, leave canvas, system interrupts | Gesture ends cleanly, no runaway brush change or unrelated action |
| Gesture continuity | Repeat drag after changing brush preset, switch documents and try again | Each gesture starts from the active brush settings and active document |
| Feedback | Adjust brush size and opacity quickly | Actual resource value and feedback agree; no persistent obscuring message |
| Eyedropper | One-finger hold over different merged colors, move finger, release | Samples existing foreground resource with no painted mark |
| Stylus barrel | Hover and press/release once, repeat; observe logs | Exactly one eraser toggle per supported press and no drawing tool disruption |
| OPPO/OnePlus key path | Press the pen button while hovering and during a stroke; inspect `krita.MainActivity` / `krita.FlowStylus` logs | F21 from the pen toggles once; repeats and any duplicate MotionEvent do not toggle again |
| Stylus haptics | On an OPPO Find N5, test 0%, 25%, 50% and 100% in Tablet Settings | 0% is silent; increasing values produce increasing pen feedback where firmware exposes a pen vibrator; tablet body never substitutes |
| Unsupported haptics | Repeat with S Pen or another pen that exposes no input-device vibrator | Eraser still toggles exactly once and there is no tablet-body vibration or crash |
| Unsupported pen paths | Contact-time button events, external mouse, alternate stylus | No swallowed normal stroke, mouse or duplicate toggle; unsupported paths recorded |
| Toolbar | Open/close Layers, Color and Brushes; trigger tool and undo/redo actions | Controls reflect native state, usable with pen and finger |
| Layer visibility | Tap visibility on paint, group and mask layers; use smaller/larger thumbnails | Correct layer selected/changed; hit area remains aligned with icon |
| Layer operations | Add, delete, reorder, duplicate, rename, lock, change opacity/blending and undo | Native layer model and undo remain valid |
| Color state | Pick sample with gesture, choose color through existing selector, paint with pen | Foreground color shared by brush, selector and eyedropper |
| Layout | Portrait, landscape, interface scaling, split screen, DeX and small windows | Core tools accessible, no clipped essential controls or unusable canvas |
| Workspace | Five fingers swap Flow and Classic. Four fingers hide and restore either. Repeat after rotation and opening a second document | No overlapping controls. Classic menus and saved dock layout return. Canvas-only restores the previous mode |
| Rail | Drag grip, rotate, restart | Grip remains reachable and sliders follow gesture values |
| Panels | Tap outside each popup with pen and finger | Popup closes without a mark and Classic dockers still work |
| External controls | Keyboard shortcuts, mouse and touchpad | Native actions remain synchronized with toolbar and drawing |
| Storage | Create/save/open .kra file, import common file, background/resume app, reopen | Valid saved files; document saver/auto-recovery and file intents remain functional |
| Stability | Multiple documents, repeat switching, change presets and rotate while no gesture is active | No crashes, incorrect active-view changes or stale state |

Record screenshots or short diagnostics for UI defects and an event log for input defects. In each test report distinguish passing, failing, untested and unsupported hardware paths. Capture the exact source revision and artifact used so later agents can reproduce a finding.

## 7. Test selection by change

For significant changes, select tests based on the affected behavior.

| Change type | Minimum useful checks | Additional integration checks |
|---|---|---|
| Documentation only | Links and references, diff check | No new APK build necessary |
| Gesture math/profile | Standalone Flow test; add assertions | Build, group-specific gesture and pen/finger tests |
| Matcher/event routing | Standalone test plus event-level/targeted tests | Build, all navigation, gesture, cancellation and pen tests |
| Layer/toolbar/color UI | Relevant native model/UI tests if available | Build, touch geometry, controls, undo, workspace and rotation |
| Java/JNI stylus changes | Compile JNI and Java via Android build | Hardware logs, pen stroke continuity, non-pen events |
| Gradle/manifest/signing | Package and signature checks | Cold launch, coexistence, update, save/reopen, background/resume |
| Upstream update | Baseline diff, focused and relevant upstream tests | Complete Android regression matrix |

An agent without a connected tablet can complete source inspection, automated tests and CI, then report the remaining device checks clearly. Do not substitute assumptions for device results. Avoid declaring a preview stable until the corresponding checks have actually been run.

### Locked launch and document recovery

Run `bash flow/test-input.sh` with a JDK on PATH. This includes a host JVM test of
`DocumentSaverStartup`. A denied or unresolved warm-up must remain retryable.
Only a successful start suppresses further warm-ups for that activity.

On an authorized test device with no unsaved work, launch from a locked screen
with `adb shell am start -n io.github.oanderso.kritaflow.debug/org.krita.android.MainActivity`.
Check the crash buffer for service exceptions. Unlock manually and verify resume
starts the saver if deferred. Draw in a new document, background and resume,
then save and reopen it. Verify recovery separately with a disposable document.
A rejected save request logs a warning and does not establish that the file was saved.

### Android New Image controls

With Qt 5 development headers installed, run the widget checks from the repository root.

```sh
c++ -std=c++17 -fPIC flow/test-canvas-sizes.cpp $(pkg-config --cflags --libs Qt5Widgets) -o /tmp/flow-canvas-test
QT_QPA_PLATFORM=offscreen /tmp/flow-canvas-test
```

On Android select portrait and landscape sizes in both groups. Confirm that the
resolution stays unchanged, that both dimensions switch to pixels and that
Create uses the displayed dimensions. Test Up and Down on each field after a
manual edit, then switch to physical units and check the normal step.

### Flow workspace checks

Run `bash flow/test-input.sh` and build the widget test with Qt 5.

```sh
c++ -std=c++17 -fPIC flow/test-flow-controls.cpp $(pkg-config --cflags --libs Qt5Widgets) -o /tmp/flow-controls-test
QT_QPA_PLATFORM=offscreen /tmp/flow-controls-test
```

On Android drag both grips, rotate, reopen, and check all controls are reachable.
Choose a pen preset, activate Eraser, select another tip using Presets, and use
the stylus button twice. Confirm painting and erasing restore their own tips.
Test a physical mouse middle button separately. Check both alpha operations on
a disposable layer, import a second layer, add and move a reference, and verify
the reference is absent from export. Switch shortcut schemes in File → Keyboard
and confirm edits can be saved and cancelled.

### Android tool and reference regression checks

Test native pen, middle press, held-button motion and keyboard F21. Confirm a
single switch per press and normal middle pan after disabling the binding.
Check each tool twice, drag the swatch, rotate, and verify placement. Create
overlapping references, edit the topmost by double tap, move and resize, delete
and undo. Hide one at 40 percent opacity and save/reopen. Verify independent
visibility, opacity and export exclusion. Test actual-size and stretched layer
imports with a nonsquare source and cancel. Check that the wheel affects only
the surround and Cancel leaves the previous color intact.


### Android verification additions

- Run the C++ tap tests and Java full and settings-only archive fixtures through test-input.sh. Test malformed input, duplicate names, interrupted restore, missing space and cancellation.
- On a real tablet, save a custom brush preset and tag, keyboard shortcut, canvas profile, palette and reordered grid. Export both ways. Restore on a clean regular install. Compare all items after cold start. Check that drawings do not change.
- In Flow open Layers, paint on separate layers, hide and reopen, switch documents and return to Classic. Verify thumbnails refresh without leaving the hidden dock visible.
- Compare a round and asymmetric brush at 50%, 100% and 200% zoom. Rotate the canvas. Check the temporary outline and pixel badge during a vertical three-finger drag and their removal on release or cancellation.
- Triple-tap a brush with pen, finger and mouse. Close the editor with X. Hold two brushes still and check both badges. Press Back to clear, repeat, then apply a new tag and verify the filtered results. Select Move Brushes, drag beyond one row and release. Check insertion order after reopening. Import a brush bundle and choose an existing tag, then check No Tag with another pack. Exercise Gradient, Transform, Lasso and Move from the top bar.
- Install consecutive versions with the same signing directory using adb install -r. Verify data retention. The CI duplicate signing check proves signer reuse only.

### Android brush imports and power checks

Run the input and Flow controls tests above. The Java fixture test checks stream
copy integrity and rejection of truncated or unsafe input. It does not parse
the brush contents. Test File → Import Brushes from Downloads and an Android
provider that returns a numeric document ID. Try a bundle, KPP, ABR, GBR, GIH
and MYB. Check the active library list and brush tips as well as presets, restart,
then verify duplicate and invalid library handling.

Rotate each bar repeatedly using the grip. Check both slider positions, labels
and drag response. Compare power on the same tablet using matched screen
brightness, canvas size and brush. Measure an idle canvas, drawing and background
separately. Check saved frame limits before comparing. Verify rapid stylus
strokes and screen rotation leave no stale canvas tiles.
