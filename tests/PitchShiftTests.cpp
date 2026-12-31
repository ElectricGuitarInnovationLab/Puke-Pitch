#include "PitchShift.h"
#include "test_helpers.h"

#include <vector>

namespace {

constexpr int kBlock = 512;

// Streams mono `in` through a shifter in kBlock blocks (the tail as a short
// one), optionally switching to `p2` at sample `switchAt`.
std::vector<float> runPitchShift(const std::vector<float>& in, const PitchShift::Params& p,
                                double fs = kFs, const PitchShift::Params* p2 = nullptr,
                                int switchAt = -1) {
  PitchShift t;
  t.prepare(fs, kBlock);
  t.setEnabled(true);
  t.setParams(p);
  std::vector<float> out;
  out.reserve(in.size());
  for (size_t off = 0; off < in.size(); off += kBlock) {
    if (p2 != nullptr && static_cast<int>(off) == switchAt) t.setParams(*p2);
    const int n = static_cast<int>(std::min<size_t>(kBlock, in.size() - off));
    juce::AudioBuffer<float> buf(1, n);
    buf.copyFrom(0, 0, in.data() + off, n);
    t.process(buf);
    out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + n);
  }
  return out;
}

void expectFinite(const juce::AudioBuffer<float>& buf) {
  for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    for (int i = 0; i < buf.getNumSamples(); ++i) {
      ASSERT_TRUE(std::isfinite(buf.getReadPointer(ch)[i])) << "ch " << ch << " sample " << i;
      ASSERT_LT(std::abs(buf.getReadPointer(ch)[i]), 10.0f);
    }
}

// Largest sample-to-sample step in [from, to).
float maxStep(const std::vector<float>& x, int from, int to) {
  float m = 0.0f;
  for (int i = from + 1; i < to; ++i)
    m = std::max(m, std::abs(x[static_cast<size_t>(i)] - x[static_cast<size_t>(i - 1)]));
  return m;
}

// Energy at `expected` must dominate energy left at `original` in the
// settled tail.
void expectShiftedTo(const std::vector<float>& out, double original, double expected) {
  constexpr int kSettle = 48000, kWindow = 65536;
  ASSERT_GE(out.size(), static_cast<size_t>(kSettle + kWindow));
  const double atExpected = db(goertzelPower(out.data() + kSettle, kWindow, expected));
  const double atOriginal = db(goertzelPower(out.data() + kSettle, kWindow, original));
  EXPECT_GT(atExpected, atOriginal + 20.0)
      << "expected the energy at " << expected << " Hz (" << atExpected << " dB), not at the original "
      << original << " Hz (" << atOriginal << " dB)";
}

}  // namespace

TEST(PitchShiftTest, LatencyFigureMatchesTheEngineAtAnyRate) {
  // The processor reports latency from the parameters via the static
  // figure, before the audio thread has switched windows; the engine the
  // audio thread runs must agree with it, at every window and host rate.
  for (const double fs : {44100.0, 48000.0, 96000.0}) {
    PitchShift t;
    t.prepare(fs, kBlock);
    t.setEnabled(true);
    for (int w = 0; w < static_cast<int>(PitchShift::kWindowMs.size()); ++w) {
      const auto window = PitchShift::windowFromIndex(w);
      PitchShift::Params p;
      p.window = window;
      t.setParams(p);
      EXPECT_EQ(t.latencySamples(), PitchShift::latencySamples(window, fs)) << fs << " Hz, window " << w;
      // The tap's mean delay: halfway between the floor and the buffer.
      const int floor = static_cast<int>(fs * PitchShift::kMinDelayMs / 1000);
      const int buffer = static_cast<int>(fs * PitchShift::windowMs(window) / 1000);
      EXPECT_EQ(t.latencySamples(), (floor + buffer) / 2);
    }
  }
  EXPECT_EQ(PitchShift::latencySamples(PitchShift::Window::ms30, kFs), 768);  // (2 + 30) / 2 ms
  EXPECT_DOUBLE_EQ(PitchShift::latencyMs(PitchShift::Window::ms30), 16.0);
}

