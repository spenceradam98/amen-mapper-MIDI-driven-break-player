// UI themes: colours plus a backdrop texture and knob style per theme.
#pragma once

#include "Mapper.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace amen
{
struct Theme
{
    juce::String name;
    juce::Colour bgTop, bgBottom, panel, panelEdge, text, textDim, accent, accent2, cellOff, playhead;
    std::array<juce::Colour, (size_t) Role::Count> roles;
    int texture = 0;     // 0 none, 1 rave flyer grid, 2 print halftone, 3 tape stripes
    int knobStyle = 0;   // 0 arc, 1 pointer cap, 2 segmented
    float corner = 5.0f;
};

const std::vector<Theme>& themes();

class MapperLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MapperLookAndFeel();
    void setTheme (const Theme&);
    const Theme& theme() const { return t; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (12.5f, juce::Font::bold)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void paintBackdrop (juce::Graphics&, int w, int h) const;

private:
    Theme t;
};
} // namespace amen
