# SPDX-License-Identifier: AGPL-3.0-only
"""Deploy the Qt runtime and desktop resources into WingSetup payloads."""

import os
from pathlib import Path
import re
import shutil
import subprocess

from wingsetup import BuildContext, ProjectHooks
from wingsetup.backends.flatpak import flatpak_options

from qt_sdk import qt_path

APP = "WingGifEditor2"
APP_ID = "com.wingsummer.winggifeditor2"
PACKAGING = Path(__file__).resolve().parent
ROOT = PACKAGING.parent


def run(*args, **kwargs):
    return subprocess.check_output([str(arg) for arg in args], text=True, **kwargs).strip()


def put(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)


def docs(destination: Path) -> None:
    for name in ("README.md", "LICENSE", "authorband.svg", "licenseband.svg", "screenshot.png"):
        put(ROOT / name, destination / name)


def desktop(share: Path) -> None:
    put(PACKAGING / f"{APP_ID}.desktop", share / "applications" / f"{APP_ID}.desktop")
    put(PACKAGING / f"{APP_ID}.metainfo.xml", share / "metainfo" / f"{APP_ID}.metainfo.xml")
    put(ROOT / "images/icon.svg", share / "icons/hicolor/scalable/apps" / f"{APP_ID}.svg")


def qt_catalogs(destination: Path) -> None:
    for locale in ("zh_CN", "zh_TW"):
        name = f"qtbase_{locale}.qm"
        put(qt_path("TRANSLATIONS") / name, destination / name)


def qt_plugins(plugins: Path) -> None:
    sdk_plugins = qt_path("PLUGINS")
    plugins_by_type = {
        "platforms": ("libqxcb.so", "libqoffscreen.so", "libqwayland*.so"),
        "imageformats": ("libqsvg.so", "libqico.so", "libqjpeg.so",
                         "libqtiff.so", "libqwebp.so"),
        "iconengines": ("libqsvgicon.so",),
        "xcbglintegrations": ("*.so",),
        "wayland-decoration-client": ("*.so",),
        "wayland-graphics-integration-client": ("*.so",),
        "wayland-shell-integration": ("*.so",),
    }
    for group, patterns in plugins_by_type.items():
        for pattern in patterns:
            for source in (sdk_plugins / group).glob(pattern):
                put(source, plugins / group / source.name)


def elf_runtime(entry: Path, libraries: Path, plugins: Path,
                translations: Path, external: set[str] | None = None) -> None:
    qt_plugins(plugins)
    sdk_libs = qt_path("LIBS").resolve()
    env = dict(os.environ)
    env["LD_LIBRARY_PATH"] = os.pathsep.join(
        path for path in (str(libraries), str(sdk_libs), env.get("LD_LIBRARY_PATH")) if path
    )
    pending = [entry, *plugins.rglob("*.so")]
    visited = set()
    while pending:
        current = pending.pop()
        if current in visited or current.is_symlink():
            continue
        visited.add(current)
        dependencies = run("ldd", current, env=env)
        if "not found" in dependencies:
            raise RuntimeError(f"Unresolved runtime dependency for {current}:\n{dependencies}")
        for match in re.finditer(r"=>\s+(/[^\s]+)", dependencies):
            dependency = Path(match[1])
            if (dependency.name.startswith(("libQt6", "libicu"))
                    or external is not None and dependency.name not in external):
                target = libraries / dependency.name
                if not target.exists():
                    put(dependency.resolve(), target)
                    pending.append(target)
    for current in visited:
        rpath = Path(os.path.relpath(libraries, current.parent)).as_posix()
        run("patchelf", "--set-rpath", f"$ORIGIN/{rpath}", current)

    qt_catalogs(translations)
    entry.with_name("qt.conf").write_text(
        "[Paths]\nPrefix=.\n"
        f"Plugins={Path(os.path.relpath(plugins, entry.parent)).as_posix()}\n"
        f"Translations={Path(os.path.relpath(translations, entry.parent)).as_posix()}\n",
        encoding="utf-8",
    )


