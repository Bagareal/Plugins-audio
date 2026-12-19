#!/bin/bash
# Builds the macOS installer (.pkg) from a Release build.
# Usage: packaging/macos/build-pkg.sh <build dir> <version> <output .pkg>
set -euo pipefail

BUILD_DIR="$1"
VERSION="$2"
OUTPUT="$3"
ART="$BUILD_DIR/goldRack_artefacts/Release"
WORK="$(mktemp -d)"
HERE="$(cd "$(dirname "$0")" && pwd)"

mkdir -p "$WORK/au" "$WORK/vst3" "$WORK/app" "$WORK/pkgs"
cp -R "$ART/AU/goldRack.component" "$WORK/au/"
cp -R "$ART/VST3/goldRack.vst3" "$WORK/vst3/"
cp -R "$ART/Standalone/goldRack.app" "$WORK/app/"

# Ad-hoc signature (no Apple developer account): required to run on Apple Silicon.
for bundle in "$WORK/au/goldRack.component" "$WORK/vst3/goldRack.vst3" "$WORK/app/goldRack.app"; do
    codesign --force --deep --sign - "$bundle"
done

# Component plists with relocation off, so an update always lands in the standard folders.
make_pkg () {
    local name="$1" root="$2" location="$3" scripts="${4:-}"
    pkgbuild --analyze --root "$root" "$WORK/$name.plist"
    python3 - "$WORK/$name.plist" <<'PY'
import plistlib, sys
path = sys.argv[1]
with open(path, "rb") as f:
    items = plistlib.load(f)
for item in items:
    item["BundleIsRelocatable"] = False
    item["BundleOverwriteAction"] = "upgrade"
with open(path, "wb") as f:
    plistlib.dump(items, f)
PY
    if [ -n "$scripts" ]; then
        pkgbuild --root "$root" --component-plist "$WORK/$name.plist" \
                 --identifier "com.bagareal.goldrack.$name" --version "$VERSION" \
                 --install-location "$location" --scripts "$scripts" "$WORK/pkgs/$name.pkg"
    else
        pkgbuild --root "$root" --component-plist "$WORK/$name.plist" \
                 --identifier "com.bagareal.goldrack.$name" --version "$VERSION" \
                 --install-location "$location" "$WORK/pkgs/$name.pkg"
    fi
}

make_pkg au   "$WORK/au"   "/Library/Audio/Plug-Ins/Components" "$HERE/scripts"
make_pkg vst3 "$WORK/vst3" "/Library/Audio/Plug-Ins/VST3"
make_pkg app  "$WORK/app"  "/Applications"

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
             --resources "$HERE/resources" "$OUTPUT"
echo "Created $OUTPUT"
