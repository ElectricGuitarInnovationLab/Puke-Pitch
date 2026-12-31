#!/usr/bin/env bash
set -euo pipefail
umask 077
: "${MACOS_CERTIFICATE_P12_BASE64:?Missing certificate archive}"
: "${MACOS_CERTIFICATE_P12_PASSWORD:?Missing certificate password}"
: "${APPLE_NOTARY_KEY_BASE64:?Missing App Store Connect key}"
: "${APPLE_NOTARY_KEY_ID:?Missing key ID}"
: "${APPLE_NOTARY_ISSUER_ID:?Missing issuer ID}"
: "${MACOS_APPLICATION_SIGNING_IDENTITY:?Missing application identity}"
: "${MACOS_INSTALLER_SIGNING_IDENTITY:?Missing installer identity}"

work=$(mktemp -d "$RUNNER_TEMP/signing.XXXXXXXX")
export MACOS_RELEASE_KEYCHAIN="$work/release.keychain-db"
cleanup() {
    security delete-keychain "$MACOS_RELEASE_KEYCHAIN" || true
    rm -rf "$work"
}
trap cleanup EXIT
password=$(openssl rand -hex 32)
security create-keychain -p "$password" "$MACOS_RELEASE_KEYCHAIN"
security set-keychain-settings -lut 21600 "$MACOS_RELEASE_KEYCHAIN"
security unlock-keychain -p "$password" "$MACOS_RELEASE_KEYCHAIN"
security list-keychains -d user -s "$MACOS_RELEASE_KEYCHAIN"

printf %s "$MACOS_CERTIFICATE_P12_BASE64" | base64 -D > "$work/certificates.p12"
security import "$work/certificates.p12" -k "$MACOS_RELEASE_KEYCHAIN" \
    -P "$MACOS_CERTIFICATE_P12_PASSWORD" -f pkcs12 -T /usr/bin/codesign -T /usr/bin/productbuild
security set-key-partition-list -S apple-tool:,apple: -s -k "$password" "$MACOS_RELEASE_KEYCHAIN"
printf %s "$APPLE_NOTARY_KEY_BASE64" | base64 -D > "$work/AuthKey.p8"
xcrun notarytool store-credentials puke-pitch --keychain "$MACOS_RELEASE_KEYCHAIN" \
    --key "$work/AuthKey.p8" --key-id "$APPLE_NOTARY_KEY_ID" --issuer "$APPLE_NOTARY_ISSUER_ID"
rm "$work/certificates.p12" "$work/AuthKey.p8"
unset MACOS_CERTIFICATE_P12_BASE64 MACOS_CERTIFICATE_P12_PASSWORD APPLE_NOTARY_KEY_BASE64
CodesigningScripts/package-mac.sh build
