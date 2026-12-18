#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
# Use the Apache-licensed Android Gradle Plugin signing library, not the SDK tools.
lib=$(find "${GRADLE_USER_HOME:-$HOME/.gradle}/caches/modules-2/files-2.1/com.android.tools.build/apksig" -name 'apksig-[0-9]*.jar' ! -name '*-sources.jar' | sort -V | tail -1)
test -s "$lib"
cp "$lib" /out/apksig.jar
cp /usr/share/common-licenses/Apache-2.0 /out/LICENSE-apksig.txt
echo 'Android apksig (Android Open Source Project), Apache License 2.0. Used unmodified.' > /out/NOTICE.txt
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
javac --release 17 -cp "$lib" -d "$tmp" flow/FlowInstaller.java
printf 'Main-Class: FlowInstaller\nClass-Path: apksig.jar\n' > "$tmp/manifest"
jar cfm /out/Make-APK.jar "$tmp/manifest" -C "$tmp" FlowInstaller.class
printf '@echo off\r\ncd /d "%%~dp0"\r\njava -jar Make-APK.jar\r\nif errorlevel 1 pause\r\n' > /out/Make-APK.cmd
cat > /out/README.txt <<'INFO'
Extract everything to one folder on your computer. Install a full JDK 17 or newer.
Windows: double-click Make-APK.cmd
Linux or macOS: run java -jar Make-APK.jar
Open the resulting Krita-Flow-arm64.apk on Android. It installs beside Preview.
Always use the same user account. Back up ~/.krita-flow-signing privately.
Never share that directory. Each new build reuses your key to support Update.
If using another PC, restore both signing files there first.
Do not uninstall Preview to install regular Krita Flow.
INFO
# Sign twice in isolation, check both signatures with Android build-tools, then discard.
mkdir "$tmp/home"
cp /out/{Make-APK.jar,apksig.jar,Krita-Flow.payload} "$tmp/"
for round in 1 2; do
    java -Djava.awt.headless=true -Duser.home="$tmp/home" -jar "$tmp/Make-APK.jar"
    "$KDECI_ANDROID_SDK_ROOT/build-tools/36.0.0/apksigner" verify --print-certs "$tmp/Krita-Flow-arm64.apk" |
        grep 'certificate SHA-256 digest:' > "$tmp/signature-$round"
done
cmp "$tmp/signature-1" "$tmp/signature-2"
echo "Verified two locally signed APKs with identical certificates."
cp flow/install-device.py /out/
