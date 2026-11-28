#!/usr/bin/env python3
# © Mayanktaker Computers & Web Development | https://mayanktaker.com

"""Build distribution packages for KDE Store and user releases."""

import argparse
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]


def suite_version() -> str:
    """The one version every package claims, read from the shipped metadata.

    It used to be a literal here as well as in 15 manifests and the CMake
    project, so a release could be cut whose archive names disagreed with the
    metadata inside them. Reading it back and asserting the whole set agrees
    makes that drift impossible instead of merely unlikely.
    """
    versions = set()
    for meta in (ROOT / "themes").rglob("metadata.json"):
        versions.add(json.loads(meta.read_text())["KPlugin"]["Version"])
    for meta in (ROOT / "themes").rglob("metadata.desktop"):
        found = re.search(r'^X-KDE-PluginInfo-Version=(\S+)$', meta.read_text(), re.M)
        if found:
            versions.add(found.group(1))
    if len(versions) != 1:
        raise SystemExit("package versions disagree: %s" % ", ".join(sorted(versions)))
    version = versions.pop()
    # The Qt style project carries its own version, and the theme audit is the
    # only other place that reads it. Cross-checking it here means a release cut
    # through this script cannot ship a plugin whose version drifted.
    cmake = (ROOT / "application-style" / "CMakeLists.txt").read_text()
    found = re.search(r"project\(\s*mtnightshiftstyle\s+VERSION\s+([0-9][0-9.]*)", cmake)
    if not found:
        raise SystemExit("application-style/CMakeLists.txt: project() VERSION missing")
    if found.group(1) != version:
        raise SystemExit(
            "Qt style version %s disagrees with the packages' %s" % (found.group(1), version))
    return version


VERSION = suite_version()

VARIANTS = {
    "nightshift": {
        "name": "MT-Nightshift",
        "style": "mt-nightshift",
        "scheme": "MT-Nightshift",
        "decoration": "MTNightshift",
        "laf": "com.mayanktaker.mt-nightshift.desktop",
        "global_pkg": "mt-nightshift-global",
    },
    "dayshift": {
        "name": "MT-Dayshift",
        "style": "mt-dayshift",
        "scheme": "MT-Dayshift",
        "decoration": "MTDayshift",
        "laf": "com.mayanktaker.mt-dayshift.desktop",
        "global_pkg": "mt-dayshift-global",
    },
    "nord-night": {
        "name": "MT-Nord-Night",
        "style": "mt-nord-night",
        "scheme": "MT-Nord-Night",
        "decoration": "MTNordNight",
        "laf": "com.mayanktaker.mt-nord-night.desktop",
        "global_pkg": "mt-nord-night-global",
    },
    "nord-day": {
        "name": "MT-Nord-Day",
        "style": "mt-nord-day",
        "scheme": "MT-Nord-Day",
        "decoration": "MTNordDay",
        "laf": "com.mayanktaker.mt-nord-day.desktop",
        "global_pkg": "mt-nord-day-global",
    },
    "one-dark-pro": {
        "name": "MT-One-Dark-Pro",
        "style": "mt-one-dark-pro",
        "scheme": "MT-One-Dark-Pro",
        "decoration": "MTOneDarkPro",
        "laf": "com.mayanktaker.mt-one-dark-pro.desktop",
        "global_pkg": "mt-one-dark-pro-global",
    },
}

