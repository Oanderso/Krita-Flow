#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -eo pipefail
src=$(cd "$(dirname "$0")/.." && pwd)
cd "$src"
export KDECI_ANDROID_ABI="${KDECI_ANDROID_ABI:-arm64-v8a}"
# The KDE builder sets the SDK/NDK and host tools in this script.
source /var/lib/ci-files/setup-environment.sh
set -u
export KDECI_WORKDIR_PATH=/tmp/flow-build
export KDECI_CACHE_PATH=/tmp/flow-cache/artifacts
export KDECI_CC_CACHE=/tmp/flow-cache/ccache
export KDECI_GITLAB_SERVER=https://invent.kde.org/
export KDECI_PACKAGE_PROJECT="teams/ci-artifacts/krita-android-$KDECI_ANDROID_ABI"
export KDECI_BUILD_TYPE=Release
export KDECI_COMPRESS_PACKAGES_ON_DOWNLOAD=False
export KDECI_SKIP_ECM_ANDROID_TOOLCHAIN=True
export KRITACI_ANDROID_PACKAGE_TYPE=debug
export FLOW_REGULAR=1
export KDECI_EXTRA_CMAKE_ARGS='-DHIDE_SAFE_ASSERTS=OFF -DBUILD_TESTING=OFF -DBUILD_WITH_QT6=OFF'
export CI_COMMIT_REF_PROTECTED=true
mkdir -p "$KDECI_WORKDIR_PATH" "$KDECI_CACHE_PATH" "$KDECI_CC_CACHE"
git config --global --add safe.directory "$src"
fetch_pinned() {
    local url=$1 sha=$2 dest=$3
    git init -q "$dest"
    git -C "$dest" fetch --depth=1 "$url" "$sha"
    git -C "$dest" checkout --detach FETCH_HEAD
    test "$(git -C "$dest" rev-parse HEAD)" = "$sha"
}
fetch_pinned https://invent.kde.org/packaging/krita-deps-management.git 3e9eb8a143c114aa33520421a67c8edfeef649ee /tmp/krita-deps-management
fetch_pinned https://invent.kde.org/packaging/krita-ci-utilities.git b591f0ef834d061329707e8841b97ff6a0b3c48b /tmp/krita-deps-management/ci-utilities
export KDECI_REPO_METADATA_PATH=/tmp/krita-deps-management/repo-metadata
export CMAKE_TOOLCHAIN_FILE=/tmp/krita-deps-management/tools/android-toolchain-krita.cmake
python3 -m venv /tmp/flow-venv --upgrade-deps
source /tmp/flow-venv/bin/activate
python -m pip install -r /tmp/krita-deps-management/requirements.txt
unset VIRTUAL_ENV
python -u /tmp/krita-deps-management/tools/generate-deps-file.py -s /tmp/krita-deps-management/latest/krita-deps.yml -o .kde-ci.yml
python -u /tmp/krita-deps-management/ci-utilities/run-ci-build.py --project krita --branch master --platform "Android/$KDECI_ANDROID_ABI/Qt5/Shared" --only-build --skip-publishing 2>&1 | tee /out/build-krita.log
python -u build-tools/ci-scripts/build-android-package.py 2>&1 | tee /out/build-apk.log
shopt -s nullglob
apks=("$KDECI_WORKDIR_PATH"/krita/_packaging/*.apk)
(( ${#apks[@]} == 1 )) || { echo "Expected one APK, got ${#apks[@]}"; exit 1; }
apksigner="$KDECI_ANDROID_SDK_ROOT/build-tools/36.0.0/apksigner"
if [[ -n "${FLOW_KEYSTORE_BASE64:-}${FLOW_KEYSTORE_PASSWORD:-}${FLOW_KEY_PASSWORD:-}${FLOW_KEY_ALIAS:-}" ]]; then
    : "${FLOW_KEYSTORE_BASE64:?}"
    : "${FLOW_KEYSTORE_PASSWORD:?}" "${FLOW_KEY_ALIAS:?}" "${FLOW_KEY_PASSWORD:?}"
    keyfile=$(mktemp)
    trap 'rm -f "$keyfile"' EXIT
    printf '%s' "$FLOW_KEYSTORE_BASE64" | base64 -d > "$keyfile"
    "$apksigner" sign --ks "$keyfile" --ks-key-alias "$FLOW_KEY_ALIAS" --ks-pass env:FLOW_KEYSTORE_PASSWORD --key-pass env:FLOW_KEY_PASSWORD --out "/out/Krita-Flow-$KDECI_ANDROID_ABI.apk" "${apks[0]}"
else
    echo 'No repository signing key. Preparing the offline personal APK maker.'
    cp "${apks[0]}" "/out/Krita-Flow-$KDECI_ANDROID_ABI.apk"
fi
apk="/out/Krita-Flow-$KDECI_ANDROID_ABI.apk"
"$apksigner" verify --verbose --print-certs "$apk" | tee /out/certificate.txt
if [[ -n "${FLOW_BUILD_NUMBER:-}" ]]; then
    badging=$("$KDECI_ANDROID_SDK_ROOT/build-tools/36.0.0/aapt" dump badging "$apk")
    expected="package: name='io.github.oanderso.kritaflow' versionCode='$((6000000 + FLOW_BUILD_NUMBER))'"
    [[ "$badging" == "$expected"* ]] || { echo "Unexpected APK package or version code"; exit 1; }
    grep -q "^application-label:'Krita Flow'" <<< "$badging"
    grep -q "native-code: .*'arm64-v8a'" <<< "$badging"
    if grep -q '^application-debuggable' <<< "$badging"; then exit 1; fi
    if [[ -n "${FLOW_KEYSTORE_BASE64:-}" ]]; then
        digest=$(awk '/^Signer #1 certificate SHA-256 digest:/ { print $NF }' /out/certificate.txt)
        [[ "$digest" =~ ^[[:xdigit:]]{64}$ ]]
        printf '%s %s\n' "$digest" "$((6000000 + FLOW_BUILD_NUMBER))" > /out/flow-signing.txt
    fi
fi
if [[ -z "${FLOW_KEYSTORE_BASE64:-}" ]]; then
    mv "$apk" /out/Krita-Flow.payload
    rm -f /out/certificate.txt
    bash flow/package-installer.sh
fi

# Make a separately installable APK for the one-time tablet test release.
# Reuse the compiled native libraries and package with a distinct application ID.
if [[ -z "${FLOW_KEYSTORE_BASE64:-}" && -n "${FLOW_BUILD_NUMBER:-}" ]]; then
    rm -f -- "${apks[@]}"
    FLOW_TABLET_TEST=1 python -u build-tools/ci-scripts/build-android-package.py 2>&1 | tee /out/build-tablet-test.log
    test_apks=("$KDECI_WORKDIR_PATH"/krita/_packaging/*.apk)
    (( ${#test_apks[@]} == 1 ))
    test_badging=$("$KDECI_ANDROID_SDK_ROOT/build-tools/36.0.0/aapt" dump badging "${test_apks[0]}")
    test_identity="package: name='io.github.oanderso.kritaflow.tablettest' versionCode='$((6000000 + FLOW_BUILD_NUMBER))'"
    [[ "$test_badging" == "$test_identity"* ]]
    grep -q "^application-label:'Krita Flow Tablet Test'" <<< "$test_badging"
    grep -q "native-code: .*'arm64-v8a'" <<< "$test_badging"
    if grep -q '^application-debuggable' <<< "$test_badging"; then exit 1; fi
    "$apksigner" verify --verbose "${test_apks[0]}"
    cp "${test_apks[0]}" /out/Krita-Flow-Tablet-Test-arm64.apk
fi
