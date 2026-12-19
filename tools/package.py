#!/usr/bin/env python3
"""Builds the installers from a Release build of the repository.

For every plug-in (plugins/<id>/plugin.json) it makes one installer per system, and one general installer
with all plug-ins where the user chooses what to install:

  macOS    .pkg          the Installer shows one entry per plug-in with Audio Unit / VST3 / Standalone below it
  Windows  -setup.exe    Inno Setup, a component list with VST3 / Standalone per plug-in
  Linux    .tar.gz       install.sh asks which plug-ins to install (or takes --plugins aireq,goldrack)

Usage:
  python tools/package.py --build-dir build --out dist
  python tools/package.py --build-dir build --out dist --plugins aireq        (only some plug-ins)
  python tools/package.py --build-dir build --out dist --only suite           (only the general installer)

Output names (the updater inside the plug-ins looks for the endings macos.pkg, windows-setup.exe, linux-x64.tar.gz):
  <installerPrefix>-<version>-macos.pkg | -windows-setup.exe | -linux-x64.tar.gz     one plug-in
  Plugins-audio-installer-macos.pkg | -windows-setup.exe | -linux-x64.tar.gz          all plug-ins
"""
import argparse
import datetime
import pathlib
import plistlib
import shutil
import subprocess
import sys
import tarfile
import tempfile
from xml.sax.saxutils import escape, quoteattr

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import plugins as manifest  # noqa: E402

ROOT = manifest.ROOT
SUITE_NAME = "Plugins-audio-installer"
SUITE_TITLE = "Bagareal Audio Plugins"
# Fixed for ever: it lets a new general installer update the old one.
SUITE_WINDOWS_APP_ID = "{B0E5A3C4-5F1D-4C7A-8E29-3A6D7C1F9B52}"
SUITE_URL = "https://github.com/Bagareal/Plugins-audio"

# macOS formats: (key, folder in the build, extension, install location, title, where it is installed)
MAC_FORMATS = [
    ("au", "AU", "component", "/Library/Audio/Plug-Ins/Components", "Audio Unit (Logic Pro, GarageBand)"),
    ("vst3", "VST3", "vst3", "/Library/Audio/Plug-Ins/VST3", "VST3 (Ableton Live, Cubase, Reaper, FL Studio...)"),
    ("app", "Standalone", "app", "/Applications", "Standalone app"),
]


def run(*cmd, **kwargs):
    print("+", " ".join(str(c) for c in cmd), flush=True)
    subprocess.run([str(c) for c in cmd], check=True, **kwargs)


def artefacts(build_dir, plugin, config):
    path = build_dir / "plugins" / plugin["id"] / f"{plugin['cmakeTarget']}_artefacts" / config
    if not path.is_dir():
        raise SystemExit(f"{path} not found: build the plug-in first (cmake --build {build_dir} --config {config})")
    return path


def need(path):
    if not path.exists():
        raise SystemExit(f"{path} not found")
    return path


# ======================================================================================== macOS

def mac_welcome(plugins, suite):
    if suite:
        items = "".join(f"<li><b>{escape(p['name'])}</b>: {escape(p['description'])}</li>" for p in plugins)
        head = f"<h2>{escape(SUITE_TITLE)}</h2><ul>{items}</ul>"
        what = "Choose the plug-ins (and the formats) to install in the next step: <i>Customize</i>."
    else:
        p = plugins[0]
        head = f"<h2>{escape(p['name'])}</h2><p>{escape(p['description'])}</p>"
        what = "This installer puts the Audio Unit (Logic Pro), the VST3 and the standalone app in the standard folders."
    return ('<html><body style="font-family: -apple-system, Helvetica, sans-serif; font-size: 13px">\n'
            f"{head}\n<p>{what}\nIf an older version is installed, it is replaced.</p>\n"
            "<p>After installing, restart Logic Pro (or your DAW) so it loads the new version.</p>\n"
            "</body></html>\n")


