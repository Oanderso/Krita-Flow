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
assert '{4;4;[];0;0;b}' in p['Alternate Invocation'].values()
assert '{0;4;[];0;0;7}' in p['Zoom and Rotate Canvas'].values()
print('Brush gesture calculations and input profile bindings passed')
PY
