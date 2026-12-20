# Krita Flow design and source map

This is the architectural reference for maintaining the Android fork. It describes the initial Flow implementation, its dependencies on upstream Krita, known limitations and intended design direction. It is written for humans and coding assistants working on the actual repository.

For build and device verification, see [BUILD_AND_TEST.md](BUILD_AND_TEST.md). For entry instructions, see [AGENTS.md](../AGENTS.md).

## 1. Objective and boundaries

Flow should make Krita natural to use on a tablet with a stylus. A compact canvas-first layout, fast access to common painting tools and predictable multi-finger gestures should reduce interruptions while drawing. The design draws on common tablet illustration workflows and should have its own distinct visual identity.

Core requirements are:

- Samsung Galaxy Tab S11 Ultra as the first hardware acceptance target, followed by other Android ARM64 tablets.
- Pressure-sensitive drawing, tilt and hover as supported by the hardware.
- Two-finger canvas navigation, quick undo/redo, long-touch sampling, and three-finger brush adjustment.
- A simplified layer panel, visibility controls, a right-side quick toolbar and a dismissible color picker.
- Pen button eraser switching where Android exposes appropriate events.
- Access to advanced Krita tools, brush engines, file formats and desktop shortcuts.
- User-configurable touch behavior for devices without a stylus and for accessibility.
- Reliable installation, upgrades, autosave and recovery.

Keep Krita's native C++ painting, compositing, layer tree, resource system, document I/O, undo and rendering. Flow should primarily evolve the interaction and presentation layers. Use existing public or internal Krita APIs for their intended operations, especially document edits. Direct access to pixel buffers or a separate layer database is unnecessary for the proposed UI features.

## 2. Upstream provenance and repository structure

