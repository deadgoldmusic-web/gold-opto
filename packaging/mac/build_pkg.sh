#!/usr/bin/env bash
# Builds "Gold Opto <version> Installer.pkg" — a normal double-click macOS installer.
#
#   packaging/mac/build_pkg.sh <artefacts-dir> <version> <out-dir>
#   e.g. packaging/mac/build_pkg.sh build/GoldOpto_artefacts/Release 1.0.0 dist
#
# Installs:
#   VST3        → /Library/Audio/Plug-Ins/VST3/Dead Gold Plugins/Gold Opto.vst3
#   AU          → /Library/Audio/Plug-Ins/Components/Gold Opto.component
#                 (macOS only scans the top level of Components; Logic/GarageBand
#                  list it under the manufacturer "Dead Gold Plugins")
#   Standalone  → /Applications/Dead Gold Plugins/Gold Opto.app
#
# Optional signing / notarisation (strongly recommended for selling — removes
# the "unidentified developer" warning). Set these environment variables:
#   DG_APP_SIGN_ID        "Developer ID Application: Your Name (TEAMID)"
#   DG_INSTALLER_SIGN_ID  "Developer ID Installer: Your Name (TEAMID)"
#   DG_NOTARY_APPLE_ID, DG_NOTARY_TEAM_ID, DG_NOTARY_PASSWORD (app-specific password)
set -euo pipefail

ART="${1:?artefacts dir}"; VERSION="${2:?version}"; OUT="${3:?out dir}"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"

IDENT=com.deadgoldplugins.goldopto
VENDOR="Dead Gold Plugins"

sign_bundle() {
  if [[ -n "${DG_APP_SIGN_ID:-}" ]]; then
    codesign --force --deep --timestamp --options runtime -s "$DG_APP_SIGN_ID" "$1"
  else
    codesign --force --deep -s - "$1"   # ad-hoc: required for Apple Silicon to load it
  fi
}

make_component() { # <name> <source bundle> <install location>
  local name="$1" src="$2" loc="$3"
  [[ -e "$src" ]] || { echo "skip $name (not built)"; return 0; }
  mkdir -p "$WORK/root-$name"
  ditto "$src" "$WORK/root-$name/$(basename "$src")"
  sign_bundle "$WORK/root-$name/$(basename "$src")"
  # Component plist written explicitly: install exactly where we say, and never
  # "relocate" into an old copy found somewhere else on the disk.
  cat > "$WORK/$name.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<array>
  <dict>
    <key>BundleHasStrictIdentifier</key><false/>
    <key>BundleIsRelocatable</key><false/>
    <key>BundleIsVersionChecked</key><false/>
    <key>BundleOverwriteAction</key><string>upgrade</string>
    <key>RootRelativeBundlePath</key><string>$(basename "$src")</string>
  </dict>
</array>
</plist>
PLIST
  pkgbuild --root "$WORK/root-$name" --component-plist "$WORK/$name.plist" \
           --identifier "$IDENT.$name" --version "$VERSION" \
           --install-location "$loc" "$WORK/$name.pkg"
}

make_component vst3       "$ART/VST3/Gold Opto.vst3"       "/Library/Audio/Plug-Ins/VST3/$VENDOR"
make_component au         "$ART/AU/Gold Opto.component"    "/Library/Audio/Plug-Ins/Components"
make_component standalone "$ART/Standalone/Gold Opto.app"  "/Applications/$VENDOR"

mkdir -p "$WORK/res"
cp "$HERE/welcome.html" "$WORK/res/"
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"

PKG="$OUT/Gold Opto $VERSION Installer.pkg"
SIGN_ARGS=()
[[ -n "${DG_INSTALLER_SIGN_ID:-}" ]] && SIGN_ARGS=(--sign "$DG_INSTALLER_SIGN_ID" --timestamp)
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" \
             --package-path "$WORK" ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} "$PKG"   # bash 3.2-safe empty array

if [[ -n "${DG_NOTARY_APPLE_ID:-}" && -n "${DG_INSTALLER_SIGN_ID:-}" ]]; then
  xcrun notarytool submit "$PKG" --apple-id "$DG_NOTARY_APPLE_ID" --team-id "$DG_NOTARY_TEAM_ID" \
        --password "$DG_NOTARY_PASSWORD" --wait
  xcrun stapler staple "$PKG"
fi
echo "Built: $PKG"
