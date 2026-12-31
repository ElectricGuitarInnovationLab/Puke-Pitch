# Puke Pitch development guide

These instructions apply across the repository. Keep changes focused and follow
the surrounding C++ style. Puke Pitch is a C++20 JUCE pitch shifter for live
playing. Protect audio continuity, low latency and session compatibility.

## Where to start

- [PitchShift.h](src/PitchShift.h) documents the engine and its timing contract.
  [PitchShift.cpp](src/PitchShift.cpp) implements waveform matching and processing.
- [Plugin.cpp](src/Plugin.cpp) handles host callbacks, parameters, state and the editor.
- [PitchShiftTests.cpp](tests/PitchShiftTests.cpp) covers DSP.
  [PluginTests.cpp](tests/PluginTests.cpp) covers host integration.
- [CONTROLS.md](CONTROLS.md) explains the audible trade-offs. Update it when
  control behavior or defaults change.

## Real-time audio rules

- Keep `processBlock` and everything it calls free of heap allocation,
  deallocation, locks, waits, logging, file access and UI calls. Check
  ownership transfers for destructors that could run on the audio thread.
- Allocate and prepare resources in `prepareToPlay` or `PitchShift::prepare`.
  Size delay storage for the largest window so automation can change Buffer
  without rebuilding the engine or dropping audio history.
- Bound work per callback. Keep drift searches incremental and onset searches
  bounded. Check the cost when attacks, splices and automation coincide.
- Preserve the shared stereo tap and independent channel histories. Exercise
  mono input, stereo input and changing block lengths.
- For performance changes, compare before and after in Release on the same
  machine with identical audio, sample rate and block size. Include small
  blocks, dense attacks and extreme shifts. Report typical and peak callback
  times against the block deadline. At 48 kHz, 64 samples allow about 1.33 ms
  for the entire host audio graph. Check for dropouts in a host.

## Latency and sound

- Buffer controls the internal window. The host reports the mean of the
  2 ms minimum delay and the window, calculated in samples. Preserve the
  agreement between the engine and static latency calculations. Keep host
  latency notifications on the existing asynchronous path during automation.
- Preserve attack resynchronization toward the minimum delay. Check both
  attack timing and reported latency when changing the engine.
- The 20, 30, 40 and 60 ms windows report approximately 11, 16, 21 and
  31 ms respectively. The 30 ms default covers a full cycle of bass low E.
  Before proposing a smaller window or new default, compare pitch accuracy,
  splice artifacts and CPU peaks on real guitar and bass, including low
  tunings and sustained chords.
- Preserve smoothed transitions, dry alignment at the minimum delay,
  crossover phase matching and bit-exact passthrough after power fades out.
  Exercise partial Mix with Preserve highs enabled.

## Host compatibility

- Treat parameter IDs, version hints, ranges, choice indices and serialized
  state as public contracts. Preserve existing Buffer indices when adding
  choices. Check saved sessions and automation before changing mappings.
- Keep processor behavior independent of editor lifetime. Test recall and
  automation with the editor closed and after reopening it.
- Discuss substantial DSP, state or platform changes with maintainers.
  Follow [CONTRIBUTING.md](CONTRIBUTING.md) and preserve third-party notices.

## Build and verify

Use the platform instructions in [README.md](README.md#build-and-test).
For a single-configuration Release build with tests enabled:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPUKE_PITCH_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run the suite for code changes. Add focused regression coverage for behavior
the existing tests miss. For DSP changes, check pitch accuracy, gain, clicks
and stereo alignment across sample rates, buffer changes and pitch sweeps.
Test affected formats in a host (VST3 and AU on macOS). Report the commands,
platforms, hosts and results, including any checks you could not run.