def portable(entry: Path, destination: Path) -> Path:
    base = destination / APP
    executable = base / "bin" / APP
    put(entry, executable)
    elf_runtime(executable, base / "lib", base / "plugins", base / "translations")
    docs(executable.parent)
    return executable


def flatpak_runtime_libraries(ctx: BuildContext) -> set[str]:
    options = flatpak_options(ctx)
    ref = f"{options.runtime}/{ctx.target.arch}/{options.runtime_version}"
    location = Path(run("flatpak", "info", f"--{options.installation}",
                        "--show-location", ref))
    files = location / "files"
    directories = (files / "lib", files / "lib64",
                   files / "lib" / f"{ctx.target.arch}-linux-gnu")
    return {file.name for directory in directories for file in directory.glob("*.so*")
            if file.is_file()}


class GifEditorHooks(ProjectHooks):
    def deploy(self, ctx: BuildContext) -> None:
        backend = ctx.target.backend
        if backend == "archive":
            entry = (f"{APP}.app/Contents/MacOS/{APP}" if ctx.target.platform == "Darwin"
                     else f"{APP}/bin/{APP}")
            (ctx.app_dir / ctx.executable_name).symlink_to(entry)
            return
        if backend in {"makeself", "script"}:
            return
        if backend == "macos":
            bundle = ctx.layout.bundle
            put(ROOT / "images/WingGifEditor2.icns",
                bundle / f"Contents/Resources/{APP}.icns")
            docs(ctx.app_dir)
            qt_catalogs(bundle / "Contents/Resources/translations")
            (bundle / "Contents/Resources/qt.conf").write_text(
                "[Paths]\nPrefix=.\nPlugins=PlugIns\n"
                "Translations=Resources/translations\n",
                encoding="utf-8",
            )
            return
        if backend == "inno":
            put(PACKAGING / "ChineseSimplified.isl",
                ctx.app_dir / "installer/ChineseSimplified.isl")
            docs(ctx.app_dir)
            qt_catalogs(ctx.app_dir / "translations")
            return

        desktop(ctx.prefix_dir / "share")
        if backend == "deb":
            docs(ctx.app_dir)
            elf_runtime(ctx.app_dir / APP, ctx.layout.libraries, ctx.layout.plugins,
                        ctx.app_dir / "translations")
        elif backend == "appimage":
            docs(ctx.app_dir)
            qt_plugins(ctx.layout.plugins)
        elif backend == "flatpak":
            docs(ctx.app_dir)
            elf_runtime(ctx.app_dir / APP, ctx.layout.libraries, ctx.layout.plugins,
                        ctx.prefix_dir / "translations",
                        flatpak_runtime_libraries(ctx))

    def after_deploy(self, ctx: BuildContext) -> None:
        backend = ctx.target.backend
        if backend == "archive":
            (ctx.app_dir / ctx.executable_name).unlink()
            return
        if backend == "appimage":
            elf_runtime(ctx.app_dir / APP, ctx.layout.libraries, ctx.layout.plugins,
                        ctx.prefix_dir / "translations")
            return
        if backend not in {"rpm", "arch"}:
            return
        # Executable-relative payloads avoid collisions with distro Qt packages.
        private = ctx.prefix_dir / "lib/winggifeditor2"
        entry = private / "bin" / APP
        entry.parent.mkdir(parents=True, exist_ok=True)
        launcher = ctx.app_dir / APP
        launcher.rename(entry)
        docs(entry.parent)
        elf_runtime(entry, private / "lib", private / "plugins", private / "translations")
        launcher.write_text(
            '#!/bin/sh\nexec "$(dirname "$0")/../lib/winggifeditor2/bin/WingGifEditor2" "$@"\n',
            encoding="utf-8",
        )
        launcher.chmod(0o755)