TEST(PitchShiftTest, UnityRatioIsAPureDelayAtTheFloor) {
  // Powered on at 0 st the tap does not drift, so the output is the input
  // delayed by the floor (where attacks are re-synced to) at unity gain.
  // Sweeping the knob through 0 therefore never jumps the timing.
  PitchShift::Params p;
  const int floor = PitchShift::minDelaySamples(kFs);
  const auto noise = makeNoise(2 * 48000, 3, 0.4f);
  const auto out = runPitchShift(noise, p);
  EXPECT_EQ(bestCorrelationLag(out, noise, 48000, 8192, floor + 256), floor);
  for (int i = 48000; i < 48000 + 8192; ++i)
    ASSERT_NEAR(out[static_cast<size_t>(i)], noise[static_cast<size_t>(i - floor)], 1e-5f) << i;
  const auto tone = makeSine(3 * 48000, 440.0, 0.5f);
  const auto toneOut = runPitchShift(tone, p);
  const double gain = db(goertzelPower(toneOut.data() + 96000, 16384, 440.0)) -
                      db(goertzelPower(tone.data() + 96000, 16384, 440.0));
  EXPECT_NEAR(gain, 0.0, 0.05);
}

TEST(PitchShiftTest, OctavesUpAndDownLandOnTheFrequency) {
  // Every buffer: two octaves up on the short ones is where the upshift
  // geometry has to shrink its fades to keep a landing range (a splice
  // with nowhere to choose from is not period-matched and drags the pitch).
  const auto in = makeSine(3 * 48000, 440.0, 0.5f);
  for (const int semis : {12, -12, 24, -24})
    for (int w = 0; w < static_cast<int>(PitchShift::kWindowMs.size()); ++w) {
      PitchShift::Params p;
      p.semitones = static_cast<float>(semis);
      p.window = PitchShift::windowFromIndex(w);
      expectShiftedTo(runPitchShift(in, p), 440.0, 440.0 * std::pow(2.0, semis / 12.0));
    }
}

TEST(PitchShiftTest, FractionalShiftsAreContinuous) {
  // The parameter is continuous (STEP is the processor's business): -1.5 st
  // is a ratio of 2^(-1.5/12), not -1 or -2.
  const auto in = makeSine(3 * 48000, 440.0, 0.5f);
  PitchShift::Params p;
  p.semitones = -1.5f;
  expectShiftedTo(runPitchShift(in, p), 440.0, 440.0 * std::pow(2.0, -1.5 / 12.0));
}

TEST(PitchShiftTest, ShiftedToneKeepsUnityGainAtEveryWindow) {
  // Splices land on whole periods of a steady tone, so the crossfades add
  // nothing and take nothing away, at any buffer size.
  const auto in = makeSine(3 * 48000, 220.0, 0.5f);
  for (int w = 0; w < static_cast<int>(PitchShift::kWindowMs.size()); ++w) {
    PitchShift::Params p;
    p.semitones = -2;
    p.window = PitchShift::windowFromIndex(w);
    const auto out = runPitchShift(in, p);
    const double expected = 220.0 * std::pow(2.0, -2.0 / 12.0);
    const double gain = db(goertzelPower(out.data() + 48000, 65536, expected)) -
                        db(goertzelPower(in.data() + 48000, 65536, 220.0));
    EXPECT_NEAR(gain, 0.0, 1.0) << "window " << w;
  }
}

TEST(PitchShiftTest, SpliceBetweenUncorrelatedTapsHoldsTheLevel) {
  // On noise no lag matches, so every drift splice crossfades two
  // uncorrelated signals over the longest fade (120 ms). A plain
  // complementary fade would dip 3 dB in the middle of each one; the gains
  // are normalised by the taps' correlation so the level holds. 20 ms RMS
  // windows of the shifted noise stay within 1 dB of their median.
  const auto in = makeNoise(4 * 48000, 21, 0.4f);
  PitchShift::Params p;
  p.semitones = -2;
  const auto out = runPitchShift(in, p);
  constexpr int kWin = 960;
  std::vector<double> rms;
  for (int end = 48000 + kWin; end <= static_cast<int>(out.size()); end += kWin) {
    double acc = 0.0;
    for (int i = end - kWin; i < end; ++i) acc += static_cast<double>(out[static_cast<size_t>(i)]) * out[static_cast<size_t>(i)];
    rms.push_back(db(acc / kWin));
  }
  auto sorted = rms;
  std::nth_element(sorted.begin(), sorted.begin() + static_cast<long>(sorted.size() / 2), sorted.end());
  const double median = sorted[sorted.size() / 2];
  for (size_t k = 0; k < rms.size(); ++k) EXPECT_NEAR(rms[k], median, 1.0) << "window " << k;
}

