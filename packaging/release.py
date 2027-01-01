# SPDX-License-Identifier: AGPL-3.0-only
"""Build the configured WingSetup targets and verify their release receipts."""

import argparse
from dataclasses import replace
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

BASE = Path(__file__).resolve().parent
ROOT = BASE.parent
APP = "WingGifEditor2"
APP_ID = "com.wingsummer.winggifeditor2"
MATRIX = json.loads((BASE / "matrix.json").read_text())
RECIPES = {"script"}
FORMATS = {
    "macos": {"app.zip", "zip", "dmg"}, "inno": {"inno", "zip"},
    "appimage": {"appimage", "zsync"}, "archive": {"tar.gz"},
            "appimagetool": str(BASE / "appimagetool.sh"),
    "arch": {"pkg.tar.zst"},
}
MIRROR = {("windows", "x86_64", "inno"), ("linux", "x86_64", "appimage"),
          ("macos", "aarch64", "dmg")}
SYSTEMS = {"Darwin": "macos", "Windows": "windows", "Linux": "linux",
           "FreeBSD": "freebsd"}
MACOS_QT_PLUGINS = (
    "platforms/libqcocoa.dylib",
    "platforms/libqoffscreen.dylib",
    "styles/libqmacstyle.dylib",
    "imageformats/libqgif.dylib",
    "imageformats/libqico.dylib",
    "imageformats/libqjpeg.dylib",
    "imageformats/libqsvg.dylib",
    "iconengines/libqsvgicon.dylib",
)


def version(tag: str) -> str:
    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-[0-9A-Za-z]+(?:[.-][0-9A-Za-z]+)*)?", tag):
        raise ValueError(f"Expected a version tag such as v1.2.0 or v1.2.0-rc.1: {tag}")
    return tag[1:]


def command(*args) -> None:
    subprocess.run([str(arg) for arg in args], check=True)


def command_with_log(log_path: Path, *args) -> None:
    log_path.parent.mkdir(parents=True, exist_ok=True)
    argv = [str(arg) for arg in args]
    with log_path.open("w", encoding="utf-8", buffering=1) as log:
        with subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, encoding="utf-8", errors="replace") as process:
            assert process.stdout is not None
            for line in process.stdout:
                print(line, end="", flush=True)
                log.write(line)
            if exit_code := process.wait():
                raise subprocess.CalledProcessError(exit_code, argv)


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def describe(job: dict, tag: str, executable: Path, work: Path,
             qt_target: Path | None = None) -> dict:
    build_version = version(tag)
    system, arch = job["platform"], job["arch"]
    url = "https://github.com/Wing-summer/WingGifEditor2"
    portable = work / "portable"
    appimage = "{name}-{version}-linux-{arch}.AppImage"
    options = {
        "appimage": {
            "appimagetool": str(BASE / "appimagetool.sh"),
            "dependency_dirs": ["usr/plugins"],
            "environment": {"NO_STRIP": "1"},
            "runtime_file": str(work / "tools" / f"runtime-{arch}"),
            "filename": appimage,
            "update_information": f"zsync|{url}/releases/download/{tag}/{appimage.format(name=APP, version=build_version, arch=arch)}.zsync",
        },
        "deb": {"package_name": "winggifeditor2",
                "maintainer": "WingSummer <wing-summer@qq.com>",
                "depends": ["libc6", "libgl1", "libegl1", "libxcb-cursor0",
                            "libxkbcommon-x11-0"]},
        "rpm": {"package_name": "winggifeditor2"},
        "arch": {"package_name": "winggifeditor2"},
        "flatpak": {"mode": "binary", "runtime": "org.freedesktop.Platform",
                    "sdk": "org.freedesktop.Sdk", "runtime_version": "25.08",
                    "installation": "user", "finish_args": ["--share=ipc", "--socket=x11",
                    "--socket=wayland", "--filesystem=home", "--device=dri"]},
        "inno": {"formats": ["zip", "inno"], "setup_icon": str(ROOT / "appicon.ico"),
                 "script": str(BASE / "installer.iss"),
                 "app_id": "{{EEF94B1C-E1A9-491B-B67C-08957B838482}",
                 "default_dir": r"{commonpf}\WingGifEditor2", "privileges": "admin",
                 "qt_args": ["--release", "--compiler-runtime",
                             "--include-plugins", "qwindows,qoffscreen,qsvg,qsvgicon"]},
        "macos": {"formats": ["app", "zip", "dmg"]},
        "archive": {"payload": str(portable)},
        "makeself": {"payload": str(portable), "startup": str(BASE / "self-extract.sh")},
        "script": {"recipe": str(work / "recipes-input/script"), "entry": "install.sh"},
    }
    if qt_target is not None:
        options["macos"].update(qt_sdk=str(qt_target),
                                qt_plugins=list(MACOS_QT_PLUGINS))
    targets = {}
    for name in job["targets"]:
        target = {"arch": "any" if name in RECIPES else arch, "platform": system,
                  "backend": name,
                  "options": options[name]}
        if name == "inno":
            target["installation"] = {
                "scope": "machine", "shortcuts": {"start_menu": True, "desktop": True},
                "launch_after_install": True,
            }
        if name == "archive":
            target["executable"] = str(work / "winggif-archive-entry")
        targets[name] = target
    return {
        "schema_version": 1,
        "application": {"id": APP_ID, "name": APP, "version": build_version,
                        "summary": "Create and edit animated GIFs", "license": "AGPL-3.0-only",
                        "executable": str(executable),
                        "desktop": str(BASE / f"{APP_ID}.desktop"),
                        "icon": str(ROOT / "images/icon.svg")},
        "installation": {"publisher": "WingCloud", "homepage": url,
                         "license_file": str(ROOT / "LICENSE"),
                         "icons": {"windows": str(ROOT / "appicon.ico")}},
        "project": {"source": str(ROOT), "hooks": f"{BASE / 'deploy.py'}:GifEditorHooks"},
        "workspace": str(work / "stage"), "output": str(work / "dist"), "targets": targets,
    }


