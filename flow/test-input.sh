#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test_binary=$(mktemp)
trap 'rm -f "$test_binary"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror flow/test-brush-gesture.cpp -o "$test_binary"
"$test_binary"
python3 - <<'PY'
import configparser
p = configparser.ConfigParser()
p.read('krita/data/input/kritaflow.profile')
assert p['General']['name'] == 'Krita Flow'
assert p['General']['version'] == '6'
a = set(p['Touch Gestures'].values())
assert {'{0;4;[];0;0;2}', '{1;4;[];0;0;3}', '{f;4;[];0;0;8}'} <= a
assert {'{2;4;[];0;0;4}', '{10;4;[];0;0;5}'} <= a
assert '{4;4;[];0;0;b}' in p['Alternate Invocation'].values()
assert '{0;4;[];0;0;7}' in p['Zoom and Rotate Canvas'].values()
print('Brush gesture calculations and input profile bindings passed')
PY

python3 - <<'PY'
from pathlib import Path
import xml.etree.ElementTree as ET

manifest = Path('packaging/android/apk/AndroidManifest.xml').read_text()
activity = Path('packaging/android/apk/src/org/krita/android/MainActivity.java').read_text()
stylus = Path('packaging/android/apk/src/org/krita/android/FlowStylusSupport.java').read_text()
config_h = Path('libs/ui/kis_config.h').read_text()
config_cc = Path('libs/ui/kis_config.cc').read_text()
preferences = Path('libs/ui/dialogs/kis_dlg_preferences.cc').read_text()

ET.parse('packaging/android/apk/AndroidManifest.xml')
ET.parse('libs/ui/forms/wdgtabletsettings.ui')
assert 'android.permission.VIBRATE' in manifest
assert 'KeyEvent.KEYCODE_F21' in activity
assert 'FlowStylusSupport.handleEraserButton' in activity
assert 'BUTTON_DEBOUNCE_MS' in stylus
assert 'device.getVibratorManager()' in stylus
assert 'device.getVibrator()' in stylus
assert 'system vibrator' in stylus and 'getSystemService' not in stylus
assert 'JNIWrappers.toggleFlowEraser()' in stylus
assert 'flowStylusHapticStrength' in config_h and 'qBound(0, value, 100)' in config_cc
assert 'intFlowStylusHapticStrength' in preferences
print('Stylus eraser and input-device haptic source checks passed')
PY

(
    classes=$(mktemp -d)
    trap 'rm -rf "$classes"' EXIT
    javac -d "$classes" packaging/android/apk/src/org/krita/android/DocumentSaverStartup.java flow/TestDocumentSaverStartup.java
    java -cp "$classes" org.krita.android.TestDocumentSaverStartup
)

(
    classes=$(mktemp -d)
    trap 'rm -rf "$classes"' EXIT
    javac -d "$classes" packaging/android/apk/src/org/krita/android/FlowArchive.java flow/TestFlowArchive.java
    java -cp "$classes" org.krita.android.TestFlowArchive
)

c++ -std=c++17 -Wall -Wextra -Werror flow/test-brush-taps.cpp -o "$test_binary"
"$test_binary"
echo "Flow brush tap timing, target changes and cancellation passed"

(
    resource_classes=$(mktemp -d)
    trap 'rm -rf "$resource_classes"' EXIT
    javac -d "$resource_classes" packaging/android/apk/src/org/krita/android/FlowResourceFile.java flow/TestResourceFile.java
    java -cp "$resource_classes" org.krita.android.TestResourceFile \
        libs/resources/tests/data/bundles/test1.bundle benchmarks/data/AutoBrush_70px_rotated.kpp \
        plugins/paintops/mypaint/tests/data/basic.myb libs/brush/tests/data/brush.gbr libs/brush/tests/data/brush.gih libs/brush/tests/data/brushes_by_mar_ka_d338ela.abr
)

c++ -std=c++17 -Wall -Wextra -Werror flow/test-pixel-path.cpp -o "$test_binary"
"$test_binary"
echo "Pixel Perfect corners, repeated samples, reversals and sparse paths passed"
