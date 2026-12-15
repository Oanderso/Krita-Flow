#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
upstream_tag=v6.0.5
upstream_commit=1706bc8e0469b330017001fe9ddf89ddbfe15950
if [[ -f CMakeLists.txt ]]; then
    echo 'Upstream source already imported; skipping one-time import.'
else
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    git clone --depth 1 --branch "$upstream_tag" https://github.com/KDE/krita.git "$tmp/krita"
    test "$(git -C "$tmp/krita" rev-parse HEAD)" = "$upstream_commit"
    # Import every tracked file, including license notices and Android packaging.
    git -C "$tmp/krita" archive HEAD | tar -xf -
    git config user.name 'Krita Flow CI'
    git config user.email '41898282+github-actions[bot]@users.noreply.github.com'
    git add -A
    git commit -m "Import KDE Krita $upstream_tag ($upstream_commit)"
    git apply --check flow/patches/0001-tablet-input.patch
    git apply --index flow/patches/0001-tablet-input.patch
    bash flow/test-input.sh
    git commit -m 'Implement Flow Android tablet input and quick controls'
    # Use ordinary fast-forward push. A competing commit will stop the import.
    git push origin HEAD:main
fi
if [[ -n "${GITHUB_OUTPUT:-}" ]]; then
    echo "source_commit=$(git rev-parse HEAD)" >> "$GITHUB_OUTPUT"
fi