TEST(PitchShiftTest, TonalityLimitPassesTheHighsUnshifted) {
  // Above the limit the input bypasses the shifter: an octave up moves a
  // 6 kHz partial to 12 kHz with the limit off, and leaves it at 6 kHz with
  // a 2 kHz limit.
  const auto in = makeSine(3 * 48000, 6000.0, 0.5f);
  PitchShift::Params p;
  p.semitones = 12;
  expectShiftedTo(runPitchShift(in, p), 6000.0, 12000.0);
  p.tonalityHz = 2000.0f;
  expectShiftedTo(runPitchShift(in, p), 12000.0, 6000.0);
  // ... while a partial below the limit still shifts.
  const auto low = makeSine(3 * 48000, 440.0, 0.5f);
  expectShiftedTo(runPitchShift(low, p), 440.0, 880.0);
}

TEST(PitchShiftTest, MixBlendsTheDryBackIn) {
  // Half Mix: an octave down carries the note and its octave at the same
  // level. The dry is held by the floor so a partial Mix lands it with the
  // re-synced attacks: Mix 0 is the input at the floor delay, not the
  // untouched input.
  const auto in = makeSine(3 * 48000, 440.0, 0.5f);
  PitchShift::Params p;
  p.semitones = -12;
  p.mix = 0.5f;
  const auto out = runPitchShift(in, p);
  constexpr int kSettle = 48000, kWindow = 65536;
  const double atDry = db(goertzelPower(out.data() + kSettle, kWindow, 440.0));
  const double atOctave = db(goertzelPower(out.data() + kSettle, kWindow, 220.0));
  EXPECT_NEAR(atDry, atOctave, 1.0);
  p.mix = 0.0f;
  const auto dry = runPitchShift(in, p);
  const int floor = PitchShift::minDelaySamples(kFs);
  for (size_t i = kSettle; i < dry.size(); ++i)
    ASSERT_FLOAT_EQ(dry[i], in[i - static_cast<size_t>(floor)]) << i;
}

TEST(PitchShiftTest, MixStaysInPhaseWithTheTonalityBand) {
  // At the crossover the tonality band is the dry at half level, so a tone
  // there comes out at 1 - Mix / 2. Out of phase, the two cancel at Mix 2/3.
  const auto in = makeSine(3 * 48000, 4000.0, 0.5f);
  constexpr int kSettle = 48000, kWindow = 65536;
  const double ref = db(goertzelPower(in.data() + kSettle, kWindow, 4000.0));
  PitchShift::Params p;
  p.semitones = -12;
  p.tonalityHz = 4000.0f;
  for (const float mix : {1.0f, 2.0f / 3.0f, 0.5f, 0.0f}) {
    p.mix = mix;
    const auto out = runPitchShift(in, p);
    const double level = db(goertzelPower(out.data() + kSettle, kWindow, 4000.0)) - ref;
    EXPECT_NEAR(level, 20.0 * std::log10(1.0 - 0.5 * mix), 0.25) << mix;
  }
}

