#include "Themes.h"

namespace amen
{
using juce::Colour;

const std::vector<Theme>& themes()
{
    static const std::vector<Theme> list = []
    {
        std::vector<Theme> v;
        {
            Theme t;
            t.name = "Rave Flyer";
            t.bgTop = Colour (0xff1a0f2e); t.bgBottom = Colour (0xff0b0716);
            t.panel = Colour (0xff22163b); t.panelEdge = Colour (0xff4b2f7d);
            t.text = Colour (0xfff2ecff); t.textDim = Colour (0xff9c8cc0);
            t.accent = Colour (0xffff3fa4); t.accent2 = Colour (0xff3ff0ff);
            t.cellOff = Colour (0xff2c2048); t.playhead = Colour (0xfffff35c);
            t.roles = { Colour (0xffff5f5f), Colour (0xfffff35c), Colour (0xff3ff0ff), Colour (0xff9b7bff), Colour (0xff6bff9b), Colour (0xffc0b4d8) };
            t.texture = 1; t.knobStyle = 0; t.corner = 4.0f;
            v.push_back (t);
        }
        {
            Theme t;
            t.name = "Pirate Radio";
            t.bgTop = Colour (0xff141414); t.bgBottom = Colour (0xff050505);
            t.panel = Colour (0xff1c1c1a); t.panelEdge = Colour (0xff3d3b2e);
            t.text = Colour (0xfff7f3e3); t.textDim = Colour (0xff9a9682);
            t.accent = Colour (0xffffd400); t.accent2 = Colour (0xffff6a00);
            t.cellOff = Colour (0xff262622); t.playhead = Colour (0xffffffff);
            t.roles = { Colour (0xffff6a00), Colour (0xffffd400), Colour (0xff9ad0ff), Colour (0xffb79b6b), Colour (0xffd9f27a), Colour (0xff8e8a7a) };
            t.texture = 3; t.knobStyle = 1; t.corner = 2.0f;
            v.push_back (t);
        }
        {
            Theme t;
            t.name = "Dubplate";
            t.bgTop = Colour (0xff10201a); t.bgBottom = Colour (0xff07110d);
            t.panel = Colour (0xff15291f); t.panelEdge = Colour (0xff2f5a43);
            t.text = Colour (0xffe9f2df); t.textDim = Colour (0xff88a592);
            t.accent = Colour (0xffe8b923); t.accent2 = Colour (0xffd8402b);
            t.cellOff = Colour (0xff1b3327); t.playhead = Colour (0xfff5e9b0);
            t.roles = { Colour (0xffd8402b), Colour (0xffe8b923), Colour (0xff6cc48a), Colour (0xff4f8f6c), Colour (0xffa9d66b), Colour (0xff9fb3a4) };
            t.texture = 0; t.knobStyle = 2; t.corner = 6.0f;
            v.push_back (t);
        }
        {
            Theme t;
            t.name = "Paper Sleeve";
            t.bgTop = Colour (0xfff3eee2); t.bgBottom = Colour (0xffe6dfcd);
            t.panel = Colour (0xfffbf8f0); t.panelEdge = Colour (0xffc9bfa5);
            t.text = Colour (0xff1f1b14); t.textDim = Colour (0xff6f6656);
            t.accent = Colour (0xffd2412f); t.accent2 = Colour (0xff1f5fa8);
            t.cellOff = Colour (0xffe9e3d3); t.playhead = Colour (0xff1f1b14);
            t.roles = { Colour (0xffd2412f), Colour (0xffe0a31a), Colour (0xff1f5fa8), Colour (0xff8a6fb8), Colour (0xff3f9a62), Colour (0xff9a917e) };
            t.texture = 2; t.knobStyle = 1; t.corner = 3.0f;
            v.push_back (t);
        }
        return v;
    }();
    return list;
}

MapperLookAndFeel::MapperLookAndFeel() { setTheme (themes()[0]); }

void MapperLookAndFeel::setTheme (const Theme& th)
{
    t = th;
    setColour (juce::ResizableWindow::backgroundColourId, t.bgBottom);
    setColour (juce::Label::textColourId, t.text);
    setColour (juce::Slider::textBoxTextColourId, t.text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, t.text);
    setColour (juce::ComboBox::backgroundColourId, t.panel);
    setColour (juce::ComboBox::outlineColourId, t.panelEdge);
    setColour (juce::ComboBox::arrowColourId, t.accent);
    setColour (juce::PopupMenu::backgroundColourId, t.panel);
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent);
    setColour (juce::PopupMenu::highlightedTextColourId, t.bgBottom);
    setColour (juce::TextButton::textColourOffId, t.text);
    setColour (juce::TextButton::textColourOnId, t.bgBottom);
    setColour (juce::ToggleButton::textColourId, t.text);
    setColour (juce::TooltipWindow::backgroundColourId, t.panel);
    setColour (juce::TooltipWindow::textColourId, t.text);
    setColour (juce::TooltipWindow::outlineColourId, t.panelEdge);
    setColour (juce::TextEditor::backgroundColourId, t.panel);
    setColour (juce::TextEditor::textColourId, t.text);
    setColour (juce::TextEditor::outlineColourId, t.panelEdge);
    setColour (juce::AlertWindow::backgroundColourId, t.panel);
    setColour (juce::AlertWindow::textColourId, t.text);
}

