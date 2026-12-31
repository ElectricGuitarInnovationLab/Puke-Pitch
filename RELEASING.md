# Releasing Puke Pitch

Run `./scripts/prepare-release.sh 0.3.1` from the repository root to publish
version 0.3.1. The script updates the CMake project version, commits it and
pushes `main` and the annotated tag `v0.3.1` together. The [Release workflow](.github/workflows/release.yml)
runs the tests on all three platforms and creates a draft only after all builds pass.

| Platform | Release files | Installation |
| --- | --- | --- |
| macOS 11+ (Apple silicon and Intel) | Signed and notarized PKG | The PKG installs both formats in `/Library/Audio/Plug-Ins` |
| Windows x64 | Inno Setup EXE | The EXE installs to `C:\Program Files\Common Files\VST3` |
| Ubuntu 24.04 amd64 | DEB containing the VST3 | Run `sudo apt install ./puke-pitch_0.3.1_amd64.deb` to install under `/usr/lib/vst3` |

Both graphical installers display [LicenseText.rtf](LicenseText.rtf) for
acceptance. Apple Developer ID signing and notarization apply to macOS.
Windows and Linux packages are unsigned. Each release includes `SHA256SUMS.txt`.

## 1. Prepare the repository

1. Commit and merge the release workflow, packaging scripts and guide into
   `main`. The release script needs
   Bash, Git, Python 3 and push access to `main` and `v*` tags on `origin`.

   ```sh
   git add .github/workflows/release.yml .gitattributes .gitignore README.md RELEASING.md
   git add scripts/prepare-release.sh scripts/release-version.py scripts/package-linux.sh scripts/PukePitch.iss
   git add CodesigningScripts/Distribution.xml CodesigningScripts/signing.env CodesigningScripts/*.sh
   git diff --cached --stat
   ```

2. In GitHub, open **Settings → Actions → General**. Enable GitHub Actions
   and allow the official checkout, upload-artifact and download-artifact
   actions. The publish job needs `contents: write` on the repository token.
3. For an unsigned test, open **Actions → Release → Run workflow**, select
   `main` and leave **Sign and notarize macOS builds and create a draft release from main** unchecked.
   Download the three artifacts from the run summary. Unchecked runs only upload artifacts.

## 2. Export the two Apple signing identities