TEST(PitchShiftTest, PickAttackReSyncsTheTapToTheFloor) {
  // On a sustained note the tap drifts across the buffer; a pick attack
  // must not wait for it. The burst has to appear in the output within the
  // floor plus the re-sync span, wherever the tap was.
  const int floor = PitchShift::minDelaySamples(kFs);
  const int span = static_cast<int>(kFs * 0.004);
  const int fade = static_cast<int>(kFs * 0.002);
  // 1 ms RMS of `x` ending at `end`.
  const auto rms = [](const std::vector<float>& x, int end) {
    double acc = 0.0;
    for (int i = end - 48; i < end; ++i) acc += static_cast<double>(x[static_cast<size_t>(i)]) * x[static_cast<size_t>(i)];
    return std::sqrt(acc / 48.0);
  };
  for (const int holdMs : {700, 1150, 1600, 2050}) {
    const int hold = holdMs * 48;
    // A quiet low note (little energy above the detector's 600 Hz), then a
    // loud broadband burst: a 14 dB step.
    auto in = makeSine(hold + 24000, 110.0, 0.1f);
    const auto burst = makeNoise(24000, 11, 0.9f);
    for (int i = 0; i < 24000; ++i) in[static_cast<size_t>(hold + i)] = burst[static_cast<size_t>(i)];
    PitchShift::Params p;
    p.semitones = -2;
    const auto out = runPitchShift(in, p);
    // Arrival: the first 1 ms window past the step's midpoint level (the
    // tone's RMS is 0.07, the burst's 0.52).
    int arrival = -1;
    for (int end = hold + 48; end < hold + 24000 && arrival < 0; ++end)
      if (rms(out, end) > 0.3) arrival = end;
    ASSERT_GT(arrival, 0) << holdMs;
    const int lag = arrival - hold;
    EXPECT_GE(lag, floor) << holdMs;
    // Floor + re-sync span + the fade + the 1 ms window + 1 ms of detector.
    EXPECT_LE(lag, floor + span + fade + 96) << holdMs;
  }
}

TEST(PitchShiftTest, StereoChannelsShareOneTap) {
  // The lag search and the detector run on the channel mean and both
  // channels read the same tap, so a right channel that is half the left
  // stays exactly half through every splice: the image never smears.
  PitchShift t;
  t.prepare(kFs, kBlock);
  t.setEnabled(true);
  PitchShift::Params p;
  p.semitones = -3;
  t.setParams(p);
  juce::AudioBuffer<float> buf(2, kBlock);
  constexpr int kLength = 192 * kBlock;
  const auto noise = makeNoise(kLength, 5, 0.4f);
  for (int off = 0; off < kLength; off += kBlock) {
    buf.copyFrom(0, 0, noise.data() + off, kBlock);
    buf.copyFrom(1, 0, noise.data() + off, kBlock);
    buf.applyGain(1, 0, kBlock, 0.5f);
    t.process(buf);
    for (int i = 0; i < kBlock; ++i)
      ASSERT_NEAR(buf.getReadPointer(1)[i], 0.5f * buf.getReadPointer(0)[i], 1e-6f) << off + i;
  }
}

TEST(PitchShiftTest, MonoBufferAgainstTheStereoEngineIsSafe) {
  // A genuinely mono host buffer (see
  // ProcessorTest.StereoChainsFoldToMonoWithoutAStereoOutput) feeds the
  // engine from its one channel; nothing may read or write past it.
  PitchShift t;
  t.prepare(kFs, kBlock);
  t.setEnabled(true);
  PitchShift::Params p;
  p.semitones = 7;
  t.setParams(p);
  juce::AudioBuffer<float> mono(1, kBlock);
  const auto noise = makeNoise(kBlock, 99, 0.3f);
  for (int i = 0; i < 50; ++i) {
    mono.copyFrom(0, 0, noise.data(), kBlock);
    t.process(mono);
  }
  expectFinite(mono);
}

TEST(PitchShiftTest, SurvivesRateBlockAndWindowChanges) {
  PitchShift t;
  PitchShift::Params p;
  p.semitones = 5;
  auto run = [&](int block, unsigned seed) {
    juce::AudioBuffer<float> buf(2, block);
    const auto noise = makeNoise(block, seed, 0.3f);
    buf.copyFrom(0, 0, noise.data(), block);
    buf.copyFrom(1, 0, noise.data(), block);
    t.process(buf);
    expectFinite(buf);
  };
  t.prepare(44100.0, 256);
  t.setEnabled(true);
  t.setParams(p);
  run(256, 1);
  // A device change is a fresh prepare(), like a real prepareToPlay.
  t.prepare(96000.0, 1024);
  run(1024, 2);
  // A block bigger than the prepared size (an offline bounce).
  run(4096, 3);
  // Every window, switched live, at both shift directions.
  for (int w = 0; w < static_cast<int>(PitchShift::kWindowMs.size()); ++w) {
    p.window = PitchShift::windowFromIndex(w);
    for (const int semis : {24, -24}) {
      p.semitones = static_cast<float>(semis);
      t.setParams(p);
      for (int i = 0; i < 8; ++i) run(1024, 10 + static_cast<unsigned>(w) + static_cast<unsigned>(i));
    }
  }
}

