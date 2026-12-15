# Krita Flow development guidance

This repository is an independent Android-focused source fork of KDE Krita. Its goal is a comfortable stylus-first tablet drawing experience with a minimal, touch-friendly interface and full access to Krita's painting engine and advanced tools. The Samsung Galaxy Tab S11 Ultra is the first acceptance device. General Android compatibility, including touch-only tablets and external keyboards and mice, is also a goal.

## Start here

- [FLOW.md](FLOW.md) is the product overview and current preview feature list.
- [flow/DESIGN.md](flow/DESIGN.md) describes the upstream baseline, complete source-change inventory, event and UI architecture, configuration contracts, known gaps, and recommended extension points.
- [flow/BUILD_AND_TEST.md](flow/BUILD_AND_TEST.md) explains how the native Android build works, how to diagnose failures, and which tests to run for each change.
- [README.md](README.md) retains the original upstream project documentation.

Read the relevant sections and inspect the current implementation before editing. If these documents and the current source differ, verify the source and update the stale documentation.

## Source baseline

The upstream source was imported from KDE Krita tag `v6.0.5`, commit `1706bc8e0469b330017001fe9ddf89ddbfe15950`. Source is already present in this repository. The Android build follows the upstream Qt 5 path, which reports version 5.3.5 at this baseline.

- Initial upstream snapshot in this repository is commit `6b16798901f00c3ee7691bfb4be5a215ef09e40d`.
- Initial Flow source changes are commit `691a33634b83eaacaa06b8f48d42f4802548b810`.
- The original patch in `flow/patches/0001-tablet-input.patch` is a historical import record. Make subsequent changes directly in the source tree.
- Inspect the current HEAD and working-tree status before editing. For a baseline comparison, run `git diff 6b16798901f00c3ee7691bfb4be5a215ef09e40d HEAD -- <path>`.

## Preserve these behaviors

- Use native Krita actions, tools, canvas resources, layer models and document APIs. Ensure new UI controls work with keyboard shortcuts, undo, existing brush settings and document switching.
- Keep tablet-specific defaults and presentation scoped to Android where appropriate. Retain the original Krita Default input profile, a usable finger-painting setting, and access to desktop features. Respect existing users' saved preferences.
- Extend the native canvas shortcut system for touch interactions. Preserve pressure, tilt, pen stroke delivery, two-finger navigation, one-finger sampling, multi-finger undo/redo, cancellation and palm rejection. See the design document before touching the matcher or adding an event filter.
- Keep existing serialized action and gesture values stable, or implement an explicit compatible migration. Profile version 6 and its hexadecimal format are described in the design document.
- Keep Android application identity separate from the Java namespace and JNI names. Flow's debug APK is `io.github.oanderso.kritaflow.debug`. Existing installs also depend on matching signing certificates and nondecreasing version codes.
- Keep existing upstream copyright and licensing notices, file compatibility, saving and autosave behavior intact. Do not include private signing keys or secrets in source, logs or documentation.

## Practical workflow

1. Identify the smallest relevant subsystem using the change map in the design document. Check how upstream handles the same operation before creating a new path.
2. Implement and test the change directly in the source tree. Use existing Qt/Krita ownership, actions, settings and localization conventions.
3. Run `bash flow/test-input.sh` for changes affecting input or the native integration. Add test cases for new gesture behavior. Run the relevant upstream tests when practical. For a source or packaging change, use the Android arm64 workflow to compile and package the result.
4. Validate the relevant device scenarios in the test document. Clearly distinguish unit-test results, successful compilation, APK installation and hardware-verified behavior. If hardware is unavailable, identify remaining checks.
5. Update the design map, configuration notes and current feature status for meaningful architectural changes, including any new files or persistent identifiers.

The preview must remain honest about its maturity. A native stylus handler being present does not prove that Samsung's firmware delivers its events. A passing gesture calculation test does not prove the whole Qt input path or APK works on a physical device.

Documentation-only updates generally do not require another lengthy native build. Any necessary compatibility change is welcome when supported by the task and evidence. Explain its migration and validation in the documentation.