1. Use the Apple Developer Program team that owns the plugin. In
   [Certificates, Identifiers & Profiles](https://developer.apple.com/account/resources/certificates/list),
   obtain a **Developer ID Application** certificate for the plugin bundles
   and a **Developer ID Installer** certificate for the PKG. You can reuse
   existing identities if both certificates are valid and you have their
   private keys. For new certificates, generate the signing request on this
   Mac in Keychain Access and install the issued certificates here.
2. Open **Keychain Access → login → My Certificates**. Expand each identity
   and confirm a private key appears below it. Select both identities and
   choose **File → Export Items**. Choose **Personal Information Exchange
   (.p12)** and set a strong export password. Save as
   `~/Downloads/PukePitch.p12` outside the repository.
3. Copy the full names of both identities, including the team ID in
   parentheses. Check them with `security find-identity -v`. The installer
   identity has a different purpose from the application identity.

## 3. Get the notarization credentials

1. Open [App Store Connect → Users and Access → Integrations](https://appstoreconnect.apple.com/access/integrations/api).
   Under **App Store Connect API → Team Keys**, use a team key with
   notarization access. If needed, ask the Account Holder to enable API
   access and an Admin to create a key with the Developer role.
2. Copy the **Key ID** and **Issuer ID**. Download the private key
   `AuthKey_<KEY_ID>.p8` and store it securely. Apple allows one download.
   You can reuse the Puke Amp team key if you still have the file.
3. The GitHub runner creates a temporary keychain and stores its own
   `puke-pitch` profile using this key. Your Mac's profile is for local
   builds only.

## 4. Add seven repository secrets

Open **Settings → Secrets and variables → Actions → New repository secret**
in **Puke-Pitch**. Add each name exactly as shown. Paste each value without
surrounding quotation marks.

| Secret | Value |
| --- | --- |
| `MACOS_APPLICATION_SIGNING_IDENTITY` | Full `Developer ID Application: … (TEAMID)` name |
| `MACOS_INSTALLER_SIGNING_IDENTITY` | Full `Developer ID Installer: … (TEAMID)` name |
| `MACOS_CERTIFICATE_P12_BASE64` | Base64 of the combined PKCS#12 export |
| `MACOS_CERTIFICATE_P12_PASSWORD` | Password set during export |
| `APPLE_NOTARY_KEY_BASE64` | Base64 of the team API private key |
| `APPLE_NOTARY_KEY_ID` | Team API key ID (from App Store Connect)|
| `APPLE_NOTARY_ISSUER_ID` | Team API issuer UUID (from App Store Connect)|

For the two Base64 values, run each command separately on your Mac and
paste the clipboard into the corresponding secret before the next command.
Replace `KEY_ID` with your actual ID.

```sh
base64 -i ~/Downloads/PukePitch.p12 | tr -d '\n' | pbcopy
base64 -i ~/Downloads/AuthKey_KEY_ID.p8 | tr -d '\n' | pbcopy
```

GitHub limits each secret to 48 KB. Keep the certificate and key files
outside Git. The runner generates its own keychain password and deletes the
temporary keychain and credential files at the end of the signing step.
[GitHub Actions secrets](https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets)

## 5. Test the signed build

1. Run **Actions → Release → Run workflow** on `main` with **Sign and
   notarize macOS builds and create a draft release from main** checked. The macOS job signs each
   universal bundle with hardened runtime, submits it to Apple, staples
   the ticket and verifies the signature. It then builds the PKG from those
   bundles, signs it with Developer ID Installer and separately notarizes,
   staples and checks the PKG.
2. Download and extract the macOS artifact. In its directory, check the
   installer. Substitute the version shown in the
   artifact names.

   ```sh
   pkgutil --check-signature Puke-Pitch-0.1.0-macOS.pkg
   spctl --assess --type install --verbose Puke-Pitch-0.1.0-macOS.pkg
   xcrun stapler validate Puke-Pitch-0.1.0-macOS.pkg
   # After installing the PKG, check both installed bundles.
   for bundle in "/Library/Audio/Plug-Ins/VST3/Puke Pitch.vst3" "/Library/Audio/Plug-Ins/Components/Puke Pitch.component"; do
     codesign --verify --deep --strict --verbose=2 "$bundle"
     xcrun stapler validate "$bundle"
   done
   ```

3. On test machines, open both installers interactively and confirm that
   declining the license prevents installation. Accept it and check that
   the installed plugins load in a host. On macOS run
   `auval -v aufx Ptch Puke` after installing the AU. Check the Linux package
   with `dpkg-deb --info` and `dpkg-deb --contents`.

## 6. Publish

A signed manual run on main creates a draft for the current version. Publish that draft directly or use the command below for a higher version. Use one route per version.

```sh
git switch main
git pull --ff-only origin main
./scripts/prepare-release.sh 0.1.1
```

Use a version higher than the current one in `CMakeLists.txt`. Each part
must be decimal without leading zeroes, up to `65535.255.255`. The script
checks for tracked edits, a synchronized branch and duplicate tags. The
tag must match the project version. The workflow writes the installer names, Windows signing note and a changelog link comparing the previous stable release to the new tag. The first release links to its commit history.

Follow **Actions → Release**. Review the draft under **Releases** and click **Publish release**. After publication, download the files and
`SHA256SUMS.txt` from **Releases**. Run `shasum -a 256 -c SHA256SUMS.txt`
on macOS or `sha256sum -c SHA256SUMS.txt` on Linux in the download directory.

If a job fails, correct missing secrets or transient errors and rerun the
failed jobs from the same Actions run. For a rejected notarization, use
the submission ID from the log with
`xcrun notarytool log SUBMISSION_ID --keychain-profile puke-pitch` on the
Mac using the same Apple team. For a source change, commit the fix and
prepare a higher version. If the atomic push fails, inspect the local
commit and tag before retrying `git push --atomic origin main refs/tags/v0.3.1`.

## Optional local macOS signing

With Xcode, CMake and the two identities installed, create the local
profile once using `xcrun notarytool store-credentials puke-pitch` and
follow the prompts. Check it with
`xcrun notarytool history --keychain-profile puke-pitch`. Set the two
identity names from step 4 and run the local builder.

```sh
export MACOS_APPLICATION_SIGNING_IDENTITY='Developer ID Application: Your Company (TEAMID)'
export MACOS_INSTALLER_SIGNING_IDENTITY='Developer ID Installer: Your Company (TEAMID)'
./CodesigningScripts/build-and-sign.sh
```

The builder runs the Release tests and writes the three Mac files to
`dist/`. To package an existing universal Release build for local testing
without Apple credentials, use
`./CodesigningScripts/package-mac.sh build-release --unsigned`.
Use a separate checkout for unsigned tests if you need to retain the signed
files for the same version.
