#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(python3 scripts/release-version.py)
products="${1:-build-release}/PukePitch_artefacts/Release"
out="$PWD/dist"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
root="$work/root"
plugins="$root/Library/Audio/Plug-Ins"
docs="$root/Library/Application Support/Puke Studio/Puke Pitch"
mkdir -p "$out" "$plugins/VST3" "$plugins/Components" "$docs" "$work/resources"
cp LicenseText.rtf "$work/resources/"
cp LICENSE THIRD_PARTY.md LicenseText.rtf "$docs/"
ditto "$products/VST3/Puke Pitch.vst3" "$plugins/VST3/Puke Pitch.vst3"
ditto "$products/AU/Puke Pitch.component" "$plugins/Components/Puke Pitch.component"

signing=()
codesign_args=()
case ${2:-} in
    --unsigned) echo "Local packaging test with ad hoc signatures" ;;
    "")
        : "${MACOS_APPLICATION_SIGNING_IDENTITY:?Set the Developer ID Application identity}"
        : "${MACOS_INSTALLER_SIGNING_IDENTITY:?Set the Developer ID Installer identity}"
        [[ $MACOS_APPLICATION_SIGNING_IDENTITY == "Developer ID Application: "* ]]
        [[ $MACOS_INSTALLER_SIGNING_IDENTITY == "Developer ID Installer: "* ]]
        signing=(--sign "$MACOS_INSTALLER_SIGNING_IDENTITY" --timestamp)
        codesign_args=(--force --timestamp --options runtime --sign "$MACOS_APPLICATION_SIGNING_IDENTITY")
        if [[ -n ${MACOS_RELEASE_KEYCHAIN:-} ]]; then
            signing+=(--keychain "$MACOS_RELEASE_KEYCHAIN")
            codesign_args+=(--keychain "$MACOS_RELEASE_KEYCHAIN")
            notary=(--keychain "$MACOS_RELEASE_KEYCHAIN" --keychain-profile puke-pitch)
        else
            source CodesigningScripts/signing.env
            notary=(--keychain-profile "$NOTARY_PROFILE")
        fi
        ;;
    *) exit 2 ;;
esac

notarize() {
    xcrun notarytool submit "$1" "${notary[@]}" --wait
    xcrun stapler staple "$2"
    xcrun stapler validate "$2"
}

for bundle in "$plugins/VST3/Puke Pitch.vst3" "$plugins/Components/Puke Pitch.component"; do
    name=$(basename "$bundle")
    plist="$bundle/Contents/Info.plist"
    [[ $(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist") == "$version" ]]
    lipo "$bundle/Contents/MacOS/Puke Pitch" -verify_arch arm64 x86_64
    if [[ ${#signing[@]} != 0 ]]; then
        codesign "${codesign_args[@]}" "$bundle"
        codesign --verify --deep --strict "$bundle"
        ditto -c -k --keepParent "$bundle" "$work/submit.zip"
        notarize "$work/submit.zip" "$bundle"
        rm "$work/submit.zip"
    fi
    codesign --verify --deep --strict "$bundle"
    if [[ ${GITHUB_ACTIONS:-} == true ]]; then continue; fi
    archive="$work/${name##*.}"
    mkdir "$archive"
    ditto "$bundle" "$archive/$name"
    cp LICENSE THIRD_PARTY.md LicenseText.rtf "$archive/"
    ditto -c -k "$archive" "$out/Puke-Pitch-$version-macOS-${name##*.}.zip"
done

# Keep upgrades at the system paths even if a user has another copy elsewhere.
pkgbuild --analyze --root "$root" "$work/components.plist"
plutil -replace 0.BundleIsRelocatable -bool false "$work/components.plist"
plutil -replace 1.BundleIsRelocatable -bool false "$work/components.plist"
pkgbuild --root "$root" --component-plist "$work/components.plist" \
    --identifier com.pukestudio.pitch.installer --version "$version" \
    --install-location / --ownership recommended "$work/PukePitch.pkg"
sed "s/@VERSION@/$version/g" CodesigningScripts/Distribution.xml > "$work/Distribution"
pkg="$out/Puke-Pitch-$version-macOS.pkg"
productbuild --distribution "$work/Distribution" --resources "$work/resources" \
    --package-path "$work" ${signing[@]+"${signing[@]}"} "$pkg"
if [[ ${#signing[@]} != 0 ]]; then
    notarize "$pkg" "$pkg"
    pkgutil --check-signature "$pkg"
    spctl --assess --type install --verbose "$pkg"
fi
pkgutil --expand "$pkg" "$work/expanded"
cmp LicenseText.rtf "$work/expanded/Resources/LicenseText.rtf"
