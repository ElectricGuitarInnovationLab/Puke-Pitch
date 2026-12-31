# Puke Pitch

**Puke Pitch** is real-time polyphonic pitch shifter for mono and stereo audio developed by [the RATLab](http://theratlab.org) as part of [Puke Studio](http://puke.studio) and adapted from the [TONE3000 tone3000-plugin](https://github.com/tone-3000/tone3000-plugin). Puke Pitch has substantially diverged from the upstream codebase, and is now an independent repository.

The Puke Pitch VST/AU plugin can be downloaded from the Releases section of this repository. It is also bundled with the installation of [Puke](https://github.com/the-RAT-Lab/Puke), an open-source programming language for creating audio effects, synthesis, and more. For more information about Puke and Puke Amp, visit the [Puke Studio website](https://puke.studio).

## Licensing and contributions

Puke Pitch is licensed under the GNU Affero General Public License v3
(AGPLv3). Read the [software license](LICENSE) or its [rich text version](LicenseText.rtf).
For commercial licensing inquiries, contact info@puke.studio.

The [third-party notices](THIRD_PARTY.md) include TONE3000’s original MIT
license and the licensing terms for JUCE and GoogleTest.

See the [contribution guide](CONTRIBUTING.md),
[Individual Contributor License Agreement](CONTRIBUTOR_LICENSE_AGREEMENT.md)
and [trademark and branding guidelines](TRADEMARK.md).

## Controls

Drag the knob vertically or type a value from −24 to +24 semitones. Double-click
the knob to reset it to zero. At zero the engine still delays the signal by
the 2 ms minimum tap delay.

Open **Advanced** to adjust the following settings.

- **Whole semitones** rounds to the nearest semitone by default. Turn it off
  for fractional shifts and sweeps.
- **Buffer** defaults to 30 ms. Try 20 ms for guitar, 30 ms for bass, or
  40–60 ms for fewer splices on sustained chords. The engine reports the
  mean tap delay to the host (11, 16, 21 or 31 ms respectively).
- **Mix** sets the shifted signal's share of the output. The default is 100%.
- **Preserve highs** passes frequencies above the selected cutoff through
  unshifted. Try it to retain pick noise. The default is Off.

## Build and test

The build requires Git, CMake 3.22 or newer and a C++20 compiler. On the
first configure, CMake fetches JUCE 9.0.7 and GoogleTest 1.15.2 from GitHub
unless you have local copies in `libs/juce` and `libs/googletest`. Omit
`-DPUKE_PITCH_TESTS=ON` and the CTest command to skip tests on a fresh build.

Start in the parent directory where you want to clone the project. If you
already have a checkout, open a terminal in its root and skip the clone and
`cd` commands.

In VS Code, open the folder containing `CMakeLists.txt` and
`scripts/prepare-release.sh`. Run `git clone` from its parent directory
only when you need a new checkout. Cloning inside the repository creates
a nested `Puke-Pitch/` checkout. If you already have one, leave it unstaged
in the outer repository and run release commands from the outer folder.

### macOS (Terminal)

Install Xcode from the App Store and open it once to finish setup. If you
need the command line tools, run `xcode-select --install` and wait for the
installer to finish. With [Homebrew](https://brew.sh/) installed, run

```sh
brew install cmake ninja
git clone https://github.com/ElectricGuitarInnovationLab/Puke-Pitch.git
cd Puke-Pitch
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPUKE_PITCH_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Windows (PowerShell, x64)

Run these commands in an administrator PowerShell window to install Git,
CMake and Visual Studio 2022 Build Tools with the C++ workload.

```powershell
winget install --id Git.Git -e
winget install --id Kitware.CMake -e
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Open a new PowerShell window so it picks up the updated PATH. Select Release
at build and test time because Visual Studio supports multiple configurations.

```powershell
git clone https://github.com/ElectricGuitarInnovationLab/Puke-Pitch.git
cd Puke-Pitch
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPUKE_PITCH_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Linux (Ubuntu 24.04, Bash)

```sh
sudo apt update
sudo apt install git build-essential cmake ninja-build pkg-config \
  libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev \
  libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
  libxi-dev libwebkit2gtk-4.1-dev libegl-dev libglu1-mesa-dev mesa-common-dev
git clone https://github.com/ElectricGuitarInnovationLab/Puke-Pitch.git
cd Puke-Pitch
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPUKE_PITCH_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Build output and installation

All three builds produce `build/PukePitch_artefacts/Release/VST3/Puke Pitch.vst3`.
macOS also produces `build/PukePitch_artefacts/Release/AU/Puke Pitch.component`
and signs both bundles ad hoc for local testing.

To install, copy the entire VST3 bundle to your platform's plug-in folder.

- macOS — `~/Library/Audio/Plug-Ins/VST3`
- Windows — `C:\Program Files\Common Files\VST3`
- Linux — `~/.vst3`

For AUv2 on macOS, copy the component to `~/Library/Audio/Plug-Ins/Components`.

## Releases

See the [release guide](RELEASING.md) for GitHub Actions, macOS signing and
notarization, and publishing with `./scripts/prepare-release.sh MAJOR.MINOR.PATCH`.
In Puke, scan the VST3 folder in plugin sources and select **Puke Pitch**
in a Plugin Host node.