| Item | Value |
|---|---|
| Authoritative upstream | [KDE Invent Krita](https://invent.kde.org/graphics/krita) |
| Source mirror used for import | [KDE/krita](https://github.com/KDE/krita) |
| Upstream tag | `v6.0.5` |
| Pinned upstream source commit | `1706bc8e0469b330017001fe9ddf89ddbfe15950` |
| Imported snapshot commit in this repository | `6b16798901f00c3ee7691bfb4be5a215ef09e40d` |
| First Flow implementation commit | `691a33634b83eaacaa06b8f48d42f4802548b810` |
| Android Qt path | Qt 5, `BUILD_WITH_QT6=OFF` |
| Android upstream version at this baseline | 5.3.5, from the Qt 5 branch of `CMakeLists.txt` |
| Source language and UI | Native C++17, Qt Widgets, Android Java host and JNI bridge |
| First APK ABI | `arm64-v8a` |
| Android Gradle SDK | Target 36, minimum 24 |
| NDK declared by Gradle | 27.3.13750724 |

The repository contains an upstream source snapshot committed into the user's pre-created GitHub repository, with a subsequent native source change commit. It is a source fork with separate Git history. The historical patch is kept alongside the source for provenance.

```text
AGENTS.md                          Coding-assistant entry point
FLOW.md                            Product overview and preview instructions
README.md                          Upstream project information and Flow links
flow/
  DESIGN.md                        This architectural reference
  BUILD_AND_TEST.md                 Build, signing and regression testing
  patches/0001-tablet-input.patch   Original patch against the upstream snapshot
  import-upstream.sh               One-time upstream import
  build-android.sh                 Native build and APK packaging
  test-input.sh                    Focused regression entry point
  test-brush-gesture.cpp            Standalone C++ calculation tests
krita/                             Application entry point and installed profiles
libs/ui/                          Views, input, resource provider and widgets
plugins/dockers/                   Existing layer, color and preset interfaces
packaging/android/apk/             Android host, manifests and Gradle project
build-tools/ci-scripts/            Existing upstream package tooling
.github/workflows/                 Flow-specific GitHub Actions
```

The initial source patch is not a runtime dependency. The import workflow applied it and committed the resulting files to `main`. Make new modifications to the actual tracked source. Reapplying the historical patch to the current source is unnecessary.

Useful inspection commands from a complete clone of the fork:

```bash
git status --short
git log --oneline -10
git show --stat 691a33634b83eaacaa06b8f48d42f4802548b810
git diff --stat 6b16798901f00c3ee7691bfb4be5a215ef09e40d HEAD
git diff 6b16798901f00c3ee7691bfb4be5a215ef09e40d HEAD -- libs/ui/input
git diff --no-index krita/data/input/kritadefault.profile krita/data/input/kritaflow.profile
```

The final command returns exit status 1 when differences exist. Use full history or fetch the required commits if a shallow checkout cannot resolve these references.

## 3. Implementation status

The first Flow source commit and its upstream import were confirmed on the repository. As of the initial development session on 2026-12-15, the focused C++ calculation and profile tests passed locally and in the import/build workflow. The first Android build stopped before compilation because the KDE Docker image declared a default user absent from the image. The workflow was adjusted to select the root user inside the disposable build container. See the [build incident record](BUILD_AND_TEST.md#21-first-build-incident). Do not treat that historical status as current CI or device certification. Check the newest workflow and physical test report.

| Capability | Initial implementation | Validation or remaining work |
|---|---|---|
| Two-finger tap undo, three-finger tap redo | Inherited native bindings in Flow profile | Device timing and interaction tests |
| Four / five fingers | Hide and restore controls / Classic toggle | Device testing pending |
| Two-finger pan, zoom, rotate | Inherited native combined canvas action | Device test |
| Long-touch merged color sampling | Inherited one-finger hold shortcut | Device test |
| Three-finger brush size/opacity | New native shortcut and calculation class | Math/profile tests passed; full input dispatch and drawing test pending |
| Pen-only drawing default | Android-only fallback in configuration | Saved settings, penless and palm tests pending |
| Quick tools | Android Flow overlay | Build and device/layout testing pending |
| Layer controls | Larger existing layer thumbnails, visibility controls and buttons | Device/UI testing pending |
| Color access | Foreground swatch and floating native selector | Test with non-RGB documents |
| Pen button | Android generic hover button bridge to native eraser action | Hardware and duplicate-delivery tests pending |
| APK identity | Separate application ID and labels | APK manifest/install/upgrade validation pending |
| Tablet workspace | FlowWorkspace | Verify orientation and restart |
| Layer swipe/reorder improvements | Planned | Use existing layer model and document commands |
| Independent drawing/eraser presets | Implemented | Select a tip in Presets while Eraser is active |
| Gesture settings, custom quick tools | Planned | Current gesture mapping uses input profiles, sensitivity constants are fixed |
| Gallery, shape assistance and other advanced tablet features | Planned | Future milestones |

## 4. Complete initial change inventory

The following table lists all 17 files changed by the first Flow source commit. The symbols are more stable navigation anchors than line numbers.

| File | Flow modification | Dependents and invariants |
|---|---|---|
| [krita/data/input/CMakeLists.txt](../krita/data/input/CMakeLists.txt) | Installs the new profile beside the upstream profiles | Ensure the profile is bundled in Android assets |
| [krita/data/input/kritaflow.profile](../krita/data/input/kritaflow.profile) | Copy of Krita Default, renamed and extended with one three-finger drag binding | Serialized action indexes and profile schema must match the parser |
| [libs/ui/input/kis_input_profile_manager.cpp](../libs/ui/input/kis_input_profile_manager.cpp) | `loadProfiles()` uses Krita Flow fallback on Android if installed | Valid existing selected profiles are preserved, original default remains available |
| [libs/ui/input/FlowBrushGesture.h](../libs/ui/input/FlowBrushGesture.h) | New Qt-independent C++17 class for axis selection, gesture math and limits | Standalone tests exercise the production class |
| [libs/ui/input/KisTouchGestureAction.h](../libs/ui/input/KisTouchGestureAction.h) | Appends `FlowAdjustBrush` enum, adds `inputEvent()` and gesture state | Preserve upstream numeric indexes and reset lifecycle |
| [libs/ui/input/KisTouchGestureAction.cpp](../libs/ui/input/KisTouchGestureAction.cpp) | Registers Flow action; starts, updates and ends it using active canvas resources; adds null-window guard for existing actions | Uses native matcher and actual `KisCanvasResourceProvider`; other action names unchanged |
| [libs/ui/kis_config.cc](../libs/ui/kis_config.cc) | Android default `touchPainting()` disabled and `layerThumbnailSize()` 44 | Persist existing overrides; desktop defaults stay auto and 20 |
| [libs/ui/KisMainWindow.cpp](../libs/ui/KisMainWindow.cpp) | Creates the Android controller after action setup |
| [libs/ui/FlowWorkspace.h](../libs/ui/FlowWorkspace.h) | Window-local overlays, native docker ownership, mode transitions and rail position |
| [libs/ui/kis_node_view_color_scheme.cpp](../libs/ui/kis_node_view_color_scheme.cpp) | Android visibility glyph size 28 and margin 6 | Shared draw and hit-test geometry for layer visibility |
| [plugins/dockers/layerdocker/LayerBox.cpp](../plugins/dockers/layerdocker/LayerBox.cpp) | Android layer toolbar buttons minimum 40×40, icon 26×26 | Uses existing add/delete/raise/lower/properties/duplicate button widgets and actions |
| [packaging/android/apk/src/org/krita/android/MainActivity.java](../packaging/android/apk/src/org/krita/android/MainActivity.java) | Overrides `dispatchGenericMotionEvent()` to intercept qualifying pen barrel hover button press/release | Unhandled events continue to existing Qt path, touchpad forwarding remains |
| [packaging/android/apk/src/org/krita/android/JNIWrappers.java](../packaging/android/apk/src/org/krita/android/JNIWrappers.java) | Declares static native `toggleFlowEraser()` | Declaration and exported C++ JNI symbol must match |
| [krita/main.cc](../krita/main.cc) | Android JNI function posts eraser action to Qt GUI thread | Guard no application, missing window, modal dialog and disabled action |
| [packaging/android/apk/build.gradle](../packaging/android/apk/build.gradle) | Sets new application ID and optional CI version-code calculation | Qt namespace and Java classes retained, build variants keep suffixes |
| [packaging/android/apk/AndroidManifest.xml](../packaging/android/apk/AndroidManifest.xml) | Flow app/activity labels and fully qualified document saver service | Manifest package retained for Qt deploy tool, document saving service class must resolve |
| [packaging/android/apk/flavors/debug/AndroidManifest.xml](../packaging/android/apk/flavors/debug/AndroidManifest.xml) | Debug activity label `Krita Flow Preview` | Debug flavor's application ID suffix remains |
| [packaging/android/apk/flavors/next/AndroidManifest.xml](../packaging/android/apk/flavors/next/AndroidManifest.xml) | Nightly activity label `Krita Flow Next` | Nightly suffix remains |

Additional Flow files introduced by the bootstrap/build commit:

| File | Purpose |
|---|---|
| [flow/import-upstream.sh](import-upstream.sh) | One-time verified source import and patch application |
| [flow/patches/0001-tablet-input.patch](patches/0001-tablet-input.patch) | Historical exact initial source patch |
| [flow/build-android.sh](build-android.sh) | KDE Android build setup, compilation, packaging and APK signing. [setup-updates.py](setup-updates.py) provisions private credentials on the owner’s PC. Publication checks signing identity and version continuity. |
| [flow/test-brush-gesture.cpp](test-brush-gesture.cpp) | Gesture math tests |
| [flow/test-input.sh](test-input.sh) | C++ test and profile binding validation |
| [.github/workflows/import-upstream.yml](../.github/workflows/import-upstream.yml) | Imports upstream and launches Android build |
| [.github/workflows/android.yml](../.github/workflows/android.yml) | Builds ARM64 preview from a source ref |
| [FLOW.md](../FLOW.md) | Product overview, signing and device checklist |

## 5. Native canvas input architecture

```mermaid
flowchart TD
    A["Qt canvas touch and pen events"] --> B["KisInputManager"]
    B --> C["KisShortcutMatcher"]
    P["Krita Flow profile"] --> C
    C --> D["KisTouchGestureAction"]
    C --> E["Existing tool / navigation actions"]
    D --> F["FlowBrushGesture"]
    F --> G["KisCanvasResourceProvider"]
    D --> H["Existing QAction"]
    G --> I["Brush settings and canvas UI"]
    E --> I
```

Important upstream-owned integration points, unchanged in the initial source patch:

| Location | Responsibility |
|---|---|
| `libs/ui/input/kis_input_manager.cpp` | Canvas event filter, touch and tablet handling, touch-hold buffering/timer, suppressing synthesized mouse events, touch cancellation and stroke routing |
| `libs/ui/input/kis_input_manager_p.cpp` | Registers touch shortcuts and exact finger counts, blocks single-finger gestures when touch painting takes precedence, connects profile changes |
| `libs/ui/input/kis_shortcut_matcher.cpp` | Distinguishes tap, drag and hold, tracks the maximum touch count, handles changing contacts, chooses actions and calls begin/update/end |
| `libs/ui/input/kis_touch_shortcut.cpp` | Finger-count and gesture-type matching |
| `libs/ui/input/kis_shortcut_configuration.{h,cpp}` | Serialized shortcut types and numeric gesture enum |
| `libs/ui/input/KisInputProfileMigrator.{h,cpp}` | Upstream input profile migration support |
| `libs/ui/input/kis_alternate_invocation_action.cpp` | Existing alternate tool invocation, including color sampling |
| `libs/ui/input/kis_zoom_and_rotate_action.cpp` | Combined two-finger canvas navigation |
| `libs/ui/kis_canvas_resource_provider.{h,cpp}` | Brush size, opacity, foreground color and per-canvas resource access |
| `libs/ui/kis_paintop_box.cc` | Existing brush controls and canvas resource change notifications |
| `libs/ui/KisViewManager.{h,cpp}` | Active view and resource provider, floating feedback and UI synchronization |

These components have sensitive interaction logic. When diagnosing an input problem, follow the event lifecycle from the originating event through the matcher and action, including release and cancellation. Avoid adding a second global gesture listener that could consume drawing, alter event ordering or duplicate the same action.

### 5.1 Input-profile contract

The Flow profile is installed by CMake and discovered by the existing profile manager. At startup, `KisInputProfileManager::loadProfiles()` reads the saved current profile. A valid saved profile is kept. On Android with no valid selection, Flow is preferred if present, otherwise the upstream default is used. Other platforms continue using the original default.

The profile is currently **version 6**. The native serialization is six hexadecimal fields.

```text
{action-index;shortcut-type;[key,key];mouse-buttons;wheel;gesture}
```

The action section name establishes the action class. The first number identifies the class's behavior and is distinct from the last number, which identifies the touch gesture. For example `f` is hexadecimal 15, the new `FlowAdjustBrush` action index. Touch shortcut type is 4.

| Input | Section and exact value | Source |
|---|---|---|
| Two-finger tap | Touch Gestures `{0;4;[];0;0;2}` | Upstream undo |
| Three-finger tap | Touch Gestures `{1;4;[];0;0;3}` | Upstream redo |
| Four-finger tap | Touch Gestures `{2;4;[];0;0;4}` | Toggle bare canvas in Flow profile |
| Five-finger tap | Touch Gestures `{10;4;[];0;0;5}` | Switch Flow and Classic via action 16 |
| One-finger hold | Alternate Invocation `{4;4;[];0;0;b}` | Upstream merged foreground color sampling |
| Two-finger drag | Zoom and Rotate Canvas `{0;4;[];0;0;7}` | Upstream combined navigation |
| Three-finger drag | Touch Gestures `{f;4;[];0;0;8}` | New Flow action |

The legacy mouse and keyboard mappings copied from Krita Default remain available. The one-finger drag mapping also remains, subject to touch-painting and matcher behavior. The initial Flow profile differs from Krita Default only in its name and the added three-finger drag entry.

When adding a shortcut, append action values or otherwise preserve the existing numeric meanings. If a breaking schema change is necessary, plan and test a versioned migration so customized user profiles remain valid. Add the new default binding and a test of its serialized form. Be careful when changing matcher priority or finger counts since this can cause taps to be recognized as drags, or a third finger to interrupt navigation.

### 5.2 Flow brush-adjust gesture

`KisTouchGestureAction` has the new appended enum `FlowAdjustBrush = 15`. It registers a translated name for the canvas input settings. The class keeps the native action priority at 6.

1. The existing native matcher recognizes a three-finger drag and invokes `begin(FlowAdjustBrush, event)`.
2. The action resets `m_flowActive`, finds the input manager's canvas and current view manager, and verifies the event is a touch event with exactly three points and no released point.
3. It takes the mean of the three point positions as `m_flowOrigin`. It snapshots brush size, opacity and `KisImageConfig(true).maxBrushSize()` into `FlowBrushGesture::begin()`, then marks the gesture active.
4. On subsequent `TouchUpdate` calls, `inputEvent()` requires exactly three points and excludes point presses/releases. It calculates the new centroid and displacement relative to the origin.
5. `FlowBrushGesture::update()` selects an axis once the maximum absolute displacement reaches 12 coordinate units and one axis exceeds the other by a factor of 1.25. The axis remains locked until the next begin. A diagonal movement without a dominant axis does not change either setting.
6. Horizontal motion applies `resources->setOpacity()`. Vertical motion applies `resources->setSize()`. These values belong to the active canvas resource provider, allowing normal brush controls and native brush behavior to remain synchronized.
7. The view manager displays a 750 ms low-priority floating message showing the brush setting.
8. `end()` clears the active flag for the Flow adjustment and returns without triggering an undo/redo or other single-shot action. The next gesture snapshots the then-current settings.

The helper class contains no Qt or document dependency. Its formulas use the original value as the baseline, so each update is absolute relative to the gesture origin. Let `dx` and `dy` be the centroid displacements in Qt canvas-local coordinate units, with positive Y downwards.

```text
size    = clamp(initialSize * 2^(-0.65*dy/120), 0.01, configuredMaximum)
opacity = clamp(initialOpacity + 0.65*dx/300, 0.0, 1.0)
```

Right increases opacity and left reduces it. Up increases diameter and down reduces it.

The threshold is applied after the native matcher recognizes a drag. A very short or fast swipe can therefore be ignored. Current code anchors to the centroid at action begin and does not restore baseline values on cancellation. Upstream Android handling can treat cancellation with more than two fingers as a normal end, notably for system gestures on some tablets. Keep this distinction in mind when testing on different firmware.

#### Extending brush gestures

Prefer changing the math/sensitivity in `FlowBrushGesture.h` and the associated standalone tests. Keep the procedure based on actual canvas resources. If adding a separate settings screen or sensitivity setting, store the user preference through Krita's configuration system, validate ranges and update the active action safely. Preserve the gesture's origin, baseline and axis lock. Device scaling, staggered finger placement and transitions between documents are important cases to test.

### 5.3 Stylus and touch separation

`KisConfig::touchPainting()` now returns `TOUCH_PAINTING_DISABLED` by default on Android. It reads the persisted `touchPainting` entry when one exists. Other platforms retain `TOUCH_PAINTING_AUTO`. The existing `setTouchPainting()` and notifier still manage user changes.

This makes a fresh Android installation stylus-first, but a touch-only device needs the user to enable finger painting in the existing settings. A future touch-only first-launch experience may be desirable. The initial change is a configuration default, not hardware palm-rejection logic.

Keep normal `QTabletEvent` routing intact for pressure, tilt, hover and stroke begin/end. Test simultaneous pen and palm contact, active strokes, multi-finger contact ordering and system gesture cancellation. Control finger painting through the existing setting so the user can recover from incompatible hardware without clearing app data.

## 6. Stylus barrel-button bridge

```mermaid
sequenceDiagram
    participant A as Pen input
    participant B as MainActivity
    participant C as FlowStylusSupport
    participant D as Qt GUI thread
    A->>B: Stylus button or F21 press
    B->>C: handleEraserButton(device)
    C->>C: Deduplicate and request pen vibration
    C->>D: toggleFlowEraser via JNI
    D->>D: Trigger erase_action if enabled
```

`MainActivity.dispatchGenericMotionEvent()` accepts primary or secondary Android stylus button events. `dispatchKeyEvent()` accepts F21 from a device that advertises a stylus source or has a narrowly pen-like name, covering the OPPO/OnePlus vendor path. Both press routes converge in `FlowStylusSupport`.

- A qualifying press logs its route, is deduplicated for 150 ms, toggles the eraser through JNI and requests haptic feedback from the reporting input device.
- Matching generic button releases and F21 key-up events are consumed without another toggle.
- Repeated key-down events are consumed but do not toggle.
- All unrelated events go to the superclass. Upstream touchpad support in `onGenericMotionEvent()` remains untouched.
- The Java static native declaration maps to `Java_org_krita_android_JNIWrappers_toggleFlowEraser(JNIEnv *, jclass)` in `krita/main.cc`.
- The native function checks for a Qt application, queues a function on the application thread, then checks the Krita part, modal widgets, active main window and enabled Flow pen action. Other profiles retain `erase_action`.

Flow uses Krita’s separate pen and eraser tablet preset slots. Both selection actions return to the freehand tool. The window property `flowEraserSlot` keeps the selected eraser active when switching from touch to pen. Presets changes the current slot. A physical stylus button reported as a middle button also follows the pen path on stylus devices.

Some styluses report a mouse button or another vendor key, and Android or vendor firmware may consume a barrel event before the app receives it. Do not assume the implemented MotionEvent and F21 routes cover every pen. First collect actual events on the Find N5, Tab S11 Ultra and representative devices. Avoid recording canvas content or unrelated sensitive input in diagnostics.

Useful diagnostic command:

```bash
adb logcat -s krita.MainActivity krita.FlowStylus
```

If expanding support, identify the exact Android event path, extend the existing transition/deduplication boundary, preserve Qt stroke delivery, and ensure one press causes one toggle. Keep JNI class/method/signature and UI-thread dispatch synchronized. A later customizable short-press/hold distinction should include cancellation, focus loss, release and previous tool restoration tests.

## 7. Tablet interface architecture

Flow's first UI uses native Qt Widgets integrated into `KisMainWindow`. The normal canvas and complete desktop-capability UI remain intact. Flow's current toolbar and layer sizing are initial improvements, not the completed minimal workspace.

### 7.1 Flow workspace

On Android the first document starts in Flow. [FlowMode.h](../libs/ui/FlowMode.h) tracks the chosen workspace independently of temporary bare canvas. Four fingers toggle bare canvas via flow_hide_controls. Five fingers swap workspaces via flow_swap_workspace and clear bare canvas. The serialized shortcuts remain 2 and 16 for saved profiles. File → Classic uses the same swap action. The native Canvas Only command in Classic enters bare canvas and keeps Classic as the return destination.

[KisViewManager.cpp](../libs/ui/KisViewManager.cpp) forces standard chrome off for a Flow canvas session without changing the user's visibility preferences. Skip delayed canvas layout restoration in this session. FlowWorkspace hides outgoing controls before restoring the next layout while keeping the Android rendering surface active. A queued check after Qt show and child polish events hides late dockers and document tabs only while the compact workspace is active. Flow sessions hide scrollbars without requesting a fullscreen window transition. FlowWorkspace coalesces view changes, and KisMainWindow schedules a redraw in place for Flow and Xiaomi-family devices. MainActivity recognizes POCO and Redmi brands. Deferred pan compensation checks the current view and transition before touching the controller. If Android closes an expanded toolbar instead of switching, retry once on the next event loop turn unless another transition superseded it. Allow the native normal layout to restore when the action unchecks. Leave other input profiles on native canvas behavior.

Keep overlays outside the saved dock layout. The grip saves normalized coordinates in QSettings on release. Size uses a logarithmic slider, opacity a linear one. User slider actions write to the active canvas resource provider. Relevant canvas resource and tool changes schedule a single refresh within 32 ms. The timer stays off when idle or in the background.

### 7.2 Layers

The initial Flow patch does not replace the layer model or create new layer commands. It changes existing presentation defaults:

| Control | Upstream | Android Flow |
|---|---:|---:|
| Default layer thumbnail size | 20 | 44 |
| Visibility icon size | 16 | 28 |
| Visibility margin | 2 | 6 |
| Six layer toolbar button icons | 22×22 | 26×26 |
| Six layer toolbar button minimum size | Upstream layout | 40×40 |

The thumbnail default is stored through existing `KisConfig::layerThumbnailSize()` and `setLayerThumbnailSize()`; a saved override remains effective. The dimensions in this table are Qt coordinate units and may scale with Android UI configuration. Visibility drawing and geometry use the shared `KisNodeViewColorScheme`.

For the future layer panel, start from these upstream components:

| Component | Role |
|---|---|
| `plugins/dockers/layerdocker/LayerBox.{h,cpp}` | Native docker, view setup and layer commands |
| `plugins/dockers/layerdocker/WdgLayerBox.ui` | Existing layer control layout |
| `plugins/dockers/layerdocker/NodeView.{h,cpp}` | Existing node view interactions |
| `plugins/dockers/layerdocker/NodeDelegate.{h,cpp}` | Layer-row rendering, controls and hit-test behavior |
| `plugins/dockers/layerdocker/NodeViewVisibilityDelegate.{h,cpp}` | Visibility-column presentation |
| `libs/ui/kis_node_view_color_scheme.{h,cpp}` | Shared row, thumbnail and visibility geometry |
| `libs/ui/kis_node_model.{h,cpp}` | Existing node model |
| `libs/ui/kis_node_manager.{h,cpp}` | Node selection and document edit orchestration |

Verify the actual model roles and operations at the time of modification. Use the native node model and native actions for visibility, selection, reordering, layer edits and grouping so the legacy panel, undo stack and document are synchronized. A simplified presentation should continue to support groups, masks, filter/vector layers, locking, blending, opacity and advanced properties. Distinguish alpha lock and alpha inheritance. Do not implement destructive merging or automatic grouping as a UI-only shortcut without using the appropriate native operation and undo command.

### 7.3 Floating panels

One panel at a time borrows the widget of KisLayerBox, PresetDocker or ColorSelectorNg. Always return it to its original dock via closePanel on dismissal or view change. Only the temporary action grids should be deleted. The shield consumes outside input through release to avoid an accidental stroke. The swatch reads the active foreground color. Keep actual color editing in the native selector.

## 8. Configuration and persistent identifiers

| Name | Type | Behavior |
|---|---|---|
| `Krita Flow` | Input profile name | Preferred when no valid saved profile on Android |
| `Krita Default` | Original input profile | Preserved on all platforms |
| `PROFILE_VERSION=6` | Serialized schema | Changing requires migration and tests |
| `FlowAdjustBrush=15` | Action index | Append future action indexes or use compatible migration |
| `touchPainting` | Existing saved setting | Default disabled on Android, user overrides stay |
| `layerThumbnailSize` | Existing saved setting | Default 44 on Android, user overrides stay |
| `Flow/fileBar` | QSettings QPointF | Normalized File, Undo and Redo bar position |
| `Flow/rail` | QSettings QPointF | Normalized slider position |
| `flowStylusHapticStrength` | Android setting, integer 0–100 | Stylus-button feedback strength; 0 disables feedback, default 50 |
| `ColorSelectorNg`, `KisLayerBox`, `PresetDocker` | Native docker IDs | Link toolbar controls to existing panels |
| `io.github.oanderso.kritaflow` | Regular Android application ID | Distinct from official Krita and legacy Preview |
| `io.github.oanderso.kritaflow.debug` | Legacy debug Preview install ID | Retained for separate development builds |
| `io.github.oanderso.kritaflow.next` | Nightly install ID | Existing Gradle suffix applied to Flow base |
| `org.krita` | Gradle namespace and manifest package | Kept for Qt Android tooling |
| `org.krita.android` | Java class package and JNI symbols | Kept for native and Android component resolution |
| `org.krita.android.DocumentSaverService` | Android service class | Fully qualified in changed manifest |

Package ID, namespace, class names and app label serve different purposes. Changing one does not imply the others must change. Protect the install identity, signatures, save locations, Android file intents, service declarations and JNI class resolution when changing branding or build variants.

The initial Flow APK still has upstream images and much of upstream product metadata. Future visual branding work should preserve appropriate attribution and check the app icon, About screen, store integrations and Android label behavior.

### 8.1 Stylus eraser and haptic feedback

Android stylus handling is split deliberately across Java and native Krita code:

| Component | Responsibility |
|---|---|
| `MainActivity.dispatchGenericMotionEvent()` | Recognizes primary/secondary stylus barrel-button press and release events |
| `MainActivity.dispatchKeyEvent()` | Recognizes the F21 key path emitted by some OPPO/OnePlus pen firmware |
| `FlowStylusSupport` | Identifies pen devices, deduplicates overlapping reports, invokes the eraser JNI bridge and requests input-device vibration |
| `JNIWrappers.toggleFlowEraser()` / `krita/main.cc` | Queues the Flow pen action on the Qt GUI thread |
| `KisConfig::flowStylusHapticStrength()` | Persists the Android preference with a range of 0–100 and a default of 50 |
| Tablet Settings | Exposes the strength slider and sends changes to the Java bridge immediately |

`FlowStylusSupport` requests the `Vibrator` associated with the actual Android `InputDevice`. On Android 12 and later it uses the device's `VibratorManager`; on older supported Android versions it uses `InputDevice.getVibrator()`. It intentionally has no system-vibrator fallback. A pen without an exposed vibrator still toggles the eraser but does not vibrate the tablet body. Hardware with amplitude control maps 1–100 to Android amplitude 1–255. Other pen hardware approximates strength with a 4–22 ms pulse. A setting of 0 skips vibration entirely.

The F21 fallback is accepted only from a device that advertises a stylus source or has a narrowly pen-like device name. A 150 ms monotonic debounce protects against firmware that reports one physical press through both MotionEvent and key paths. Do not remove this boundary or forward F21 to both Java and Qt: the upstream Android integration can translate high function keys into mouse clicks, which would produce duplicate or unrelated actions.

The Java SharedPreferences value is only an early-start cache. `KisConfig` remains the authoritative user setting; startup and preference application synchronize its value to Java. Keep the Java method name and signature `org/krita/android/FlowStylusSupport.setHapticStrength(I)V` synchronized with both C++ call sites.

## 9. Suggested extension points

Use this map to select the smallest sensible place to implement a feature.

| Desired change | Start here | Verify |
|---|---|---|
| New tap, drag, hold or gesture binding | Flow profile, `KisTouchGestureAction`, upstream matcher as needed | Existing canvas painting, gesture conflicts, saved profiles |
| Gesture sensitivity or feedback | `FlowBrushGesture.h` and native action | Math limits, axis lock, device scale, onscreen messages |
| Pen button modes or hardware support | `MainActivity.java`, `FlowStylusSupport.java`, JNI wrapper and native action | Actual event logs, one press/one toggle, pen stroke continuity, input-device haptics |
| Right toolbar and minimized workspace | `KisMainWindow.cpp` and native Qt action/tool APIs | Focus, visibility, resize, existing actions and keyboard |
| Custom brush size/opacity sliders | Active `KisCanvasResourceProvider` and existing brush-control handlers | Shared size, opacity, presets and document switching |
| Touch-friendly layer list and swipe actions | LayerBox, NodeView, NodeDelegate and native node model | Groups, masks, ordering, opacity, visibility, locks and undo |
| Color popover and history | Existing native color selector and active foreground resource | Color sampling, color space, history, outside taps |
| Independent eraser preset | Native eraser preset action and brush resource system | Preserve prior preset, size, opacity and pressure |
| New configuration screen | `KisConfig`, existing preferences and input-profile UI | Defaults, saved overrides, migrations and usability |
| APK build and dependencies | `flow/build-android.sh` and GitHub workflows | Full compile, native libs, artifact and signing identity |

## 10. Maintenance and upstream updates

Keep new UI or input features in normal source commits with corresponding tests. Centralize fork-specific build helpers under `flow/` where useful, and extend native source at its existing integration point. Update this document for new files, state machines, settings and changes to ownership boundaries.

When advancing to a newer upstream Krita version, compare the source snapshot and Flow-specific edits, including upstream changes to profiles, the matcher, widgets, actions, Java/JNI and packaging. Preserve license notices. Resolve differences deliberately and run focused as well as native build/device tests. A source snapshot or patch being cleanly applied alone does not establish behavioral compatibility.

The one-time import script skips import when the source tree already exists. Normal upstream upgrades need a separate reviewed update strategy. Do not treat that script as an automatic upgrade tool.

Before marking a feature complete, record what was actually validated. Use the [build and regression testing reference](BUILD_AND_TEST.md) to distinguish calculation tests, compiled APKs, installation and physical-device acceptance.

### Android canvas dimensions

The New Image widget uses `libs/ui/widgets/FlowCanvasSizes.h` to set 64 px
steps on the pixel spin boxes and populate a separate aspect ratio dropdown.
Sizes use integer multiples of the displayed ratio near 1,000,000 or 1,500,000
pixels. The step is relative to the current value. Manual edits are unrestricted
and return the dropdown to Custom. Existing document presets remain separate.


### Flow workspace controls

`libs/ui/FlowControls.h` paints both grips without a symbol font and styles the
slider panel. File opens the native layer importer, reference tool, preferences
and a standalone ShortcutSettingsTab with Krita shortcut schemes. Tools exposes
HSV, per-channel curves, Color to Alpha and Split Alpha into Mask (Opacity from
Alpha). The native reference decoration moves with the canvas and stays out of
the exported painting.

### Flow tool bar and references

FlowIcons.h supplies scalable, font-independent marks. The top bar contains
Brush, Eraser, Fill, Tools, Layers and References. Double taps open the active
preset chooser or the shared tool options docker. The swatch drags separately
and saves its normalized position in Flow/color.

FlowCanvasInput.h runs before pan recognition for Android Flow. Flow/middlePen
defaults to true and can be disabled in Display → Canvas Decorations. Use that
page's Color Wheel to edit Krita's canvas border without modifying image pixels.
The Android layer importer can resize the temporary source document to canvas
dimensions before copying its layers.

FlowReferences.h uses the document reference layer, native shape editing and
undo commands. A hidden reference saves flow-visible="0" separately from its
opacity. Other readers that ignore this extension may show a hidden reference.


### Preset editing, layer previews and gesture feedback

FlowWorkspace attaches FlowBrushChips to the native preset list only while borrowing its panel. FlowBrushTap counts completed taps on the same resource. The third triggers show_brush_editor after the panel closes. A 450 ms stationary hold toggles selection by resource ID. FlowBrushTags uses native tag models for bulk assignment and prompts after library import for the presets and tips in that storage. Back cancels selection. Move Brushes enables drag to insert with edge scrolling and a highlighted destination. Outside move mode, dragging scrolls. KisTagFilterResourceProxyModel uses Flow/presetOrder in QSettings to rank saved filenames and bundle names, keeping filtered-out resources in the full catalog. Classic keeps its default sorting.

The borrowed Layers widget is visible while its parent dock is hidden. LayerBox::setFlowPanelVisible reconnects the node model to the active canvas idle tasks and releases it on close. The original dock visibility path remains available.

KisTouchGestureAction uses FlowSizePreview on Android. It transforms the brush engine’s full-pressure outline with the image-to-widget transform and falls back to the nominal diameter for an empty outline. This is cursor feedback. It cannot predict every textured stroke or pressure response.

### Configuration transport and signing

KisDlgPreferences asks the Android FlowBackup class to open the document picker. FlowArchive handles ZIP format 1, manifest.json and a trailing file count. Qt supplies the app-specific directories and flushes settings and tag files. Import validates entries and stages into private storage. MainActivity applies the staged files before Qt starts, with a rollback journal. No live resource database is restored. Krita reads the tag files during startup. Use trusted backups only.

FLOW_REGULAR selects the regular app label and ID and disables debugging. A configured private signer enables the stable release. Otherwise package-installer.sh ships the Android Gradle Plugin’s Apache-licensed apksig library, FlowInstaller and the payload. The helper verifies its output and keeps the permanent signing key on the owner’s PC. The build checks two isolated signing passes. Never distribute a private key in an artifact.

### Pixel Perfect

The Android preset Flow_Pixel_Perfect.kpp uses the native paintbrush engine with FlowPixelPerfect enabled. KisToolFreehandHelper checks the preset flag and active Pixel Art tags once per stroke. FlowPixelPath joins samples at pixel centers and reports removable orthogonal corners. The helper delays one point and flushes the endpoint on release, keeping all painting in the selected brush engine. The Flow/pixelPerfectInstalled setting seeds the preset once on same-version APK upgrades.

### Android resource imports and display efficiency

Use File → Import Brushes for supported libraries, presets and tips. File → Libraries
opens the native library manager. Android document providers can return opaque
content URIs. KisAndroidUtils::stageResource calls MainActivity.stageFlowResource
to stream the selected document into a private temporary directory using the
provider display name. The caller keeps the directory alive until the synchronous
import finishes. The normal Krita storage or preset loader still validates the
contents. MyPaint presets use the installed MyPaint loader, without requiring a
separate preview PNG. Brush tips are distinct from complete painting presets.

FlowWorkspace routes Close Artwork through Krita’s file_close action. In compact
mode it hides the docks and document tabs, leaving dock tab visibility to Qt.
Hiding QMainWindow's own dock tabs triggers a continuous show/hide loop on Android.
Only new or restored Classic controls and their containers need a deferred check.

On Android, KisSelectionDecoration updates the overlay for one eight-step cycle
after a selection change, then leaves a static dashed outline. The timer also
stops for inactive views and hidden selections. Desktop animation is unchanged.

FlowControls::orient changes the existing layout and resets slider constraints on
each axis change. All three bars use a 60-unit cross axis, with 18-unit tracks and 44-unit handles on the brush rail. Android defaults to a
60 FPS canvas limit when no explicit value is saved. On builds with Qt update
compression, a busy GPU gets one pending retry after 8 ms with combined damage.
