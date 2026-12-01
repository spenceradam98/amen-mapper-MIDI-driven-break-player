#pragma once

#include "PluginProcessor.h"
#include "Themes.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace amen
{

class AmenMapperEditor;

// The step pattern: one cell per 1/16, one row per bar. Drag a cell up or down (or use the
// wheel) to change its slice, double-click for a rest, right-click for slice / velocity menus.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepGrid (AmenMapperProcessor&, AmenMapperEditor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int stepAt (juce::Point<float>) const;

private:
    juce::Rectangle<float> cellRect (int step) const;
    void setStep (int step, int slice);
    AmenMapperProcessor& proc;
    AmenMapperEditor& owner;
    int dragStep = -1, dragStartSlice = 0;
};

// The slice map: each slice's key, note name and role. Click to hear it, right-click to set its role.
class KeyMap : public juce::Component, public juce::SettableTooltipClient
{
public:
    KeyMap (AmenMapperProcessor&, AmenMapperEditor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int sliceAt (juce::Point<float>) const;
    AmenMapperProcessor& proc;
    AmenMapperEditor& owner;
};

class MidiDragButton : public juce::TextButton
{
public:
    explicit MidiDragButton (AmenMapperProcessor& p) : juce::TextButton ("DRAG MIDI"), proc (p) {}
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }

private:
    AmenMapperProcessor& proc;
    bool dragging = false;
};

class AmenMapperEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 1040, H = 680;

    explicit AmenMapperEditor (AmenMapperProcessor&);
    ~AmenMapperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshNow();

    const Theme& theme() const { return lnf.theme(); }
    int playingStep() const { return shownStep; }
    uint32_t playingSlices() const { return shownMask; }
    int lastSlice() const { return shownSlice; }
    void setHint (const juce::String& s) { hint = s; repaint (hintArea); }

private:
    void timerCallback() override;
    void applyTheme (int index);
    void rebuildPresetMenu();
    void updatePatternControls();

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };

    Knob& knob (const char* id, const juce::String& label);
    Choice& choice (const char* id, const juce::String& label);
    Toggle& toggle (const char* id, const juce::String& label);

    AmenMapperProcessor& proc;
    MapperLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    StepGrid grid;
    KeyMap keys;
    std::map<std::string, std::unique_ptr<Knob>> knobs;
    std::map<std::string, std::unique_ptr<Choice>> choices;
    std::map<std::string, std::unique_ptr<Toggle>> toggles;

    juce::ComboBox presetBox, themeBox, slicesBox, barsBox;
    juce::Label slicesLabel, barsLabel, seedLabel;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, rollButton { "NEW SEED" };
    juce::TextButton straightButton { "STRAIGHT" }, shuffleButton { "SHUFFLE" }, reverseButton { "REVERSE" }, copyButton { "COPY BAR 1" };
    MidiDragButton midiButton;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> headerArea, gridArea, keysArea, controlsArea, hintArea;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sections;
    juce::String hint;
    int shownStep = -1, shownSlice = -1, lastPatternVersion = -1, shownHits = 0;
    uint32_t shownMask = 0, shownSeed = 0;
    bool shownFill = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmenMapperEditor)
};

} // namespace amen