INSTALLER_TEMPLATE = """#!/bin/bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
set -e

# Target paths for user-local KDE Plasma installation.
COLOR_DIR="${{HOME}}/.local/share/color-schemes"
THEME_DIR="${{HOME}}/.local/share/plasma/desktoptheme/{style}"
AURORAE_DIR="${{HOME}}/.local/share/aurorae/themes/{decoration}"

mkdir -p "${{COLOR_DIR}}" "${{THEME_DIR}}" "${{AURORAE_DIR}}"

echo "Installing {name} color scheme..."
install -m 644 color-scheme/{scheme}.colors "${{COLOR_DIR}}/"

echo "Installing {name} Plasma desktop theme..."
cp -r plasma-theme/* "${{THEME_DIR}}/"

echo "Installing {name} Aurorae window decoration..."
cp -r aurorae/* "${{AURORAE_DIR}}/"

echo "Installing {name} Look-and-Feel package..."
kpackagetool6 --type Plasma/LookAndFeel -i look-and-feel || \\
kpackagetool6 --type Plasma/LookAndFeel -u look-and-feel

echo "{name} installed successfully."
echo "To apply, run: plasma-apply-lookandfeel -a {laf}"
"""


def make_tar_gz(source_dir: str, archive_path: str, arcname: str | None = None) -> None:
    """Create a gzip tarball from a source directory."""
    with tarfile.open(archive_path, "w:gz") as tar:
        tar.add(source_dir, arcname=arcname or os.path.basename(source_dir))


def build_variant_package(variant_key: str, repo_root: str, dist_dir: str) -> str:
    """Build a complete standalone release tarball for a single variant."""
    cfg = VARIANTS[variant_key]
    pkg_name = f"{cfg['name']}-v{VERSION}"
    stage_dir = os.path.join(dist_dir, pkg_name)

    # Recreate clean staging directory.
    if os.path.exists(stage_dir):
        shutil.rmtree(stage_dir)
    os.makedirs(stage_dir, exist_ok=True)

    # 1. Color scheme
    cs_dir = os.path.join(stage_dir, "color-scheme")
    os.makedirs(cs_dir, exist_ok=True)
    shutil.copy2(
        os.path.join(repo_root, "color-schemes", f"{cfg['scheme']}.colors"),
        os.path.join(cs_dir, f"{cfg['scheme']}.colors"),
    )

    # 2. Plasma Desktop Theme
    pt_dir = os.path.join(stage_dir, "plasma-theme")
    shutil.copytree(os.path.join(repo_root, "themes", cfg["style"]), pt_dir)

    # 3. Aurorae Window Decoration
    aur_dir = os.path.join(stage_dir, "aurorae")
    shutil.copytree(os.path.join(repo_root, "themes", "aurorae", cfg["decoration"]), aur_dir)

    # 4. Look-and-Feel package
    laf_dir = os.path.join(stage_dir, "look-and-feel")
    shutil.copytree(os.path.join(repo_root, "themes", cfg["global_pkg"]), laf_dir)

    # 5. Wallpapers
    wp_dir = os.path.join(stage_dir, "wallpapers")
    os.makedirs(wp_dir, exist_ok=True)
    for res in ("1920x1080", "3840x1080", "5120x1440", "3840x2160"):
        wp_src = os.path.join(repo_root, "Wallpapers", f"{variant_key}-abstract-{res}.png")
        if os.path.exists(wp_src):
            shutil.copy2(wp_src, wp_dir)

    # 6. User installer script
    installer_content = INSTALLER_TEMPLATE.format(
        name=cfg["name"],
        style=cfg["style"],
        scheme=cfg["scheme"],
        decoration=cfg["decoration"],
        laf=cfg["laf"],
    )
    installer_path = os.path.join(stage_dir, "install.sh")
    with open(installer_path, "w", encoding="utf-8") as f:
        f.write(installer_content)
    os.chmod(installer_path, 0o755)

    # 7. Prove the installer works before it is archived.
    if not verify_installer(stage_dir, cfg):
        raise RuntimeError(f"installer verification failed for {cfg['name']}")

    # 8. Create tarball
    archive_path = os.path.join(dist_dir, f"{pkg_name}.tar.gz")
    make_tar_gz(stage_dir, archive_path, arcname=pkg_name)
    shutil.rmtree(stage_dir)
    print(f"  built {os.path.basename(archive_path)}")

    # 9. Also create KDE Store individual packages
    laf_archive = os.path.join(dist_dir, f"{cfg['laf']}-{VERSION}.tar.gz")
    make_tar_gz(os.path.join(repo_root, "themes", cfg["global_pkg"]), laf_archive, arcname=cfg["laf"])

    aurorae_archive = os.path.join(dist_dir, f"aurorae-{cfg['decoration']}-{VERSION}.tar.gz")
    make_tar_gz(
        os.path.join(repo_root, "themes", "aurorae", cfg["decoration"]),
        aurorae_archive,
        arcname=cfg["decoration"],
    )

    return archive_path


