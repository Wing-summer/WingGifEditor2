#!/usr/bin/env bash
# Copyright (C) 2026 WingSummer
# SPDX-License-Identifier: AGPL-3.0-only
set -euo pipefail

case "$1" in
    host)
        script=$(realpath "${BASH_SOURCE[0]}")
        docker run --rm --privileged --platform linux/amd64 \
            --volume "$script:/run/winggif-riscv64.sh:ro" ubuntu:26.04 \
            bash /run/winggif-riscv64.sh register
        container="winggif-riscv64-${GITHUB_RUN_ID:-$$}-${GITHUB_RUN_ATTEMPT:-1}"
        trap 'docker rm -f "$container" >/dev/null 2>&1 || true' EXIT
        # Return a step failure before the runner deadline so CI can save ccache.
        timeout --kill-after=30s 300m docker run --rm --name "$container" --platform linux/riscv64 \
            --volume "$GITHUB_WORKSPACE:$GITHUB_WORKSPACE" --workdir "$GITHUB_WORKSPACE" \
            --env BUILD_ID --env TAG --env GITHUB_SHA --env GITHUB_ACTIONS --env WINGGIF_BUILD_JOBS \
            riscv64/ubuntu:26.04 bash packaging/riscv64-ci.sh guest
        ;;
    register)
        # Ubuntu's QEMU carries the RISC-V signal/vector-state fix (LP #2133188).
        apt-get -o Acquire::Retries=5 update
        apt-get -o Acquire::Retries=5 install -y --no-install-recommends qemu-user-hwe
        config=$(dpkg-query -L qemu-user-hwe | sed -n '/\/qemu-riscv64\.conf$/p')
        entry=$(grep '^:qemu-riscv64:' "$config")
        if [[ ${entry##*:} != *F* ]]; then
            echo "The RISC-V binfmt registration needs the fix-binary flag" >&2
            exit 1
        fi
        binfmt=/proc/sys/fs/binfmt_misc
        if [[ ! -e "$binfmt/register" ]]; then
            mount -t binfmt_misc binfmt_misc "$binfmt"
        fi
        if [[ -e "$binfmt/qemu-riscv64" ]]; then
            printf '%s\n' -1 > "$binfmt/qemu-riscv64"
        fi
        printf '%s\n' "$entry" > "$binfmt/register"
        qemu-riscv64 --version
        ;;
    guest)
        apt-get -o Acquire::Retries=5 update
        apt-get -o Acquire::Retries=5 install -y sudo cmake ninja-build g++ git \
            python3 python3-venv python3-pip qt6-base-dev qt6-svg-dev qt6-wayland \
            qt6-tools-dev qt6-l10n-tools qt6-translations-l10n libgl1-mesa-dev \
            libegl-dev patchelf rpm cpio desktop-file-utils shared-mime-info \
            libarchive-tools makepkg pacman-package-manager fakeroot zstd makeself
        python3 -m venv build/packaging-env
        build/packaging-env/bin/python -m pip install ./build/WingSetup
        uid=$(stat -c %u packaging)
        if [[ "$uid" = 0 ]]; then
            uid=1000
        fi
        useradd --non-unique --uid "$uid" --create-home builder
        chown -R builder build
        sudo -H -u builder env GITHUB_SHA="$GITHUB_SHA" GITHUB_ACTIONS=true \
            WINGGIF_BUILD_JOBS="${WINGGIF_BUILD_JOBS:-3}" \
            build/packaging-env/bin/python packaging/release.py package "$BUILD_ID" "$TAG"
        ;;
esac
