#include <BinaryData.h>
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
      juce::AudioParameterFloatAttributes().withAutomatable(true).withLabel("st").withStringFromValueFunction(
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

constexpr auto accent = 0xff7cfa00;
constexpr auto purple = 0xff8f37ff;
constexpr auto lavender = 0xffd5a4fb;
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
    arc(start, end, purple);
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
    auto icon = juce::Drawable::createFromImageData(BinaryData::gear_svg, BinaryData::gear_svgSize);
    icon->replaceColour(juce::Colours::black, juce::Colour(lavender));
    gear.setImages(icon.get());
    gear.onClick = [this] { showSettings(true); };
    addAndMakeVisible(gear);

    auto rat = juce::Drawable::createFromImageData(BinaryData::rat_svg, BinaryData::rat_svgSize);
    ratLogo.setImages(rat.get());
    ratLogo.onClick = [] { juce::URL("https://theratlab.org").launchInDefaultBrowser(); };
    closePage.onClick = [this] { showSettings(false); };
    closePage.setColour(juce::TextButton::buttonColourId, juce::Colour(purple));
    for (auto* link : {&project, &tone, &license, &notices}) {
      link->setColour(juce::HyperlinkButton::textColourId, juce::Colour(lavender));
      link->setFont(juce::FontOptions(15.0f), false);
    }
    for (auto* item : pageItems) addChildComponent(item);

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
    advanced.setColour(juce::TextButton::buttonOnColourId, juce::Colour(purple));
    advanced.setColour(juce::TextButton::textColourOffId, juce::Colour(lavender));
    advanced.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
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
      slider->setColour(juce::Slider::thumbColourId, juce::Colour(lavender));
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

  bool keyPressed(const juce::KeyPress& key) override {
    if (!settingsOpen || key != juce::KeyPress::escapeKey) return false;
    showSettings(false);
    return true;
  }

  void paint(juce::Graphics& g) override {
    g.fillAll(juce::Colour(0xff191d1f));
    g.setColour(juce::Colour(ink));
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    if (settingsOpen) {
      g.drawText("Settings", 22, 14, 170, 28, juce::Justification::centredLeft);
      g.setColour(juce::Colour(0xff24292c));
      g.fillRoundedRectangle(10, 55, 300, 162, 10);
      g.fillRoundedRectangle(10, 230, 300, 236, 10);
      g.setFont(14.0f);
      g.setColour(juce::Colour(ink));
      g.drawText("Adapted by the RATLab", 0, 379, 320, 20, juce::Justification::centred);
      g.setColour(juce::Colour(muted));
      g.drawText("Version " JucePlugin_VersionString, 0, 329, 320, 20, juce::Justification::centred);
    } else {
      const auto title = getAudioProcessor()->getName();
      const int textWidth = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), title);
      const int titleX = (getWidth() - textWidth + (logo ? 40 : 0)) / 2;
      if (logo)
        logo->drawWithin(g, {float(titleX - 40), 8, 32, 32}, juce::RectanglePlacement::centred, 1.0f);
      g.drawText(title, titleX, 12, textWidth, 24, juce::Justification::centred);
      g.setColour(juce::Colour(muted));
      g.setFont(14.0f);
      g.drawText("Semitones", 0, 235, 320, 18, juce::Justification::centred);
      g.drawText("-24", 42, 175, 42, 20, juce::Justification::centred);
      g.drawText("+24", 236, 175, 42, 20, juce::Justification::centred);
    }
    if (settingsOpen || advanced.getToggleState()) {
      const int y = settingsOpen ? 66 : 314;
      g.setColour(juce::Colour(muted));
      g.setFont(14.0f);
      g.drawText("Buffer", 22, y + 40, 103, 26, juce::Justification::centredLeft);
      g.drawText("Mix", 22, y + 78, 103, 26, juce::Justification::centredLeft);
      g.drawText("Preserve highs", 22, y + 116, 103, 26, juce::Justification::centredLeft);
    }
  }

  void resized() override {
    gear.setBounds(277, 7, 34, 34);
    closePage.setBounds(233, 14, 65, 28);
    ratLogo.setBounds(115, 239, 90, 66);
    project.setBounds(90, 305, 140, 24);
    tone.setBounds(50, 353, 220, 24);
    license.setBounds(40, 419, 80, 26);
    notices.setBounds(121, 419, 159, 26);
    pitch.setBounds(64, 40, 192, 196);
    advanced.setBounds(98, 266, 124, 30);
    for (auto* control : controls) control->setVisible(settingsOpen || advanced.getToggleState());
    const int y = settingsOpen ? 66 : 314;
    step.setBounds(18, y, 280, 26);
    window.setBounds(134, y + 40, 164, 26);
    mix.setBounds(128, y + 78, 170, 26);
    tonality.setBounds(128, y + 116, 170, 26);
  }

private:
  void showSettings(bool open) {
    settingsOpen = open;
    gear.setVisible(!open);
    pitch.setVisible(!open);
    advanced.setVisible(!open);
    for (auto* item : pageItems) item->setVisible(open);
    const int height = open || advanced.getToggleState() ? 478 : 310;
    if (getHeight() == height) resized();
    else setSize(320, height);
    repaint();
  }

  bool settingsOpen = false;
  juce::DrawableButton gear{"Settings", juce::DrawableButton::ImageFitted};
  juce::DrawableButton ratLogo{"Visit the RATLab", juce::DrawableButton::ImageFitted};
  juce::TextButton closePage{"Close"};
  const juce::String repository{"https://github.com/ElectricGuitarInnovationLab/Puke-Pitch"};
  juce::HyperlinkButton project{"Puke Pitch", juce::URL(repository)};
  juce::HyperlinkButton tone{"TONE3000 pitch shifter", juce::URL("https://github.com/tone-3000/tone3000-plugin")};
  juce::HyperlinkButton license{"License", juce::URL(repository + "/blob/main/LICENSE")};
  juce::HyperlinkButton notices{"Third-party notices", juce::URL(repository + "/blob/main/THIRD_PARTY.md")};
  std::array<juce::Component*, 6> pageItems{&closePage, &ratLogo, &project, &tone, &license, &notices};
  const std::unique_ptr<juce::Drawable> logo =
      juce::Drawable::createFromImageData(BinaryData::puke_svg, BinaryData::puke_svgSize);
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
