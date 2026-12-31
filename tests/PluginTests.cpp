#include "test_helpers.h"
#include <juce_audio_processors/juce_audio_processors.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace {
using Plugin = std::unique_ptr<juce::AudioProcessor>;

juce::RangedAudioParameter& parameter(juce::AudioProcessor& plugin, const juce::String& id) {
  for (auto* param : plugin.getParameters()) {
    auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param);
    if (ranged && ranged->getParameterID() == id) return *ranged;
  }
  throw std::runtime_error("Missing parameter " + id.toStdString());
}

void set(juce::AudioProcessor& plugin, const juce::String& id, float value) {
  auto& param = parameter(plugin, id);
  param.setValueNotifyingHost(param.convertTo0to1(value));
}

TEST(Plugin, StateAndLatency) {
  juce::ScopedJuceInitialiser_GUI gui;
  Plugin original(createPluginFilter());
  EXPECT_EQ(parameter(*original, "pitch").getCurrentValueAsText(), "0");
  set(*original, "pitch", -7.5f);
  set(*original, "step", 0);
  set(*original, "window", 3);
  set(*original, "mix", 40);
  set(*original, "tonality", 5000);
  juce::MemoryBlock saved;
  original->getStateInformation(saved);

  Plugin restored(createPluginFilter());
  restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
  for (auto* param : original->getParameters()) {
    const auto id = dynamic_cast<juce::RangedAudioParameter&>(*param).getParameterID();
    EXPECT_NEAR(parameter(*restored, id).getValue(), param->getValue(), 0.00001f);
  }
  restored->setRateAndBufferSizeDetails(kFs, 128);
  restored->prepareToPlay(kFs, 128);
  EXPECT_EQ(restored->getLatencySamples(), 1488);
  restored->releaseResources();
}

TEST(Plugin, MonoAndStereoShift) {
  juce::ScopedJuceInitialiser_GUI gui;
  for (int channels : {1, 2}) {
    Plugin plugin(createPluginFilter());
    const auto bus = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    ASSERT_TRUE(plugin->setBusesLayout({{bus}, {bus}}));
    auto& pitch = parameter(*plugin, "pitch");
    EXPECT_TRUE(pitch.isAutomatable());
    plugin->setRateAndBufferSizeDetails(kFs, 128);
    plugin->prepareToPlay(kFs, 128);
    EXPECT_EQ(plugin->getLatencySamples(), 768);
    juce::AudioBuffer<float> audio(channels, 128);
    juce::MidiBuffer midi;
    auto input = makeSine(128 * 1000, 440, 0.25f);
    std::vector<float> output(input.size());
    for (int offset = 0; offset < static_cast<int>(input.size()); offset += 128) {
      if (offset == 128 * 50) pitch.setValueNotifyingHost(pitch.convertTo0to1(11.8f));
      for (int ch = 0; ch < channels; ++ch) audio.copyFrom(ch, 0, input.data() + offset, 128);
      plugin->processBlock(audio, midi);
      std::copy_n(audio.getReadPointer(0), 128, output.data() + offset);
    }
    const auto* settled = output.data() + 48000;
    EXPECT_GT(db(goertzelPower(settled, 65536, 880)), db(goertzelPower(settled, 65536, 440)) + 20);
    {
      std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorAndMakeActive());
      ASSERT_NE(editor, nullptr);
      juce::Slider* knob = nullptr;
      for (auto* child : editor->getChildren())
        if (child->getTitle() == "Pitch in semitones") knob = dynamic_cast<juce::Slider*>(child);
      ASSERT_NE(knob, nullptr);
      EXPECT_NEAR(knob->getValue(), 11.8, 0.001);
      pitch.setValueNotifyingHost(pitch.convertTo0to1(-5.0f));
      EXPECT_NEAR(knob->getValue(), -5.0, 0.001);
    }
    plugin->releaseResources();
  }
}
}  // namespace
