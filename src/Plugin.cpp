#include "PitchShift.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace {
using State = juce::AudioProcessorValueTreeState;
using FloatParam = juce::AudioParameterFloat;
using ID = juce::ParameterID;

State::ParameterLayout makeParameters() {
  State::ParameterLayout layout;
  constexpr float span = PitchShift::kSemitoneRange;
  layout.add(std::make_unique<FloatParam>(
      ID{"pitch", 1}, "Pitch", juce::NormalisableRange<float>{-span, span, 0.01f}, 0.0f,
      juce::AudioParameterFloatAttributes().withLabel("st").withStringFromValueFunction(
          [](float value, int) {
            const int cents = juce::roundToInt(value * 100);
            const auto display = juce::String(cents / 100.0, cents % 100 == 0 ? 0 : 2);
            return (cents > 0 ? "+" : "") + display;
          })));
  layout.add(std::make_unique<juce::AudioParameterBool>(ID{"step", 1}, "Whole semitones", true));
  juce::StringArray windows;
  for (int ms : PitchShift::kWindowMs) windows.add(juce::String(ms) + " ms");
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      ID{"window", 1}, "Buffer", windows, static_cast<int>(PitchShift::kDefaultWindow)));
  layout.add(std::make_unique<FloatParam>(
      ID{"mix", 1}, "Mix", juce::NormalisableRange<float>{0, 100, 1}, 100,
      juce::AudioParameterFloatAttributes().withLabel("%")));
  juce::NormalisableRange<float> cutoff{PitchShift::kTonalityMinHz, PitchShift::kTonalityOffHz, 1};
  cutoff.setSkewForCentre(5000.0f);
  layout.add(std::make_unique<FloatParam>(
      ID{"tonality", 1}, "Preserve highs", cutoff, PitchShift::kTonalityOffHz,
      juce::AudioParameterFloatAttributes().withStringFromValueFunction(
          [](float hz, int) {
            return hz >= PitchShift::kTonalityOffHz ? juce::String("Off") : juce::String(hz, 0) + " Hz";
          })));
  return layout;
}

