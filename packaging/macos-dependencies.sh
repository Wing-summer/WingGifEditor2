#!/usr/bin/env bash
# Copyright (C) 2026 WingSummer
# SPDX-License-Identifier: AGPL-3.0-only
set -euo pipefail

# CMake 3.31 bases Darwin rpath support on the host macOS version.
python -m pip install --disable-pip-version-check 'cmake==4.1.3'
cmake_bin="$(python -c 'import sysconfig; print(sysconfig.get_path("scripts"))')"
printf '%s\n' "$cmake_bin" >> "$GITHUB_PATH"
"$cmake_bin/cmake" --version

root="$(realpath -m "$1")"
mkdir -p "$root"
cd "$root"

fetch() {
    curl --fail --silent --show-error --location --retry 3 --proto '=https' "$1" -o "$2"
}

if [[ ! -d qt ]]; then
    qt_version="$("$QT_ROOT_DIR/bin/qmake" -query QT_VERSION)"
    python "$GITHUB_WORKSPACE/build/WingSetup/ci/macos-qt.py" qt "$qt_version"
fi

fetch https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-20.1.2/compiler-rt/lib/builtins/os_version_check.c \
    availability.c
printf 'WINGGIF_DARWIN_QT=%s/qt\n' "$root" >> "$GITHUB_ENV"
printf 'WINGGIF_DARWIN_AVAILABILITY_SOURCE=%s/availability.c\n' "$root" >> "$GITHUB_ENV"