juce::Label* MapperLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (juce::FontOptions (12.0f)));
    l->setColour (juce::Label::textColourId, t.textDim);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}

void MapperLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    const auto c = r.getCentre();
    const float rad = size * 0.5f;
    const float ang = start + pos * (end - start);

    if (t.knobStyle == 2)   // segmented ring
    {
        const int segs = 21;
        for (int i = 0; i < segs; ++i)
        {
            const float a = start + (end - start) * (float) i / (float) (segs - 1);
            const bool lit = (float) i / (float) (segs - 1) <= pos + 1e-4f;
            juce::Path p;
            p.addCentredArc (c.x, c.y, rad - 2.0f, rad - 2.0f, 0.0f, a - 0.05f, a + 0.05f, true);
            g.setColour (lit ? t.accent : t.cellOff);
            g.strokePath (p, juce::PathStrokeType (4.0f));
        }
        g.setColour (t.panel.brighter (0.15f));
        g.fillEllipse (juce::Rectangle<float> (rad * 1.1f, rad * 1.1f).withCentre (c));
        g.setColour (t.text);
        g.drawLine (c.x, c.y, c.x + std::sin (ang) * rad * 0.5f, c.y - std::cos (ang) * rad * 0.5f, 2.0f);
        return;
    }

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, rad - 3.0f, rad - 3.0f, 0.0f, start, end, true);
    val.addCentredArc (c.x, c.y, rad - 3.0f, rad - 3.0f, 0.0f, start, ang, true);
    g.setColour (t.cellOff);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (t.accent);
    g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float capR = rad * (t.knobStyle == 1 ? 0.72f : 0.62f);
    auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (t.panel.brighter (0.25f), cap.getX(), cap.getY(), t.panel.darker (0.3f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (t.panelEdge);
    g.drawEllipse (cap, 1.0f);
    g.setColour (t.knobStyle == 1 ? t.accent : t.text);
    const float inner = t.knobStyle == 1 ? 0.15f : 0.35f;
    g.drawLine (c.x + std::sin (ang) * capR * inner, c.y - std::cos (ang) * capR * inner,
                c.x + std::sin (ang) * capR * 0.9f, c.y - std::cos (ang) * capR * 0.9f, 2.2f);
}

void MapperLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? t.accent : t.panel);
    g.fillRoundedRectangle (r, t.corner);
    g.setColour (highlighted ? t.accent : t.panelEdge);
    g.drawRoundedRectangle (r, t.corner, 1.0f);
    g.setColour (on ? t.bgBottom : t.text);
    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

void MapperLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on || down ? t.accent : (highlighted ? t.panel.brighter (0.12f) : t.panel));
    g.fillRoundedRectangle (r, t.corner);
    g.setColour (t.panelEdge);
    g.drawRoundedRectangle (r, t.corner, 1.0f);
}

void MapperLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (t.panel);
    g.fillRoundedRectangle (r, t.corner);
    g.setColour (t.panelEdge);
    g.drawRoundedRectangle (r, t.corner, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (t.accent);
    g.fillPath (arrow);
}

void MapperLookAndFeel::paintBackdrop (juce::Graphics& g, int w, int h) const
{
    g.setGradientFill (juce::ColourGradient (t.bgTop, 0, 0, t.bgBottom, 0, (float) h, false));
    g.fillAll();
    switch (t.texture)
    {
        case 1:   // flyer grid: perspective lines
        {
            g.setColour (t.accent2.withAlpha (0.06f));
            for (int x = -w; x < 2 * w; x += 40)
                g.drawLine ((float) x, (float) h, (float) w * 0.5f + (float) (x - w / 2) * 0.25f, (float) h * 0.45f, 1.0f);
            for (int i = 0; i < 12; ++i)
            {
                const float y = (float) h * 0.45f + (float) h * 0.55f * (float) (i * i) / 121.0f;
                g.drawHorizontalLine ((int) y, 0.0f, (float) w);
            }
            break;
        }
        case 2:   // halftone dots
        {
            g.setColour (t.text.withAlpha (0.035f));
            for (int y = 0; y < h; y += 9)
                for (int x = (y / 9) % 2 * 4; x < w; x += 9)
                {
                    const float s = 1.0f + 1.6f * (float) y / (float) h;
                    g.fillEllipse ((float) x, (float) y, s, s);
                }
            break;
        }
        case 3:   // tape stripes
        {
            g.setColour (t.accent.withAlpha (0.05f));
            for (int x = -h; x < w; x += 28)
            {
                juce::Path p;
                p.addQuadrilateral ((float) x, (float) h, (float) x + 12.0f, (float) h, (float) (x + h) + 12.0f, 0.0f, (float) (x + h), 0.0f);
                g.fillPath (p);
            }
            break;
        }
        default: break;
    }
}

} // namespace amen