def mac_distribution(plugins, suite, title):
    """distribution.xml: one choice per plug-in and format, grouped by plug-in in the general installer."""
    def attr(text):
        return quoteattr(text)

    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             '<installer-gui-script minSpecVersion="2">',
             f"    <title>{escape(title)}</title>",
             '    <welcome file="welcome.html" mime-type="text/html"/>',
             '    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>',
             '    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>',
             "    <choices-outline>"]
    for p in plugins:
        if suite:
            lines.append(f'        <line choice={attr(p["id"])}>')
            for key, *_ in MAC_FORMATS:
                lines.append(f'            <line choice={attr(p["id"] + "." + key)}/>')
            lines.append("        </line>")
        else:
            for key, *_ in MAC_FORMATS:
                lines.append(f'        <line choice={attr(p["id"] + "." + key)}/>')
    lines.append("    </choices-outline>")

    for p in plugins:
        if suite:
            lines.append(f'    <choice id={attr(p["id"])} title={attr(p["name"])} description={attr(p["description"])}/>')
        for key, _folder, ext, location, label in MAC_FORMATS:
            desc = f"Installs {p['product']}.{ext} in {location}"
            lines.append(f'    <choice id={attr(p["id"] + "." + key)} title={attr(label)} description={attr(desc)}>')
            lines.append(f'        <pkg-ref id={attr(p["bundleId"] + "." + key)}/>')
            lines.append("    </choice>")
    for p in plugins:
        for key, *_ in MAC_FORMATS:
            lines.append(f'    <pkg-ref id={attr(p["bundleId"] + "." + key)}>{p["id"]}-{key}.pkg</pkg-ref>')
    lines.append("</installer-gui-script>")
    return "\n".join(lines) + "\n"


def build_macos(plugins, suite, output, build_dir, config, suite_version):
    work = pathlib.Path(tempfile.mkdtemp(prefix="pkg-"))
    pkgs = work / "pkgs"
    resources = work / "resources"
    pkgs.mkdir()
    resources.mkdir()
    scripts = ROOT / "packaging" / "macos" / "scripts"

    for p in plugins:
        art = artefacts(build_dir, p, config)
        for key, folder, ext, location, _label in MAC_FORMATS:
            source = need(art / folder / f"{p['product']}.{ext}")
            root = work / f"{p['id']}-{key}"
            root.mkdir()
            bundle = root / source.name
            shutil.copytree(source, bundle, symlinks=True)
            # Ad-hoc signature (no Apple developer account): required to run on Apple Silicon.
            run("codesign", "--force", "--deep", "--sign", "-", bundle)

            # Component plist with relocation off, so an update always lands in the standard folders.
            plist = work / f"{p['id']}-{key}.plist"
            run("pkgbuild", "--analyze", "--root", root, plist)
            with open(plist, "rb") as f:
                items = plistlib.load(f)
            for item in items:
                item["BundleIsRelocatable"] = False
                item["BundleOverwriteAction"] = "upgrade"
            with open(plist, "wb") as f:
                plistlib.dump(items, f)

            cmd = ["pkgbuild", "--root", root, "--component-plist", plist,
                   "--identifier", f"{p['bundleId']}.{key}", "--version", p["version"],
                   "--install-location", location]
            if key == "au":  # makes the system list of Audio Units refresh
                cmd += ["--scripts", scripts]
            cmd.append(pkgs / f"{p['id']}-{key}.pkg")
            run(*cmd)

    title = f"{SUITE_TITLE} {suite_version}" if suite else f"{plugins[0]['name']} {plugins[0]['version']}"
    (resources / "welcome.html").write_text(mac_welcome(plugins, suite), encoding="utf-8")
    distribution = work / "distribution.xml"
    distribution.write_text(mac_distribution(plugins, suite, title), encoding="utf-8")
    run("productbuild", "--distribution", distribution, "--package-path", pkgs, "--resources", resources, output)
    shutil.rmtree(work, ignore_errors=True)


# ======================================================================================== Windows