def prepare_recipes(tag: str, work: Path) -> None:
    script = work / "recipes-input/script/install.sh"
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text((BASE / "recipes/script/install.sh").read_text().replace("@TAG@", tag))
    script.chmod(0o755)


def build(job: dict, tag: str, work: Path, existing: Path | None,
          extra_options: tuple[str, ...] = ()) -> Path:
    directory = existing.resolve() if existing else work / "build"
    system = job["platform"]
    if not existing:
        options = []
        if system == "Darwin":
            arch = {"aarch64": "arm64", "x86_64": "x86_64", "universal2": "arm64;x86_64"}
            options += [f"-DCMAKE_OSX_ARCHITECTURES={arch[job['arch']]}",
                        "-DCMAKE_OSX_DEPLOYMENT_TARGET=14.4"]
        if job.get("system") in {"freebsd", "riscv64"}:
            options.append("-DWINGGIF_USE_FRAMELESS=OFF")
        command_with_log(directory / "configure.log", "cmake", "-G", "Ninja",
                         "-S", ROOT, "-B", directory, "-DCMAKE_BUILD_TYPE=Release",
                         f"-DWINGGIF_PACKAGE_VERSION={version(tag)}", *options,
                         *extra_options)
        command_with_log(directory / "build.log", "cmake", "--build", directory,
                         "--parallel", os.environ.get("WINGGIF_BUILD_JOBS", "3"))
    return directory / (APP + {"Windows": ".exe", "Darwin": ".app"}.get(system, ""))


