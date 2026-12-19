#!/usr/bin/env python3
"""Reads plugins/<id>/plugin.json. Used by package.py, release.py and the CI workflow.

  python tools/plugins.py list    one line per plug-in: id, version, installer prefix, name (tab separated)
  python tools/plugins.py auval   one line per plug-in: product name, "aufx <pluginCode> <manufacturerCode>"
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

REQUIRED = ["id", "name", "version", "description", "cmakeTarget", "product", "bundleId",
            "manufacturerCode", "pluginCode", "windowsAppId", "installerPrefix", "linuxCommand"]


def load(ids=None):
    """All plug-ins found in plugins/*/plugin.json (or only the given ids), sorted by id."""
    plugins = []
    for manifest in sorted((ROOT / "plugins").glob("*/plugin.json")):
        data = json.loads(manifest.read_text(encoding="utf-8"))
        missing = [k for k in REQUIRED if k not in data]
        if missing:
            raise SystemExit(f"{manifest}: missing {', '.join(missing)}")
        if data["id"] != manifest.parent.name:
            raise SystemExit(f"{manifest}: id '{data['id']}' must be the folder name '{manifest.parent.name}'")
        if not re.fullmatch(r"\d+\.\d+\.\d+", data["version"]):
            raise SystemExit(f"{manifest}: version must look like 1.2.3")
        if len(data["pluginCode"]) != 4 or len(data["manufacturerCode"]) != 4:
            raise SystemExit(f"{manifest}: pluginCode and manufacturerCode must be 4 characters")
        data["dir"] = manifest.parent
        plugins.append(data)

    if ids:
        by_id = {p["id"]: p for p in plugins}
        unknown = [i for i in ids if i not in by_id]
        if unknown:
            raise SystemExit(f"Unknown plug-in id: {', '.join(unknown)} (known: {', '.join(by_id)})")
        plugins = [by_id[i] for i in ids]

    if not plugins:
        raise SystemExit("No plug-ins found in plugins/*/plugin.json")
    return plugins


def main():
    command = sys.argv[1] if len(sys.argv) > 1 else "list"
    for p in load():
        if command == "list":
            print(f"{p['id']}\t{p['version']}\t{p['installerPrefix']}\t{p['name']}")
        elif command == "auval":
            print(f"{p['product']}\taufx {p['pluginCode']} {p['manufacturerCode']}")
        else:
            raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
