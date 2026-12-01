#pragma once

#include "Mapper.h"
#include "Player.h"
#include "Presets.h"
#include "PreviewDrums.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace amen
{

class AmenMapperProcessor : public juce::AudioProcessor
{
public:
    AmenMapperProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Amen Mapper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- message thread ----
    juce::AudioProcessorValueTreeState params;

    Pattern getPattern() const;
    void setPattern (const Pattern&);
    Settings currentSettings() const;

    void loadFactoryPreset (int index);
    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresetFiles() const;
    bool saveUserPreset (const juce::String& name);
    bool loadPresetFile (const juce::File&);

    juce::File exportMidi() const;          // writes a .mid of the current variation
    int exportBars() const;
    void audition (int slice) { auditionSlice = slice; }
    void newSeed();

    std::atomic<uint32_t> seed { 1 };
    std::atomic<int> patternVersion { 0 };   // bumps when the pattern changes (UI refresh)
    juce::String presetName { "Straight 16" };
    int themeIndex = 0;

    Player& player() { return mapper; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties makeBuses();
    float p (const char* id) const { return params.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float plainValue);
    juce::ValueTree stateTree() const;
    void restoreTree (const juce::ValueTree&);

    Player mapper;
    PreviewDrums drums;
    mutable juce::SpinLock patternLock;
    Pattern sharedPattern;
    std::atomic<bool> patternDirty { true };
    Pattern audioPattern;   // audio-thread copy, used by the preview kit

    std::vector<MidiEvent> midiIn, midiOut;
    std::atomic<int> auditionSlice { -1 };
    int auditionNote = -1, auditionCh = 1;
    int64_t auditionOffIn = 0;
    int lastReshuffles = 0;
    int currentProgram = 0;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmenMapperProcessor)
};

} // namespace amen
