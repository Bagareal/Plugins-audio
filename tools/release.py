#!/usr/bin/env python3
"""Publishes the installers in dist/ as GitHub releases (run by the CI after a successful build, needs the gh CLI).

  - One release per plug-in version: tag "<id>-v<version>" (for example aireq-v0.4.3) with that plug-in's
    installers. It is created only when the tag has no release yet, so bumping "version" in
    plugins/<id>/plugin.json is all it takes to publish a new version.
  - One rolling release "installer" with the general installers (all plug-ins, the user chooses). It is
    rebuilt whenever a plug-in gets a new release (or with --force-suite).

Environment: GH_TOKEN, GITHUB_SHA, GITHUB_REPOSITORY (all set by GitHub Actions).
"""
import argparse
import os
import pathlib
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import plugins as manifest  # noqa: E402

SUFFIXES = ["macos.pkg", "windows-setup.exe", "linux-x64.tar.gz"]
SUITE_NAME = "Plugins-audio-installer"
SUITE_TAG = "installer"


def gh(*args, check=True):
    cmd = ["gh", *args]
    print("+", " ".join(cmd), flush=True)
    return subprocess.run(cmd, check=check)


def release_exists(tag):
    return subprocess.run(["gh", "release", "view", tag], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0


def plugin_notes(p, repo):
    return f"""## Download

| System | File |
| --- | --- |
| macOS 11 or newer (Apple Silicon and Intel) | the `.pkg` file |
| Windows 10/11, 64-bit | the `-windows-setup.exe` file |
| Linux x64 | the `.tar.gz` file |

Installing over an older version updates it. Restart your DAW afterwards.
To install several plug-ins in one go, use the [general installer](https://github.com/{repo}/releases/tag/{SUITE_TAG}).

The installers are not signed with paid certificates, so macOS and Windows show a warning
the first time: see [How to install](https://github.com/{repo}#how-to-install).
"""


def suite_notes(plugins, repo):
    rows = "\n".join(f"| {p['name']} | {p['version']} | {p['description']} |" for p in plugins)
    return f"""## Installer for all plug-ins

Download one file for your system, then choose which plug-ins to install:

| System | File |
| --- | --- |
| macOS 11 or newer (Apple Silicon and Intel) | `{SUITE_NAME}-macos.pkg` (choose with **Customize**) |
| Windows 10/11, 64-bit | `{SUITE_NAME}-windows-setup.exe` (tick the plug-ins in the component list) |
| Linux x64 | `{SUITE_NAME}-linux-x64.tar.gz` (`./install.sh` asks which ones, or `--plugins aireq,goldrack`) |

Versions in this installer:

| Plug-in | Version | What it is |
| --- | --- | --- |
{rows}

This release is rebuilt every time a plug-in gets a new version. Installing over older versions updates them.
Restart your DAW afterwards. See [How to install](https://github.com/{repo}#how-to-install) for the security warnings.
"""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dist", default="dist", type=pathlib.Path)
    ap.add_argument("--force-suite", action="store_true", help="rebuild the general installer release even if no plug-in is new")
    ap.add_argument("--dry-run", action="store_true", help="only print what would be published")
    args = ap.parse_args()

    sha = os.environ.get("GITHUB_SHA", "main")
    repo = os.environ.get("GITHUB_REPOSITORY", "Bagareal/Plugins-audio")
    plugins = manifest.load()
    created = []

    for p in plugins:
        tag = f"{p['id']}-v{p['version']}"
        files = [args.dist / f"{p['installerPrefix']}-{p['version']}-{s}" for s in SUFFIXES]
        if release_exists(tag) and not args.dry_run:
            print(f"{tag}: already released, nothing to do.")
            continue
        missing = [str(f) for f in files if not f.exists()]
        if missing:
            raise SystemExit(f"{tag}: missing installers: {', '.join(missing)}")
        print(f"{tag}: new version, publishing.")
        if not args.dry_run:
            gh("release", "create", tag, *map(str, files), "--target", sha,
               "--title", f"{p['name']} {p['version']}", "--notes", plugin_notes(p, repo))
        created.append(p["id"])

    suite_files = [args.dist / f"{SUITE_NAME}-{s}" for s in SUFFIXES]
    if created or args.force_suite or (not args.dry_run and not release_exists(SUITE_TAG)):
        missing = [str(f) for f in suite_files if not f.exists()]
        if missing:
            raise SystemExit(f"general installer: missing files: {', '.join(missing)}")
        print("General installer: publishing the rolling release.")
        if not args.dry_run:
            gh("release", "delete", SUITE_TAG, "--cleanup-tag", "--yes", check=False)
            gh("release", "create", SUITE_TAG, *map(str, suite_files), "--target", sha,
               "--title", "Installer for all plug-ins", "--notes", suite_notes(plugins, repo))
    else:
        print("General installer: up to date.")


if __name__ == "__main__":
    main()