def package(job_id: str, tag: str, root: Path, existing: Path | None,
            selected: list[str] | None, *, qt_target: Path | None = None) -> None:
    from deploy import portable
    from wingsetup.config import load_config
    from wingsetup.core import run_target

    job = dict(next(job for job in MATRIX if job["id"] == job_id))
    if selected:
        if not set(selected) <= set(job["targets"]):
            raise ValueError("Requested target is outside the selected job")
        job["targets"] = [item for item in job["targets"] if item in selected]
        if job["platform"] == "Darwin" and set(selected) & {"archive", "makeself"}:
            if "macos" not in job["targets"]:
                job["targets"].insert(0, "macos")
    work = (root / job_id).resolve()
    receipt = work / "receipt"
    recipes = work / "recipes"
    for path in (receipt, recipes, work / "portable"):
        if path.exists():
            shutil.rmtree(path)
        path.mkdir(parents=True)
    if set(job["targets"]) & RECIPES:
        prepare_recipes(tag, work)
    executable = build(job, tag, work, existing) if set(job["targets"]) - RECIPES else work / APP
    if job["platform"] != "Darwin" and set(job["targets"]) & {"archive", "makeself"}:
        portable(executable, work / "portable")
    configuration = work / "packages.json"
    configuration.write_text(json.dumps(
        describe(job, tag, executable, work, qt_target), indent=2))
    config = load_config(configuration)
    items = []
    for target in config.targets:
        application = config.application
        if "-" in application.version and target.backend in {"deb", "rpm", "arch"}:
            stable, pre = application.version.split("-", 1)
            separator = "" if target.backend == "arch" else "~"
            application = replace(application, version=stable + separator + pre.replace("-", "."))
        output = config.output / target.name
        if output.exists():
            shutil.rmtree(output)
        if target.backend == "arch":
            # makepkg runs under fakeroot. Preserve simulated package ownership
            # without forwarding chown calls to the build host.
            os.environ.setdefault("FAKEROOTDONTTRYCHOWN", "1")
        for result in run_target(replace(config, application=application), target):
            if target.name in RECIPES:
                destination = recipes / target.name / result.path.name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(result.path, destination)
                continue
            fmt = result.format
            if target.backend == "inno" and result.path.suffix == ".exe":
                fmt = "inno"
            if target.backend == "macos" and fmt == "app.zip":
                if qt_target is None:
                    command("ditto", "-x", "-k", result.path, work / "portable")
                else:
                    command("bsdtar", "-xf", result.path, "-C", work / "portable")
            if result.path.name.endswith(".AppImage.zsync"):
                fmt = "zsync"
            elif result.path.name.endswith(".AppImage"):
                fmt = "appimage"
            suffix = {"makeself": "run", "inno": "exe", "appimage": "AppImage",
                      "zsync": "AppImage.zsync"}.get(fmt, fmt)
            system, arch = SYSTEMS[job["platform"]], job["arch"]
            filename = (result.path.name if fmt in {"appimage", "zsync"} else
                        f"{APP}-{version(tag)}-{system}-{arch}.{suffix}")
            destination = receipt / filename
            if destination.exists() or digest(result.path) != result.sha256:
                raise ValueError(f"Duplicate or corrupt package: {result.path}")
            shutil.copy2(result.path, destination)
            items.append({"file": filename, "sha256": digest(destination), "target": target.name,
                          "format": fmt, "platform": system, "arch": arch})
    (receipt / "receipt.json").write_text(json.dumps(
        {"job": job_id, "tag": tag, "sha": os.environ.get("GITHUB_SHA", ""), "assets": items}, indent=2))


def collect(source: Path, destination: Path, tag: str, sha: str) -> None:
    expected = {
        job["id"]: {(target, fmt) for target in set(job["targets"]) - RECIPES
                    for fmt in FORMATS.get(target, {target})}
        for job in MATRIX if job.get("release", True)
    }
    destination.mkdir()
    assets = []
    for path in sorted(source.rglob("receipt.json")):
        report = json.loads(path.read_text())
        job = report["job"]
        if job not in expected:
            raise ValueError(f"Unexpected or repeated release job: {job}")
        if report["tag"] != tag or report["sha"] != sha:
            raise ValueError(f"Receipt does not match this release: {path}")
        identities = [(item["target"], item["format"]) for item in report["assets"]]
        if len(identities) != len(set(identities)) or set(identities) != expected.pop(job):
            raise ValueError(f"Incomplete or repeated package formats: {job}: {identities}")
        for item in report["assets"]:
            filename = item["file"]
            payload = path.parent / filename
            if Path(filename).name != filename or digest(payload) != item["sha256"]:
                raise ValueError(f"Invalid package checksum or name: {payload}")
            if (destination / filename).exists():
                raise ValueError(f"Repeated release attachment: {filename}")
            shutil.copy2(payload, destination / filename)
            assets.append(item)
    if expected:
        raise ValueError(f"Missing release receipts: {', '.join(expected)}")
    write_index(destination, tag, sha, assets)


