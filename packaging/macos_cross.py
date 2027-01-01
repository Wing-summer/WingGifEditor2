#!/usr/bin/env python3
# Copyright (C) 2026 WingSummer
# SPDX-License-Identifier: AGPL-3.0-only
"""Build separate Darwin slices on Linux and package all macOS targets."""

from __future__ import annotations

import argparse
from pathlib import Path
import shutil
import subprocess
import traceback

from release import APP, BASE, MATRIX, ROOT, build, command, digest, package

ARCHITECTURES = {"arm64": "aarch64", "x86_64": "x86_64"}
BINARIES = (Path(f"Contents/MacOS/{APP}"),)


def build_slice(tag: str, sdk: Path, qt_target: Path, qt_host: Path,
                availability_source: Path, architecture: str,
                work_root: Path) -> Path:
    job = next(job for job in MATRIX if job["platform"] == "Darwin"
               and job["arch"] == ARCHITECTURES[architecture])
    work = work_root / job["id"]
    work.mkdir(parents=True, exist_ok=True)
    object_file = work / "availability.o"
    runtime = work / "libclang_rt.osx.a"
    command("clang", f"--target={architecture}-apple-macos14.4",
            "-isysroot", sdk, "-std=gnu17", "-fblocks", "-c",
            availability_source, "-o", object_file)
    command("llvm-ar", "rcs", runtime, object_file)
    options = (
        f"-DCMAKE_TOOLCHAIN_FILE={BASE / 'macos-linux.cmake'}",
        "-DCMAKE_POLICY_DEFAULT_CMP0137=NEW",
        f"-DCMAKE_OSX_SYSROOT={sdk}",
        f"-DCMAKE_FIND_ROOT_PATH={sdk};{qt_target}",
        f"-DCMAKE_PREFIX_PATH={qt_target}",
        f"-DQt6_DIR={qt_target / 'lib/cmake/Qt6'}",
        f"-DQT_HOST_PATH={qt_host}",
        f"-DWINGGIF_DARWIN_RUNTIME={runtime}",
    )
    return build(job, tag, work, None, options)


def merge_slices(arm: Path, intel: Path, destination: Path) -> None:
    arm_paths = {item.relative_to(arm) for item in arm.rglob("*")}
    intel_paths = {item.relative_to(intel) for item in intel.rglob("*")}
    if arm_paths != intel_paths:
        raise ValueError(f"Different files in macOS slices: {sorted(arm_paths ^ intel_paths)}")
    for relative in sorted(arm_paths.difference(BINARIES)):
        left, right = arm / relative, intel / relative
        if left.is_symlink() or right.is_symlink():
            if not (left.is_symlink() and right.is_symlink()
                    and left.readlink() == right.readlink()):
                raise ValueError(f"Different symlink in macOS slices: {relative}")
            continue
        if left.is_dir():
            if not right.is_dir() or right.is_symlink():
                raise ValueError(f"Different directory in macOS slices: {relative}")
            continue
        if not left.is_file() or not right.is_file() or right.is_symlink():
            raise ValueError(f"Unexpected file type in macOS slice: {relative}")
        if digest(left) != digest(right):
            raise ValueError(f"Different payload data in macOS slices: {relative}")
    for app, architecture in ((arm, "arm64"), (intel, "x86_64")):
        for relative in BINARIES:
            command("llvm-lipo", app / relative, "-verify_arch", architecture)
    if destination.exists():
        shutil.rmtree(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(arm, destination, symlinks=True)
    for relative in BINARIES:
        command("llvm-lipo", "-create", arm / relative, intel / relative,
                "-output", destination / relative)
        command("llvm-lipo", destination / relative, "-verify_arch",
                "arm64", "x86_64")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", nargs="?")
    parser.add_argument("--sdk", type=lambda value: Path(value).resolve(strict=True),
                        required=True)
    parser.add_argument("--qt-target", type=lambda value: Path(value).resolve(strict=True),
                        required=True)
    parser.add_argument("--qt-host", type=lambda value: Path(value).resolve(strict=True))
    parser.add_argument("--availability-source",
                        type=lambda value: Path(value).resolve(strict=True))
    purpose = parser.add_mutually_exclusive_group()
    purpose.add_argument("--check", action="store_true",
                         help="cross-compile the arm64 application only")
    purpose.add_argument("--package-only", action="store_true",
                         help="reuse both built macOS slices")
    purpose.add_argument("--release", action="store_true",
                         help="build and package all macOS targets")
    options = parser.parse_args()
    if options.tag is None and not options.check:
        parser.error("a version tag is required for macOS packages")
    if not options.check and not options.package_only and options.qt_host is None:
        parser.error("building requires --qt-host")
    if not options.package_only and options.availability_source is None:
        parser.error("building requires --availability-source")

    tag = options.tag or "v0.0.0"
    work = ROOT / "build/packaging"
    if options.check:
        build_slice(tag, options.sdk, options.qt_target, options.qt_host,
                    options.availability_source, "arm64", work / "macos-check")
        return

    ready: dict[str, Path] = {}
    failed = False
    for architecture, job_id in zip(ARCHITECTURES,
                                    ("macos-arm64", "macos-x86_64"), strict=True):
        try:
            if options.package_only:
                app = work / job_id / "build" / f"{APP}.app"
                if not app.is_dir():
                    raise FileNotFoundError(f"Missing prepared macOS slice: {app}")
            else:
                app = build_slice(tag, options.sdk, options.qt_target,
                                  options.qt_host, options.availability_source,
                                  architecture, work)
            ready[job_id] = app
        except (OSError, ValueError, subprocess.SubprocessError):
            traceback.print_exc()
            failed = True
    if len(ready) == 2:
        try:
            universal = work / "macos-universal2" / "universal" / f"{APP}.app"
            merge_slices(ready["macos-arm64"], ready["macos-x86_64"], universal)
            ready["macos-universal2"] = universal
        except (OSError, ValueError, subprocess.SubprocessError):
            traceback.print_exc()
            failed = True

    if options.release or options.package_only:
        from wingsetup.model import SetupError

        for job_id, app in ready.items():
            try:
                package(job_id, tag, work, app.parent, None,
                        qt_target=options.qt_target)
            except (OSError, ValueError, subprocess.SubprocessError, SetupError):
                traceback.print_exc()
                failed = True
    if failed:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