def build_all_packages(repo_root: str) -> None:
    """Build distribution archives for all 5 variants."""
    dist_dir = os.path.join(repo_root, "dist")
    os.makedirs(dist_dir, exist_ok=True)
    print(f"building KDE Store and user release archives in {dist_dir}...")
    for variant in VARIANTS:
        build_variant_package(variant, repo_root, dist_dir)
    write_sha256_manifest(dist_dir)
    print("all packages built successfully.")


def write_sha256_manifest(dist_dir: str) -> None:
    """Publish package digests beside the release archives."""
    manifest_path = os.path.join(dist_dir, "SHA256SUMS")
    with open(manifest_path, "w", encoding="utf-8", newline="\n") as manifest:
        for name in sorted(os.listdir(dist_dir)):
            path = os.path.join(dist_dir, name)
            if not name.endswith(".tar.gz") or not os.path.isfile(path):
                continue
            digest = hashlib.sha256(open(path, "rb").read()).hexdigest()
            manifest.write(f"{digest}  {name}\n")
    print(f"  wrote {os.path.basename(manifest_path)}")


def verify_installer(stage_dir: str, cfg: dict) -> bool:
    """Run the generated installer in a throwaway home and prove it lands files.

    kpackagetool6 is stubbed: the goal is to test our own paths and copy logic,
    not to re-test Plasma's package manager, and CI images may not ship it.
    """
    script = os.path.join(stage_dir, "install.sh")
    syntax = subprocess.run(["bash", "-n", script], capture_output=True, text=True)
    if syntax.returncode != 0:
        print(f"  FAIL: install.sh syntax: {syntax.stderr.strip()}")
        return False

    with tempfile.TemporaryDirectory(prefix="mt-installer-") as tmp:
        home = os.path.join(tmp, "home")
        stub_bin = os.path.join(tmp, "bin")
        os.makedirs(home)
        os.makedirs(stub_bin)
        calls = os.path.join(tmp, "kpackagetool.args")
        stub = os.path.join(stub_bin, "kpackagetool6")
        with open(stub, "w", encoding="utf-8") as handle:
            handle.write(f'#!/bin/sh\nprintf "%s\\n" "$*" >> "{calls}"\n')
        os.chmod(stub, 0o755)

        run = subprocess.run(
            ["bash", script],
            cwd=stage_dir,
            env={**os.environ, "HOME": home, "PATH": stub_bin + os.pathsep + os.environ["PATH"]},
            capture_output=True,
            text=True,
        )
        if run.returncode != 0:
            print(f"  FAIL: install.sh exited {run.returncode}: {run.stderr.strip()}")
            return False

        share = os.path.join(home, ".local", "share")
        expected = [
            os.path.join(share, "color-schemes", f"{cfg['scheme']}.colors"),
            os.path.join(share, "plasma", "desktoptheme", cfg["style"], "metadata.json"),
            os.path.join(share, "aurorae", "themes", cfg["decoration"], "metadata.desktop"),
        ]
        missing = [path for path in expected if not os.path.isfile(path)]
        if missing:
            print(f"  FAIL: install.sh did not create {', '.join(os.path.relpath(p, home) for p in missing)}")
            return False

        if not os.path.isfile(calls):
            print("  FAIL: install.sh never called kpackagetool6")
            return False
        with open(calls, encoding="utf-8") as handle:
            arguments = handle.read()
        if "Plasma/LookAndFeel" not in arguments or "look-and-feel" not in arguments:
            print("  FAIL: install.sh did not hand the Look-and-Feel package to kpackagetool6")
            return False
    return True


