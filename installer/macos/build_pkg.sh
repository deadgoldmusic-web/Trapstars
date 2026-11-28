#!/usr/bin/env bash
# TRAP STARS — macOS installer (.pkg) builder.
# Usage (after building Release):  installer/macos/build_pkg.sh
# Installs: VST3 -> /Library/Audio/Plug-Ins/VST3, AU -> /Library/Audio/Plug-Ins/Components,
#           Standalone -> /Applications. Each part can be deselected in the installer.
# Without an Apple Developer ID the package is unsigned (Gatekeeper asks once: right-click > Open).
set -euo pipefail

VERSION="${TS_VERSION:-1.0.0}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
ART="$ROOT/build/TrapStars_artefacts/Release"
OUT="$ROOT/dist"
WORK="$(mktemp -d)"
ID="com.trapstarsaudio.trapstars"
mkdir -p "$OUT"

make_component () {   # name  source-bundle  install-location  [postinstall-script]
    local name="$1" src="$2" dest="$3" post="${4:-}"
    local root="$WORK/$name-root"
    mkdir -p "$root"
    cp -R "$src" "$root/"
    local bundle="$root/$(basename "$src")"
    xattr -cr "$bundle"
    codesign --force --deep --sign - "$bundle"          # ad-hoc signature (required on Apple Silicon)
    pkgbuild --analyze --root "$root" "$WORK/$name.plist"
    # never let Installer "relocate" a bundle to some other copy it finds on disk
    local i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/$name.plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$name.plist" 2>/dev/null \
          || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/$name.plist"
        i=$((i + 1))
    done
    local scriptArgs=()
    if [ -n "$post" ]; then
        mkdir -p "$WORK/$name-scripts"
        printf '%s\n' '#!/bin/sh' "$post" 'exit 0' > "$WORK/$name-scripts/postinstall"
        chmod +x "$WORK/$name-scripts/postinstall"
        scriptArgs=(--scripts "$WORK/$name-scripts")
    fi
    pkgbuild --root "$root" --component-plist "$WORK/$name.plist" --install-location "$dest" \
             --identifier "$ID.$name" --version "$VERSION" ${scriptArgs[@]+"${scriptArgs[@]}"} "$WORK/$name.pkg"
}

make_component vst3 "$ART/VST3/TRAP STARS.vst3"      "/Library/Audio/Plug-Ins/VST3"
make_component au   "$ART/AU/TRAP STARS.component"   "/Library/Audio/Plug-Ins/Components" \
                    "killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true"
make_component app  "$ART/Standalone/TRAP STARS.app" "/Applications"

mkdir -p "$WORK/resources"
cat > "$WORK/resources/welcome.html" <<HTML
<html><body style="font-family:-apple-system,Helvetica;font-size:13px">
<h2>TRAP STARS $VERSION</h2>
<p>This installs the TRAP STARS vocal transformer:</p>
<ul><li><b>VST3</b> and <b>Audio Unit</b> plug-ins (for Ableton, FL Studio, Logic, Studio One, Reaper, …)</li>
<li>the <b>Standalone</b> app in Applications</li></ul>
<p>After installing, open your DAW and rescan plug-ins. TRAP STARS appears under the manufacturer <b>TrapStars Audio</b>.</p>
</body></html>
HTML

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>TRAP STARS $VERSION</title>
    <welcome file="welcome.html"/>
    <options customize="allow" require-scripts="false" hostArchitectures="x86_64,arm64"/>
    <domains enable_localSystem="true"/>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
        <line choice="app"/>
    </choices-outline>
    <choice id="vst3" title="VST3 plug-in" description="For Ableton Live, FL Studio, Studio One, Reaper, Cubase…"><pkg-ref id="$ID.vst3"/></choice>
    <choice id="au"   title="Audio Unit plug-in" description="For Logic Pro, GarageBand…"><pkg-ref id="$ID.au"/></choice>
    <choice id="app"  title="Standalone app" description="TRAP STARS.app in Applications"><pkg-ref id="$ID.app"/></choice>
    <pkg-ref id="$ID.vst3" version="$VERSION" onConclusion="none">vst3.pkg</pkg-ref>
    <pkg-ref id="$ID.au"   version="$VERSION" onConclusion="none">au.pkg</pkg-ref>
    <pkg-ref id="$ID.app"  version="$VERSION" onConclusion="none">app.pkg</pkg-ref>
</installer-gui-script>
XML

PKG="$OUT/TRAP-STARS-$VERSION-macOS.pkg"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
             --package-path "$WORK" "$PKG"
echo "Built $PKG"
rm -rf "$WORK"