def write_index(destination: Path, tag: str, sha: str, assets: list[dict]) -> None:
    assets.sort(key=lambda item: item["file"])
    (destination / "release.json").write_text(json.dumps(
        {"tag": tag, "sha": sha, "prerelease": "-" in version(tag), "assets": assets},
        indent=2) + "\n", encoding="utf-8")
    (destination / "SHA256SUMS.txt").write_text(
        "".join(f"{item['sha256']}  {item['file']}\n" for item in assets), encoding="utf-8")


def checksum_table(checksum_file: Path, file_label: str) -> str:
    lines = checksum_file.read_text(encoding="utf-8").splitlines()
    if not lines:
        return ""
    rows = [f"| {file_label} | SHA-256 |", "| --- | --- |"]
    for line in lines:
        digest, filename = line.split("  ", 1)
        filename = filename.replace("|", r"\|")
        rows.append(f"| `{filename}` | `{digest}` |")
    return "\n".join(rows)


def mirror(source: Path, destination: Path) -> None:
    manifest = json.loads((source / "release.json").read_text())
    destination.mkdir()
    assets = []
    remaining = set(MIRROR)
    for item in manifest["assets"]:
        key = (item["platform"], item["arch"], item["format"])
        if key in remaining:
            filename = item["file"]
            if Path(filename).name != filename or digest(source / filename) != item["sha256"]:
                raise ValueError(f"Invalid mirror package: {filename}")
            shutil.copy2(source / filename, destination / filename)
            assets.append(item)
            remaining.remove(key)
    if remaining:
        raise ValueError(f"Missing mirror attachments: {remaining}")
    write_index(destination, manifest["tag"], manifest["sha"], assets)


def workflow_matrix(validation: bool = False) -> dict:
    enabled = [job for job in MATRIX if validation or job.get("release", True)]
    jobs = [{"system": "native", "qt": "", **job}
            for job in enabled if job["platform"] != "Darwin"]
    macos = [job for job in enabled if job["platform"] == "Darwin"]
    if macos:
        hosts = {(job["runner"], job["qt"]) for job in macos}
        if len(hosts) != 1:
            raise ValueError("All macOS targets must share a runner and a host Qt SDK")
        [(runner, host_qt)] = hosts
        jobs.append({"system": "macos-cross", "runner": runner, "platform": "Darwin",
                     "arch": "universal2", "qt": host_qt, "id": "macos"})
    return {"include": jobs}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    matrix = commands.add_parser("matrix")
    matrix.add_argument("--validation", action="store_true")
    matrix.add_argument("--tag")
    pkg = commands.add_parser("package")
    pkg.add_argument("job", choices=[row["id"] for row in MATRIX])
    pkg.add_argument("tag")
    pkg.add_argument("--root", type=Path, default=ROOT / "build/packaging")
    pkg.add_argument("--existing", type=Path)
    pkg.add_argument("--target", action="append")
    collect_args = commands.add_parser("collect")
    collect_args.add_argument("source", type=Path)
    collect_args.add_argument("destination", type=Path)
    collect_args.add_argument("tag")
    collect_args.add_argument("sha")
    mirror_args = commands.add_parser("mirror")
    mirror_args.add_argument("source", type=Path)
    mirror_args.add_argument("destination", type=Path)
    args = parser.parse_args()
    if args.command == "matrix":
        if args.tag:
            version(args.tag)
        print(json.dumps(workflow_matrix(args.validation)))
    elif args.command == "package":
        package(args.job, args.tag, args.root, args.existing, args.target)
    elif args.command == "collect":
        collect(args.source, args.destination, args.tag, args.sha)
    elif args.command == "mirror":
        mirror(args.source, args.destination)


if __name__ == "__main__":
    main()