def windows_script(plugins, suite, out_dir, base_name, build_dir, config, suite_version):
    """The Inno Setup script. VST3 in the common VST3 folder, the standalone apps in the program folder."""
    def q(text):
        return text.replace('"', '""')

    if suite:
        header = {
            "AppId": "{" + SUITE_WINDOWS_APP_ID, "AppName": SUITE_TITLE, "AppVersion": suite_version,
            "AppPublisherURL": SUITE_URL, "DefaultDirName": "{autopf}\\Bagareal",
            "DefaultGroupName": SUITE_TITLE, "UninstallDisplayName": SUITE_TITLE,
        }
    else:
        p = plugins[0]
        header = {
            "AppId": "{" + p["windowsAppId"], "AppName": p["name"], "AppVersion": p["version"],
            "AppPublisherURL": f"{SUITE_URL}/tree/main/plugins/{p['id']}",
            "DefaultDirName": f"{{autopf}}\\Bagareal\\{p['name']}",
            "DefaultGroupName": p["name"], "UninstallDisplayName": p["name"],
        }

    s = ["; Inno Setup script generated by tools/package.py: do not edit, change the generator.", "",
         "[Setup]",
         "; The AppId stays the same in every version: it lets a new installer update the old one.",
         f"AppId={header['AppId']}",
         f"AppName={header['AppName']}",
         f"AppVersion={header['AppVersion']}",
         "AppPublisher=Bagareal",
         f"AppPublisherURL={header['AppPublisherURL']}",
         f"DefaultDirName={header['DefaultDirName']}",
         f"DefaultGroupName={header['DefaultGroupName']}",
         "DisableProgramGroupPage=yes",
         f"OutputDir={out_dir}",
         f"OutputBaseFilename={base_name}",
         "ArchitecturesAllowed=x64compatible",
         "ArchitecturesInstallIn64BitMode=x64compatible",
         "PrivilegesRequired=admin",
         "Compression=lzma2",
         "SolidCompression=yes",
         "WizardStyle=modern",
         f"UninstallDisplayName={header['UninstallDisplayName']}",
         "CloseApplications=yes", ""]

    components, files, icons, delete = [], [], [], []
    if suite:
        s += ["[Types]",
              'Name: "full"; Description: "All plug-ins: VST3 and standalone apps"',
              'Name: "vst3only"; Description: "All plug-ins: VST3 only"',
              'Name: "custom"; Description: "Choose"; Flags: iscustom', ""]
    else:
        s += ["[Types]",
              'Name: "full"; Description: "VST3 plug-in and standalone app"',
              'Name: "custom"; Description: "Choose"; Flags: iscustom', ""]

    for p in plugins:
        art = artefacts(build_dir, p, config)
        vst3 = need(art / "VST3" / f"{p['product']}.vst3")
        exe = need(art / "Standalone" / f"{p['product']}.exe")
        pid, product = p["id"], p["product"]
        if suite:
            components += [f'Name: "{pid}"; Description: "{q(p["name"])}"; Types: full vst3only custom',
                           f'Name: "{pid}\\vst3"; Description: "VST3 plug-in (Ableton Live, Cubase, Reaper, FL Studio...)"; Types: full vst3only custom',
                           f'Name: "{pid}\\app"; Description: "Standalone app"; Types: full']
            vst3_comp, app_comp, app_dir = f"{pid}\\vst3", f"{pid}\\app", f"{{app}}\\{product}"
        else:
            components += ['Name: "vst3"; Description: "VST3 plug-in (Ableton Live, Cubase, Reaper, FL Studio...)"; Types: full custom; Flags: fixed',
                           'Name: "app"; Description: "Standalone app"; Types: full']
            vst3_comp, app_comp, app_dir = "vst3", "app", "{app}"
        files += [f'Source: "{vst3}\\*"; DestDir: "{{commoncf64}}\\VST3\\{product}.vst3"; Components: {vst3_comp}; Flags: recursesubdirs createallsubdirs ignoreversion',
                  f'Source: "{exe}"; DestDir: "{app_dir}"; Components: {app_comp}; Flags: ignoreversion']
        icons.append(f'Name: "{{group}}\\{product}"; Filename: "{app_dir}\\{product}.exe"; Components: {app_comp}')
        delete.append(f'Type: filesandordirs; Name: "{{commoncf64}}\\VST3\\{product}.vst3"')

    icons.append(f'Name: "{{group}}\\Uninstall {header["AppName"]}"; Filename: "{{uninstallexe}}"')
    s += ["[Components]"] + components + ["", "[Files]"] + files + ["", "[Icons]"] + icons + ["", "[UninstallDelete]"] + delete
    return "\n".join(s) + "\n"