class Processor final : public juce::AudioProcessor, private State::Listener, private juce::AsyncUpdater {
public:
  Processor()
      : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    state.addParameterListener("window", this);
  }

  ~Processor() override {
    state.removeParameterListener("window", this);
    cancelPendingUpdate();
  }

  const juce::String getName() const override { return "Puke Pitch"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 0.2; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  bool hasEditor() const override { return true; }
  juce::AudioProcessorEditor* createEditor() override;

  bool isBusesLayoutSupported(const BusesLayout& layout) const override {
    const auto output = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet() == output &&
           (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
  }

  void prepareToPlay(double rate, int blockSize) override {
    engine.prepare(rate, blockSize);
    engine.setEnabled(true);
    updateLatency(rate);
  }

  void releaseResources() override {}

  void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override {
    juce::ScopedNoDenormals noDenormals;
    PitchShift::Params params;
    const float semitones = pitch->load();
    params.semitones = step->load() > 0.5f ? std::round(semitones) : semitones;
    params.window = currentWindow();
    params.mix = mix->load() * 0.01f;
    const float hz = tonality->load();
    if (hz < PitchShift::kTonalityOffHz)
      params.tonalityHz = std::min(hz, static_cast<float>(getSampleRate() * 0.49));
    engine.setParams(params);
    engine.process(audio);
  }

  void getStateInformation(juce::MemoryBlock& data) override {
    juce::MemoryOutputStream stream(data, false);
    state.copyState().writeToStream(stream);
  }

  void setStateInformation(const void* data, int size) override {
    if (data == nullptr || size <= 0) return;
    const auto restored = juce::ValueTree::readFromData(data, static_cast<size_t>(size));
    if (restored.hasType(state.state.getType())) state.replaceState(restored);
  }

  State state{*this, nullptr, "PukePitch", makeParameters()};

private:
  PitchShift::Window currentWindow() const {
    return PitchShift::windowFromIndex(static_cast<int>(window->load()));
  }

  // Host latency notifications can take locks. Defer automation changes to the message thread.
  void parameterChanged(const juce::String&, float) override { triggerAsyncUpdate(); }
  void handleAsyncUpdate() override { updateLatency(getSampleRate()); }
  void updateLatency(double rate) {
    if (rate > 0) setLatencySamples(PitchShift::latencySamples(currentWindow(), rate));
  }

  PitchShift engine;
  const std::atomic<float>* pitch = state.getRawParameterValue("pitch");
  const std::atomic<float>* step = state.getRawParameterValue("step");
  const std::atomic<float>* window = state.getRawParameterValue("window");
  const std::atomic<float>* mix = state.getRawParameterValue("mix");
  const std::atomic<float>* tonality = state.getRawParameterValue("tonality");
};

constexpr auto accent = 0xffb9ef69;
constexpr auto ink = 0xfff5f4ee;
constexpr auto muted = 0xffa5acae;

class KnobStyle final : public juce::LookAndFeel_V4 {
  void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                        float start, float end, juce::Slider&) override {
    const juce::Point<float> centre{x + width * 0.5f, y + height * 0.5f};
    const float radius = std::min(width, height) * 0.5f - 8;
    const float angle = start + position * (end - start);
    for (int i = 0; i <= 48; ++i) {
      const float tick = start + (end - start) * i / 48;
      const bool major = i % 6 == 0;
      g.setColour(juce::Colour(i == 24 ? ink : major ? muted : 0xff52595c));
      g.drawLine({centre.getPointOnCircumference(radius + 6, tick),
                  centre.getPointOnCircumference(radius + (major ? 0 : 3), tick)}, major ? 2.0f : 1.0f);
    }
    const auto arc = [&](float from, float to, unsigned colour) {
      juce::Path path;
      path.addCentredArc(centre.x, centre.y, radius - 8, radius - 8, 0, from, to, true);
      g.setColour(juce::Colour(colour));
      g.strokePath(path, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc(start, end, 0xff373d40);
    const float zero = (start + end) * 0.5f;
    arc(std::min(zero, angle), std::max(zero, angle), accent);
    const auto face = juce::Rectangle<float>(2 * radius - 34, 2 * radius - 34).withCentre(centre);
    g.setGradientFill({juce::Colour(0xff42494c), face.getCentreX(), face.getY(),
                       juce::Colour(0xff23272a), face.getCentreX(), face.getBottom(), false});
    g.fillEllipse(face);
    g.setColour(juce::Colour(ink));
    g.drawLine({centre.getPointOnCircumference(radius - 40, angle),
                centre.getPointOnCircumference(radius - 23, angle)}, 4.0f);
  }

  juce::Label* createSliderTextBox(juce::Slider& slider) override {
    auto* label = LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(juce::FontOptions(28.0f, juce::Font::bold));
    return label;
  }
};

class PitchKnob final : public juce::Slider {
public:
  explicit PitchKnob(const juce::ToggleButton& step) : wholeSemitones(step) {}

  double snapValue(double value, DragMode) override {
    return wholeSemitones.getToggleState() ? std::round(value) : value;
  }

private:
  const juce::ToggleButton& wholeSemitones;
};

class Editor final : public juce::AudioProcessorEditor {
public:
  explicit Editor(Processor& processor) : AudioProcessorEditor(processor) {
    pitch.setLookAndFeel(&style);
    pitch.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    pitch.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 130, 36);
    pitch.setColour(juce::Slider::textBoxTextColourId, juce::Colour(ink));
    pitch.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    pitch.setDoubleClickReturnValue(true, 0);
    pitch.setTitle("Pitch in semitones");
    pitch.setMouseDragSensitivity(240);
    addAndMakeVisible(pitch);
    advanced.setClickingTogglesState(true);
    advanced.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff292e30));
    advanced.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff394331));
    advanced.onClick = [this] { setSize(320, advanced.getToggleState() ? 478 : 310); };
    addAndMakeVisible(advanced);

    for (int ms : PitchShift::kWindowMs)
      window.addItem(juce::String(ms) + " ms", window.getNumItems() + 1);
    window.setTitle("Buffer");
    step.setColour(juce::ToggleButton::tickColourId, juce::Colour(accent));
    for (auto* slider : {&mix, &tonality}) {
      slider->setSliderStyle(juce::Slider::LinearHorizontal);
      slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 78, 24);
      slider->setColour(juce::Slider::trackColourId, juce::Colour(accent));
      slider->setColour(juce::Slider::thumbColourId, juce::Colour(ink));
      slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }
    mix.setTitle("Mix");

    tonality.setTitle("Preserve highs");
    for (auto* control : controls) addChildComponent(control);

    auto& state = processor.state;
    pitchBinding.emplace(state, "pitch", pitch);
    mixBinding.emplace(state, "mix", mix);
    tonalityBinding.emplace(state, "tonality", tonality);
    windowBinding.emplace(state, "window", window);
    stepBinding.emplace(state, "step", step);
    pitch.textFromValueFunction = [this, parameter = state.getParameter("pitch")](double value) {
      if (step.getToggleState()) value = std::round(value);
      return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
    };
    step.onStateChange = [this] { pitch.updateText(); };
    pitch.updateText();
    setSize(320, 310);
  }

  ~Editor() override {
    step.onStateChange = nullptr;
    pitch.setLookAndFeel(nullptr);
  }

  void paint(juce::Graphics& g) override {
    g.fillAll(juce::Colour(0xff191d1f));
    g.setColour(juce::Colour(ink));
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText("Puke Pitch", 0, 12, 320, 24, juce::Justification::centred);
    g.setColour(juce::Colour(muted));
    g.setFont(14.0f);
    g.drawText("Semitones", 0, 235, 320, 18, juce::Justification::centred);
    g.drawText("-24", 42, 175, 42, 20, juce::Justification::centred);
    g.drawText("+24", 236, 175, 42, 20, juce::Justification::centred);
    if (advanced.getToggleState()) {
      g.drawText("Buffer", 22, 354, 103, 26, juce::Justification::centredLeft);
      g.drawText("Mix", 22, 392, 103, 26, juce::Justification::centredLeft);
      g.drawText("Preserve highs", 22, 430, 103, 26, juce::Justification::centredLeft);
    }
  }

  void resized() override {
    pitch.setBounds(64, 40, 192, 196);
    advanced.setBounds(98, 266, 124, 30);
    for (auto* control : controls) control->setVisible(advanced.getToggleState());
    step.setBounds(18, 314, 280, 26);
    window.setBounds(134, 354, 164, 26);
    mix.setBounds(128, 392, 170, 26);
    tonality.setBounds(128, 430, 170, 26);
  }

private:
  KnobStyle style;
  juce::Slider mix, tonality;
  juce::ComboBox window;
  juce::ToggleButton step{"Whole semitones"};
  PitchKnob pitch{step};
  juce::TextButton advanced{"Advanced"};
  std::array<juce::Component*, 4> controls{&step, &window, &mix, &tonality};
  std::optional<State::SliderAttachment> pitchBinding, mixBinding, tonalityBinding;
  std::optional<State::ComboBoxAttachment> windowBinding;
  std::optional<State::ButtonAttachment> stepBinding;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}  // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
