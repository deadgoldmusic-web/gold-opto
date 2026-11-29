// Gold Opto — Dead Gold Plugins. Shared drawing helpers for both rack units.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace dgui
{
using namespace juce;

inline constexpr float kRotStart = MathConstants<float>::pi * 1.25f;  // 7:30
inline constexpr float kRotEnd   = MathConstants<float>::pi * 2.75f;  // 4:30

inline Font legend (float size, bool bold = true, float kerning = 0.08f)
{
    return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (kerning);
}

inline void drawScrew (Graphics& g, Point<float> c, float r, float angle)
{
    // gold-plated pan-head screw
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 0.8f, c.y - r + 1.2f, 2 * r, 2 * r);
    ColourGradient cg (Colour (0xfffff1b8), c.x - r * 0.6f, c.y - r * 0.7f, Colour (0xff7a5812), c.x + r, c.y + r, true);
    cg.addColour (0.45, Colour (0xffd9ad4b));
    g.setGradientFill (cg);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (Colour (0xff5a410d));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.8f);
    for (int i = 0; i < 2; ++i)
    {
        const float a = angle + (float) i * MathConstants<float>::halfPi;
        const float dx = std::cos (a) * r * 0.65f, dy = std::sin (a) * r * 0.65f;
        g.setColour (Colour (0xfffff0c0).withAlpha (0.6f));
        g.drawLine (c.x - dx + 0.6f, c.y - dy + 0.8f, c.x + dx + 0.6f, c.y + dy + 0.8f, 1.0f);
        g.setColour (Colour (0xff3e2c08));
        g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, 1.6f);
    }
}

/// Polished, brushed gold-plated rack panel with brass ears and gold screws.
inline void drawRackPanel (Graphics& g, Rectangle<float> all, int grainSeed, bool centreScrews = true)
{
    const float earW = 42.0f;
    Random rng (grainSeed);

    // ---- antique-brass rack ears ----
    for (auto e : { all.withWidth (earW), all.withLeft (all.getRight() - earW) })
    {
        ColourGradient eg (Colour (0xff6b4c12), e.getX(), 0, Colour (0xff5e430f), e.getRight(), 0, false);
        eg.addColour (0.35, Colour (0xffc99b3d));
        eg.addColour (0.55, Colour (0xffe6c06a));
        eg.addColour (0.80, Colour (0xff9a7226));
        g.setGradientFill (eg);
        g.fillRect (e);
        for (int i = 0; i < (int) (e.getHeight() * 0.8f); ++i)   // vertical brushing on the ears
        {
            g.setColour ((rng.nextBool() ? Colour (0xfffff0c0) : Colour (0xff3a2806)).withAlpha (0.04f + rng.nextFloat() * 0.05f));
            const float x = e.getX() + rng.nextFloat() * e.getWidth();
            g.drawVerticalLine ((int) x, e.getY(), e.getBottom());
        }
        g.setColour (Colour (0xff3e2c08));
        g.drawRect (e, 1.0f);
        for (float yy : { 0.22f, 0.78f })
        {
            const auto slot = Rectangle<float> (14.0f, 26.0f).withCentre ({ e.getCentreX(), all.getY() + all.getHeight() * yy });
            g.setColour (Colour (0xff120c02));
            g.fillRoundedRectangle (slot, 7.0f);
            g.setColour (Colour (0xfff6d98a).withAlpha (0.55f));
            g.drawRoundedRectangle (slot.translated (0, 1), 7.0f, 0.7f);
        }
    }

    // ---- polished gold plate: several reflection bands, like a real curved highlight ----
    auto panel = all.reduced (earW, 0.0f);
    ColourGradient pg (Colour (0xff8f6a1c), 0, panel.getY(), Colour (0xff936b20), 0, panel.getBottom(), false);
    pg.addColour (0.05, Colour (0xffe9c46a));
    pg.addColour (0.15, Colour (0xfffbe7a1));
    pg.addColour (0.30, Colour (0xffdcae48));
    pg.addColour (0.52, Colour (0xffb8862b));
    pg.addColour (0.70, Colour (0xffe1b752));
    pg.addColour (0.84, Colour (0xfff5da8a));
    pg.addColour (0.95, Colour (0xffc39434));
    g.setGradientFill (pg);
    g.fillRect (panel);

    // brushed grain: many short, faint horizontal strokes of varying length
    const int strokes = (int) (panel.getHeight() * 5.0f);
    for (int i = 0; i < strokes; ++i)
    {
        const float yy  = panel.getY() + rng.nextFloat() * panel.getHeight();
        const float len = panel.getWidth() * (0.15f + 0.85f * rng.nextFloat());
        const float x0  = panel.getX() + rng.nextFloat() * (panel.getWidth() - len);
        const bool light = rng.nextBool();
        g.setColour ((light ? Colour (0xfffff6d6) : Colour (0xff4a3307)).withAlpha ((light ? 0.05f : 0.045f) + rng.nextFloat() * 0.05f));
        g.fillRect (x0, yy, len, 0.6f + rng.nextFloat() * 0.5f);
    }

    // diagonal specular sheen
    {
        ColourGradient sh (Colours::white.withAlpha (0.0f), panel.getX(), panel.getY(),
                           Colours::white.withAlpha (0.0f), panel.getRight(), panel.getBottom(), false);
        sh.addColour (0.28, Colours::white.withAlpha (0.0f));
        sh.addColour (0.36, Colours::white.withAlpha (0.20f));
        sh.addColour (0.44, Colours::white.withAlpha (0.0f));
        sh.addColour (0.70, Colours::white.withAlpha (0.0f));
        sh.addColour (0.74, Colours::white.withAlpha (0.09f));
        sh.addColour (0.78, Colours::white.withAlpha (0.0f));
        g.setGradientFill (sh);
        g.fillRect (panel);
    }
    // darker toward the ends, like light falling off a plated sheet
    {
        ColourGradient vg (Colours::black.withAlpha (0.18f), panel.getX(), 0, Colours::black.withAlpha (0.18f), panel.getRight(), 0, false);
        vg.addColour (0.12, Colours::black.withAlpha (0.0f));
        vg.addColour (0.88, Colours::black.withAlpha (0.0f));
        g.setGradientFill (vg);
        g.fillRect (panel);
    }

    // bevelled edges
    g.setColour (Colour (0xfffff4c8).withAlpha (0.95f));
    g.fillRect (panel.getX(), panel.getY(), panel.getWidth(), 1.5f);
    g.setColour (Colour (0xfffff4c8).withAlpha (0.35f));
    g.fillRect (panel.getX(), panel.getY() + 1.5f, panel.getWidth(), 1.5f);
    g.setColour (Colour (0xff3e2b06).withAlpha (0.85f));
    g.fillRect (panel.getX(), panel.getBottom() - 2.0f, panel.getWidth(), 2.0f);
    g.setColour (Colour (0xff3e2b06).withAlpha (0.6f));
    g.fillRect (panel.getX(), panel.getY(), 1.2f, panel.getHeight());
    g.fillRect (panel.getRight() - 1.2f, panel.getY(), 1.2f, panel.getHeight());

    const float l = panel.getX() + 16.0f, r = panel.getRight() - 16.0f, t = panel.getY() + 16.0f, b = panel.getBottom() - 11.0f;
    for (auto pt : { Point<float> (l, t), Point<float> (r, t), Point<float> (l, b), Point<float> (r, b) })
        drawScrew (g, pt, 6.0f, pt.x * 0.013f);
    if (centreScrews)
        for (auto pt : { Point<float> (panel.getCentreX(), t), Point<float> (panel.getCentreX(), b) })
            drawScrew (g, pt, 6.0f, pt.x * 0.013f);
}