def build_windows(plugins, suite, output, build_dir, config, suite_version):
    base = output.name[: -len(".exe")]
    script = windows_script(plugins, suite, output.parent.resolve(), base, build_dir.resolve(), config, suite_version)
    iss = output.parent / f"{base}.iss"
    iss.write_text(script, encoding="utf-8")
    candidates = [shutil.which("iscc"), shutil.which("ISCC"),
                  r"C:\Program Files (x86)\Inno Setup 6\ISCC.exe", r"C:\Program Files\Inno Setup 6\ISCC.exe"]
    iscc = next((c for c in candidates if c and pathlib.Path(c).exists()), None)
    if iscc is None:
        raise SystemExit("Inno Setup (ISCC.exe) not found: install it with 'choco install innosetup'")
    run(iscc, iss)
    iss.unlink()


# ======================================================================================== Linux

def build_linux(plugins, suite, output, build_dir, config, suite_version):
    top = output.name[: -len(".tar.gz")]
    work = pathlib.Path(tempfile.mkdtemp(prefix="pkg-"))
    pkg = work / top
    pkg.mkdir()

    rows = []
    for p in plugins:
        art = artefacts(build_dir, p, config)
        folder = pkg / p["id"]
        folder.mkdir()
        vst3 = need(art / "VST3" / f"{p['product']}.vst3")
        app = need(art / "Standalone" / p["product"])
        shutil.copytree(vst3, folder / vst3.name, symlinks=True)
        shutil.copy2(app, folder / app.name)
        rows.append("\t".join([p["id"], p["name"], p["version"], vst3.name, app.name, p["linuxCommand"]]))

    (pkg / "plugins.tsv").write_text("\n".join(rows) + "\n", encoding="utf-8")
    for script in ("install.sh", "uninstall.sh"):
        shutil.copy2(ROOT / "packaging" / "linux" / script, pkg / script)
    shutil.copy2(ROOT / "LICENSE", pkg / "LICENSE")

    with tarfile.open(output, "w:gz") as tar:
        tar.add(pkg, arcname=top)
    shutil.rmtree(work, ignore_errors=True)


# ======================================================================================== main

SYSTEMS = {
    "macos": ("macos.pkg", build_macos),
    "windows": ("windows-setup.exe", build_windows),
    "linux": ("linux-x64.tar.gz", build_linux),
}


def main():
    default_system = {"darwin": "macos", "win32": "windows"}.get(sys.platform, "linux")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--system", choices=SYSTEMS, default=default_system)
    ap.add_argument("--build-dir", default="build", type=pathlib.Path)
    ap.add_argument("--config", default="Release")
    ap.add_argument("--out", default="dist", type=pathlib.Path)
    ap.add_argument("--plugins", help="comma separated ids (default: all plug-ins)")
    ap.add_argument("--only", choices=["single", "suite"], help="only the per-plug-in installers or only the general one")
    ap.add_argument("--suite-version", default=datetime.datetime.now(datetime.timezone.utc).strftime("%Y.%m.%d"),
                    help="version shown by the general installer (default: today's date)")
    args = ap.parse_args()

    plugins = manifest.load(args.plugins.split(",") if args.plugins else None)
    suffix, builder = SYSTEMS[args.system]
    args.out.mkdir(parents=True, exist_ok=True)
    args.out = args.out.resolve()
    made = []

    if args.only != "suite":
        for p in plugins:
            output = args.out / f"{p['installerPrefix']}-{p['version']}-{suffix}"
            builder([p], False, output, args.build_dir, args.config, args.suite_version)
            made.append(output)
    if args.only != "single":
        output = args.out / f"{SUITE_NAME}-{suffix}"
        builder(plugins, True, output, args.build_dir, args.config, args.suite_version)
        made.append(output)

    print("\nCreated:")
    for m in made:
        print(f"  {m}  ({m.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