def verify_packages(repo_root: str) -> bool:
    """Verify presence and validity of all generated archives."""
    dist_dir = os.path.join(repo_root, "dist")
    if not os.path.exists(dist_dir):
        print("FAIL: dist directory does not exist (run make package)")
        return False

    all_ok = True
    manifest_path = os.path.join(dist_dir, "SHA256SUMS")
    manifest: dict[str, str] = {}
    if not os.path.isfile(manifest_path):
        print("  FAIL: missing SHA256SUMS manifest")
        all_ok = False
    else:
        for line in open(manifest_path, "r", encoding="utf-8"):
            parts = line.rstrip("\n").split("  ", 1)
            if len(parts) == 2:
                manifest[parts[1]] = parts[0]

    for var, cfg in VARIANTS.items():
        main_tar = os.path.join(dist_dir, f"{cfg['name']}-v{VERSION}.tar.gz")
        laf_tar = os.path.join(dist_dir, f"{cfg['laf']}-{VERSION}.tar.gz")
        aur_tar = os.path.join(dist_dir, f"aurorae-{cfg['decoration']}-{VERSION}.tar.gz")

        for arc in (main_tar, laf_tar, aur_tar):
            if not os.path.exists(arc):
                print(f"  FAIL: missing {os.path.basename(arc)}")
                all_ok = False
            else:
                try:
                    with tarfile.open(arc, "r:gz") as tar:
                        names = tar.getnames()
                        if not names:
                            print(f"  FAIL: empty archive {os.path.basename(arc)}")
                            all_ok = False
                        else:
                            if arc == main_tar:
                                for required in (
                                    f"{cfg['name']}-v{VERSION}/color-scheme/{cfg['scheme']}.colors",
                                    f"{cfg['name']}-v{VERSION}/look-and-feel/metadata.json",
                                    f"{cfg['name']}-v{VERSION}/aurorae/metadata.desktop",
                                    f"{cfg['name']}-v{VERSION}/install.sh",
                                ):
                                    if required not in names:
                                        print(f"  FAIL: {os.path.basename(arc)} missing {required}")
                                        all_ok = False
                                wallpaper_names = [
                                    name for name in names
                                    if "/wallpapers/" in name and name.endswith(".png")
                                ]
                                if len(wallpaper_names) != 4:
                                    print(
                                        f"  FAIL: {os.path.basename(arc)} contains "
                                        f"{len(wallpaper_names)} wallpapers, want 4"
                                    )
                                    all_ok = False
                            with open(arc, "rb") as archive_file:
                                digest = hashlib.sha256(archive_file.read()).hexdigest()
                            archive_name = os.path.basename(arc)
                            if manifest.get(archive_name) not in ("", digest):
                                print(f"  FAIL: {archive_name} SHA256SUMS mismatch")
                                all_ok = False
                            print(
                                f"  OK   {archive_name} "
                                f"({len(names)} items, sha256={digest[:12]})"
                            )
                except Exception as exc:
                    print(f"  FAIL: corrupted archive {os.path.basename(arc)}: {exc}")
                    all_ok = False

    return all_ok


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Verify built packages")
    parser.add_argument("--version", action="store_true",
                        help="Print the suite version from the shipped metadata and exit")
    args = parser.parse_args()

    if args.version:
        print(VERSION)
        return

    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

    if args.check:
        print("verifying distribution packages...")
        ok = verify_packages(repo_root)
        if not ok:
            sys.exit(1)
        print("all distribution packages verified.")
        return

    build_all_packages(repo_root)


if __name__ == "__main__":
    main()
