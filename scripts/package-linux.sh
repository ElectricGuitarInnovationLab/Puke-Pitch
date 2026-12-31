#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(python3 scripts/release-version.py)
bundle="build/PukePitch_artefacts/Release/VST3/Puke Pitch.vst3"
binary="$bundle/Contents/x86_64-linux/Puke Pitch.so"
[[ $(dpkg --print-architecture) == amd64 && -f "$binary" ]]
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
root="$work/puke-pitch"
docs="$root/usr/share/doc/puke-pitch"
mkdir -p "$root/DEBIAN" "$root/usr/lib/vst3" "$docs" "$work/debian" dist
cp -a "$bundle" "$root/usr/lib/vst3/"
cp LicenseText.rtf THIRD_PARTY.md "$docs/"
cp LICENSE "$docs/copyright"

# dpkg-shlibdeps needs a source stanza and resolves the actual plugin's dependencies.
printf 'Source: puke-pitch\n\nPackage: puke-pitch\nArchitecture: amd64\n' > "$work/debian/control"
binary="$PWD/$binary"
depends=$(cd "$work" && dpkg-shlibdeps -O -e"$binary")
[[ $depends == shlibs:Depends=* ]]
cat > "$root/DEBIAN/control" <<EOF
Package: puke-pitch
Version: $version
Architecture: amd64
Section: sound
Priority: optional
Maintainer: Puke Studio <info@puke.studio>
Depends: ${depends#shlibs:Depends=}
Description: Puke Pitch polyphonic pitch shifter
 Real-time VST3 pitch shifting for guitar and bass.
EOF
deb="dist/puke-pitch_${version}_amd64.deb"
dpkg-deb --root-owner-group --build "$root" "$deb"
dpkg-deb --extract "$deb" "$work/check"
diff -r "$bundle" "$work/check/usr/lib/vst3/Puke Pitch.vst3"