/// The metal texture is expensive, so it is rendered once (at 2x for sharpness)
/// and re-used, rather than redrawn every time a meter animates.
struct PanelCache
{
    Image image;
    int w = 0, h = 0;

    void draw (Graphics& g, Rectangle<float> area, int seed, bool centreScrews = true)
    {
        const int W = (int) area.getWidth(), H = (int) area.getHeight();
        if (image.isNull() || W != w || H != h)
        {
            w = W; h = H;
            image = Image (Image::ARGB, W * 2, H * 2, true);
            Graphics ig (image);
            ig.addTransform (AffineTransform::scale (2.0f));
            drawRackPanel (ig, { 0.0f, 0.0f, (float) W, (float) H }, seed, centreScrews);
        }
        g.drawImage (image, area, RectanglePlacement::stretchToFit);
    }
};

/// A knob plus its printed scale and title.
struct Knob
{
    Slider slider;
    String title;
    StringArray scale;
};

inline void setupKnob (Knob& k, Component& parent, AudioProcessorValueTreeState& state, const char* paramID,
                       const String& title, StringArray scale,
                       std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>>& attachments)
{
    k.title = title;
    k.scale = std::move (scale);
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (kRotStart, kRotEnd, true);
    s.setPopupDisplayEnabled (true, true, &parent, 1500);
    s.getProperties().set ("small", true);
    s.setMouseDragSensitivity (200);
    parent.addAndMakeVisible (s);
    attachments.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramID, s));
    if (auto* p = state.getParameter (paramID))
        s.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

inline void drawKnobScale (Graphics& g, const Knob& k, Colour ink)
{
    const auto c = k.slider.getBounds().toFloat().getCentre();
    const float r = (float) k.slider.getWidth() * 0.5f;
    const int n = k.scale.size();
    g.setColour (ink);
    for (int i = 0; i <= 20; ++i)
    {
        const float a = kRotStart + (kRotEnd - kRotStart) * (float) i / 20.0f;
        const bool major = n > 1 && (i * (n - 1)) % 20 == 0;
        g.drawLine (Line<float> (c.getPointOnCircumference (r + 3.0f, a), c.getPointOnCircumference (r + (major ? 8.0f : 5.0f), a)),
                    major ? 1.2f : 0.6f);
    }
    g.setFont (legend (9.0f, false, 0.0f));
    for (int i = 0; i < n; ++i)
    {
        const float a = kRotStart + (kRotEnd - kRotStart) * (float) i / (float) (n - 1);
        g.drawText (k.scale[i], Rectangle<float> (36, 12).withCentre (c.getPointOnCircumference (r + 17.0f, a)), Justification::centred);
    }
    g.setFont (legend (9.5f, true, 0.2f));
    g.drawText (k.title, Rectangle<float> (120, 12).withCentre ({ c.x, c.y + r + 21.0f }), Justification::centred);
}

} // namespace dgui
