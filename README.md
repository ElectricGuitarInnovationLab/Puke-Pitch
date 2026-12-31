# Puke Pitch

Puke Pitch is a real-time polyphonic pitch shifter for mono and stereo audio.
It builds as a VST3 effect and, on macOS, an Audio Unit (AUv2).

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

Use CMake 3.22 or newer, Ninja and a C++20 compiler. On macOS, install Xcode
and its command line tools. The build uses local JUCE and GoogleTest sources
in `libs/juce` and `libs/googletest` when available. Otherwise CMake fetches
JUCE 9.0.7 and, when tests are enabled, GoogleTest 1.15.2.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPUKE_PITCH_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The bundles are in `build/PukePitch_artefacts/Release/VST3` and
`build/PukePitch_artefacts/Release/AU`. macOS builds receive an ad hoc
signature for local testing. To install, copy the VST3 to
`~/Library/Audio/Plug-Ins/VST3` and the AU to
`~/Library/Audio/Plug-Ins/Components`. Scan the VST3 folder in Puke's
plugin sources and select **Puke Pitch** in a Plugin Host node.

## Credits and licensing

The pitch engine and its DSP tests come from
[TONE3000](https://github.com/tone-3000/tone3000-plugin) under the
[MIT license](LICENSE). JUCE has separate
[AGPLv3 and commercial licensing terms](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md).