TEST(PitchShiftTest, ExtremeShiftsStayBounded) {
  for (const int semis : {-24, 24}) {
    PitchShift::Params p;
    p.semitones = static_cast<float>(semis);
    const auto out = runPitchShift(makeNoise(static_cast<int>(kFs), 555u + static_cast<unsigned>(semis), 0.5f), p);
    for (const float s : out) {
      ASSERT_TRUE(std::isfinite(s)) << semis;
      ASSERT_LT(std::abs(s), 10.0f) << semis;
    }
  }
}

TEST(PitchShiftTest, SmoothSweepNeverBreaksTheTone) {
  // STEP off, the knob sweeps: the shift changes a little every block, the
  // whole ±24 both ways in 4 s. A pending lag search must survive the small
  // changes (a tap arriving at the buffer end without a plan would run off
  // the ring), so the tone stays continuous: no sample step past a 220 Hz
  // tone's own (~0.014 at 0.5), no hole, everything finite.
  PitchShift t;
  t.prepare(kFs, kBlock);
  t.setEnabled(true);
  constexpr int kBlocks = 4 * 48000 / kBlock;
  const auto in = makeSine(kBlocks * kBlock, 220.0, 0.5f);
  std::vector<float> out;
  juce::AudioBuffer<float> buf(1, kBlock);
  for (int b = 0; b < kBlocks; ++b) {
    // A triangle: 0 -> +24 -> -24 -> 0.
    const double phase = static_cast<double>(b) / kBlocks;
    const double semis = phase < 0.25 ? 96.0 * phase : phase < 0.75 ? 24.0 - 96.0 * (phase - 0.25) : -24.0 + 96.0 * (phase - 0.75);
    PitchShift::Params p;
    p.semitones = static_cast<float>(semis);
    t.setParams(p);
    buf.copyFrom(0, 0, in.data() + b * kBlock, kBlock);
    t.process(buf);
    out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + kBlock);
  }
  for (const float s : out) ASSERT_TRUE(std::isfinite(s));
  // The shifted tone at +24 st is 880 Hz, whose own step is ~0.058; allow
  // for the fades between uncorrelated taps on top.
  EXPECT_LT(maxStep(out, 48000, static_cast<int>(out.size())), 0.12f);
  for (int end = 48000; end <= static_cast<int>(out.size()); end += 480) {
    double acc = 0.0;
    for (int i = end - 480; i < end; ++i) acc += static_cast<double>(out[static_cast<size_t>(i)]) * out[static_cast<size_t>(i)];
    EXPECT_GT(std::sqrt(acc / 480), 0.15) << "hole at " << end;  // the tone's RMS is 0.35
  }
}

TEST(PitchShiftTest, WindowChangeKeepsTheShift) {
  // Switching buffers mid-stream: the ratio must carry over and the tap
  // must find its way into the new range.
  const auto in = makeSine(4 * 48000, 440.0, 0.5f);
  PitchShift::Params a, b;
  a.semitones = b.semitones = 12;
  a.window = PitchShift::Window::ms20;
  b.window = PitchShift::Window::ms60;
  const auto out = runPitchShift(in, a, kFs, &b, 94 * kBlock);  // on a block edge, or never applied
  expectShiftedTo(out, 440.0, 880.0);
}

TEST(PitchShiftTest, WindowChangeIsSeamless) {
  // Shrinking the buffer from 60 to 20 ms while the tap sits deep in it:
  // the rings keep their audio, so there is no hole, and the tap splices
  // back into range through a crossfade, so there is no step. A 220 Hz
  // tone's own largest step is ~0.014 per sample at 0.5 amplitude.
  const auto in = makeSine(3 * 48000, 220.0, 0.5f);
  PitchShift::Params a, b;
  a.semitones = b.semitones = -2;
  a.window = PitchShift::Window::ms60;
  b.window = PitchShift::Window::ms20;
  const int switchAt = 96 * kBlock;
  const auto out = runPitchShift(in, a, kFs, &b, switchAt);
  EXPECT_LT(maxStep(out, switchAt - 4800, switchAt + 4800), 0.03f);
  for (int end = switchAt + 240; end <= switchAt + 4800; end += 240) {
    double acc = 0.0;
    for (int i = end - 240; i < end; ++i) acc += static_cast<double>(out[static_cast<size_t>(i)]) * out[static_cast<size_t>(i)];
    EXPECT_GT(std::sqrt(acc / 240), 0.25) << "hole at " << end;  // the tone's RMS is 0.35
  }
}

