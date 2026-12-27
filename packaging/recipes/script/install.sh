#!/bin/sh
set -eu
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
git -c url.https://github.com/.insteadOf=git@github.com: clone --recurse-submodules \
    --branch '@TAG@' https://github.com/Wing-summer/WingGifEditor2.git "$build/source"
cmake -S "$build/source" -B "$build/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DWINGGIF_USE_FRAMELESS=OFF -DCMAKE_INSTALL_PREFIX="${PREFIX:-$HOME/.local}"
cmake --build "$build/build"
cmake --install "$build/build"
