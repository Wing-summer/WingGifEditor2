#!/bin/bash
set -euo pipefail
arch=$1
work="build/packaging/$2"
sudo apt-get -o Acquire::Retries=5 update
sudo apt-get -o Acquire::Retries=5 install -y \
    ninja-build libgl1-mesa-dev libegl-dev libxcb-cursor0 libxkbcommon-dev \
    libxkbcommon-x11-dev libxcb-icccm4-dev libxcb-ewmh-dev libxcb-util-dev \
    libxcb-keysyms1-dev libx11-xcb-dev patchelf rpm cpio fakeroot zstd makepkg \
    pacman-package-manager makeself zsync flatpak libarchive-tools desktop-file-utils \
    shared-mime-info appstream librsvg2-bin
flatpak remote-add --user --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user -y flathub org.freedesktop.Platform//25.08 org.freedesktop.Sdk//25.08

tools="$PWD/$work/tools"
mkdir -p "$tools"
for name in linuxdeploy appimagetool; do
    owner=linuxdeploy
    if [[ "$name" == appimagetool ]]; then
        owner=AppImage
    fi
    image="$tools/$name-$arch.AppImage"
    curl --fail --location --retry 3 \
        "https://github.com/$owner/$name/releases/download/continuous/$name-$arch.AppImage" \
        --output "$image"
    chmod +x "$image"
    printf '#!/bin/sh\nexec "%s" --appimage-extract-and-run "$@"\n' "$image" > "$tools/$name"
    chmod +x "$tools/$name"
done
curl --fail --location --retry 3 \
    "https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-$arch" \
    --output "$tools/runtime-$arch"
printf '%s\n' "$tools" >> "$GITHUB_PATH"