TEST(PitchShiftTest, PowerBlendsInsteadOfStepping) {
  // Power on and off mid-tone: the dry and the shifted signal crossfade
  // over 25 ms; neither edge may step, and after the fade-out lands the
  // engine reports itself stopped so the processor can bypass it. An
  // off/on tap inside the fade-out (one block apart) must turn the blend
  // around, not restart the engine at a nonzero mix.
  PitchShift t;
  t.prepare(kFs, kBlock);
  PitchShift::Params p;
  p.semitones = -5;
  constexpr int kLength = 288 * kBlock;  // ~3 s
  const auto in = makeSine(kLength, 220.0, 0.5f);
  juce::AudioBuffer<float> buf(1, kBlock);
  std::vector<float> out;
  int stoppedAt = -1;
  for (int off = 0; off < kLength; off += kBlock) {
    if (off == 48 * kBlock) t.setEnabled(true);
    if (off == 120 * kBlock) t.setEnabled(false);
    if (off == 121 * kBlock) t.setEnabled(true);
    if (off == 192 * kBlock) t.setEnabled(false);
    buf.copyFrom(0, 0, in.data() + off, kBlock);
    if (t.isRunning()) {
      t.setParams(p);
      t.process(buf);
    } else if (off > 192 * kBlock && stoppedAt < 0) {
      stoppedAt = off;
    }
    out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + kBlock);
  }
  EXPECT_LT(maxStep(out, 0, kLength), 0.03f);
  ASSERT_GT(stoppedAt, 0);
  EXPECT_LT(stoppedAt - 192 * kBlock, 48000 * 0.05) << "the fade-out should land within ~25 ms";
  // Off before the power-on and after the fade-out: the input untouched.
  for (int i = 0; i < 48 * kBlock; ++i) ASSERT_EQ(out[static_cast<size_t>(i)], in[static_cast<size_t>(i)]);
  for (int i = stoppedAt; i < kLength; ++i) ASSERT_EQ(out[static_cast<size_t>(i)], in[static_cast<size_t>(i)]);
  // And it did shift in between.
  const double shifted = 220.0 * std::pow(2.0, -5.0 / 12.0);
  EXPECT_GT(db(goertzelPower(out.data() + 60 * kBlock, 32768, shifted)),
            db(goertzelPower(out.data() + 60 * kBlock, 32768, 220.0)) + 20.0);
}

TEST(PitchShiftTest, TonalityBlendsInsteadOfStepping) {
  const auto in = makeSine(3 * 48000, 220.0, 0.5f);
  PitchShift::Params a, b;
  a.semitones = b.semitones = -2;
  b.tonalityHz = 3000.0f;
  const int switchAt = 96 * kBlock;
  const auto out = runPitchShift(in, a, kFs, &b, switchAt);
  EXPECT_LT(maxStep(out, switchAt - 4800, switchAt + 4800), 0.03f);
}

TEST(PitchShiftTest, UpshiftOnTheSmallestBufferStaysOnPitch) {
  // +12 on 20 ms is the tightest case: the tap covers the buffer in ~12 ms
  // and the guard, fade and search lead eat most of it. Splices must still
  // find whole-period jumps.
  const auto in = makeSine(3 * 48000, 440.0, 0.5f);
  PitchShift::Params p;
  p.semitones = 12;
  p.window = PitchShift::Window::ms20;
  const auto out = runPitchShift(in, p);
  // Peak of a 1.36 s spectrum within 3 cents of 880.
  double best = 0.0, bestF = 0.0;
  for (double f = 870.0; f <= 890.0; f += 0.25) {
    const double pw = goertzelPower(out.data() + 48000, 65536, f);
    if (pw > best) best = pw, bestF = f;
  }
  EXPECT_NEAR(1200.0 * std::log2(bestF / 880.0), 0.0, 3.0) << bestF << " Hz";
}
