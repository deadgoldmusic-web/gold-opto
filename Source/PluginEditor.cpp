#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float kRotStart = MathConstants<float>::pi * 1.25f;  // 7:30
    constexpr float kRotEnd   = MathConstants<float>::pi * 2.75f;  // 4:30

    Font legend (float size, bool bold = true, float kerning = 0.08f)
    {
        return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (kerning);
    }

    void drawScrew (Graphics& g, Point<float> c, float r, float angle)
    {
        g.setGradientFill (ColourGradient (Colour (0xffeeeeea), c.x - r, c.y - r, Colour (0xff8d8c87), c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (Colour (0xff6b6a66));
        g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.8f);
        g.setColour (Colour (0xff55544f));
        for (int i = 0; i < 2; ++i)
        {
            const float a = angle + i * MathConstants<float>::halfPi;
            g.drawLine (c.x - std::cos (a) * r * 0.65f, c.y - std::sin (a) * r * 0.65f,
                        c.x + std::cos (a) * r * 0.65f, c.y + std::sin (a) * r * 0.65f, 1.6f);
        }
    }
}

// =============================================================================
DeadGoldLookAndFeel::DeadGoldLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, DGColours::ink);
    setColour (BubbleComponent::backgroundColourId, DGColours::knobBlack.withAlpha (0.92f));
    setColour (BubbleComponent::outlineColourId, DGColours::gold);
    setColour (TooltipWindow::textColourId, DGColours::goldLight);
}

void DeadGoldLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, Slider& s)
{
    const bool small = (bool) s.getProperties().getWithDefault ("small", false);
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r  = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  c  = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // drop shadow
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 2.5f, c.y - r + 4.0f, 2 * r, 2 * r);

    // fluted bakelite skirt
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), c.x, c.y - r, Colour (0xff050505), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (Colour (0xff000000).withAlpha (0.55f));
    const int flutes = small ? 18 : 30;
    for (int i = 0; i < flutes; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / (float) flutes;
        g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.80f, a), c.getPointOnCircumference (r * 0.98f, a)), 1.2f);
    }

    // cap
    const float cr = r * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff4b4b4b), c.x - cr * 0.5f, c.y - cr * 0.7f,
                                       DGColours::knobBlack, c.x + cr * 0.4f, c.y + cr * 0.8f, true));
    g.fillEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr, 1.0f);

    // gold centre inlay (Dead Gold touch)
    const float ir = cr * 0.22f;
    g.setGradientFill (ColourGradient (DGColours::goldLight, c.x - ir, c.y - ir, DGColours::goldDeep, c.x + ir, c.y + ir, false));
    g.fillEllipse (c.x - ir, c.y - ir, 2 * ir, 2 * ir);

    // pointer line
    Path p;
    const float pw = small ? 2.2f : 3.2f;
    p.addRoundedRectangle (-pw * 0.5f, -r * 0.97f, pw, r * 0.55f, pw * 0.5f);
    g.setColour (Colour (0xfff5f1e6));
    g.fillPath (p, AffineTransform::rotation (angle).translated (c));
}

// =============================================================================
BatToggle::BatToggle (String upText, String downText, bool withLamp)
    : up (std::move (upText)), down (std::move (downText)), lamp (withLamp)
{
    setClickingTogglesState (true);
}

void BatToggle::paintButton (Graphics& g, bool highlighted, bool)
{
    auto b = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const float cx = b.getCentreX();

    if (lamp)
    {
        const auto lampArea = b.removeFromTop (20.0f);
        const auto lc = lampArea.getCentre();
        const float lr = 7.0f;
        g.setColour (Colour (0xff3a3936));
        g.fillEllipse (lc.x - lr - 2, lc.y - lr - 2, 2 * (lr + 2), 2 * (lr + 2));
        if (on)
        {
            g.setColour (DGColours::lampOn.withAlpha (0.35f));
            g.fillEllipse (lc.x - lr - 5, lc.y - lr - 5, 2 * (lr + 5), 2 * (lr + 5));
        }
        g.setGradientFill (ColourGradient (on ? Colour (0xffffe7a0) : Colour (0xff6e5520), lc.x - 2, lc.y - 3,
                                           on ? DGColours::lampOn.darker (0.2f) : Colour (0xff3b2c0d), lc.x + lr, lc.y + lr, true));
        g.fillEllipse (lc.x - lr, lc.y - lr, 2 * lr, 2 * lr);
    }

    g.setColour (DGColours::ink);
    g.setFont (legend (11.0f));
    g.drawText (up, b.removeFromTop (16.0f), Justification::centred);
    g.drawText (down, b.removeFromBottom (16.0f), Justification::centred);

    // mounting nut
    const auto c = b.getCentre();
    const float nr = 13.0f;
    g.setGradientFill (ColourGradient (Colour (0xfff4f4f2), c.x - nr, c.y - nr, Colour (0xff7d7c78), c.x + nr, c.y + nr, false));
    Path hex;
    hex.addPolygon (c, 6, nr, 0.0f);
    g.fillPath (hex);
    g.setColour (Colour (0xff5d5c58));
    g.strokePath (hex, PathStrokeType (0.8f));
    g.setColour (Colour (0xff2b2a28));
    g.fillEllipse (c.x - 5, c.y - 5, 10, 10);

    // bat handle (tapered chrome lever with round tip), pointing up when on
    const float dir = on ? -1.0f : 1.0f;
    const float len = jmin (b.getHeight() * 0.5f - 2.0f, 30.0f);
    const Point<float> tip (cx, c.y + dir * len);
    Path lever;
    lever.startNewSubPath (c.x - 3.5f, c.y);
    lever.lineTo (tip.x - 5.0f, tip.y);
    lever.lineTo (tip.x + 5.0f, tip.y);
    lever.lineTo (c.x + 3.5f, c.y);
    lever.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillPath (lever, AffineTransform::translation (2.0f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffffff), c.x - 5, c.y, Colour (0xff8f8f8c), c.x + 5, c.y, false));
    g.fillPath (lever);
    g.fillEllipse (tip.x - 6.5f, tip.y - 6.5f, 13.0f, 13.0f);
    g.setColour (Colour (0xff6d6c68));
    g.drawEllipse (tip.x - 6.5f, tip.y - 6.5f, 13.0f, 13.0f, 0.8f);

    if (highlighted)
    {
        g.setColour (DGColours::gold.withAlpha (0.25f));
        g.drawEllipse (c.x - nr - 3, c.y - nr - 3, 2 * nr + 6, 2 * nr + 6, 1.5f);
    }
}

// =============================================================================
float VUMeter::dbToPos (float db)
{
    // VU scales are linear in voltage: -20 VU on the left, +3 VU on the right.
    const float v  = std::pow (10.0f, db / 20.0f);
    const float lo = 0.1f, hi = std::pow (10.0f, 3.0f / 20.0f);
    return jlimit (-0.04f, 1.04f, (v - lo) / (hi - lo));
}

void VUMeter::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // bezel
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (b.translated (2, 3), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3a3833), b.getX(), b.getY(), Colour (0xff121110), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 6.0f);

    auto face = b.reduced (11.0f);
    face.removeFromBottom (10.0f);
    // backlit face
    const Colour faceCol = lit ? DGColours::meterFace : DGColours::meterFace.darker (0.55f);
    g.setGradientFill (ColourGradient (faceCol.brighter (0.08f), face.getCentreX(), face.getY() + face.getHeight() * 0.3f,
                                       faceCol.darker (0.25f), face.getX(), face.getBottom(), true));
    g.fillRoundedRectangle (face, 3.0f);

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (face.toNearestInt());

    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.26f);
    const float radius = face.getHeight() * 0.98f;
    const float a0 = degreesToRadians (-44.0f), a1 = degreesToRadians (44.0f);
    auto angleFor = [&] (float db) { return a0 + dbToPos (db) * (a1 - a0); };

    // red zone
    {
        Path red;
        red.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (0.0f), a1, true);
        g.setColour (Colour (0xffb3261e));
        g.strokePath (red, PathStrokeType (5.0f));
    }
    // main arc
    {
        Path arc;
        arc.addCentredArc (pivot.x, pivot.y, radius - 3.0f, radius - 3.0f, 0.0f, a0, a1, true);
        g.setColour (DGColours::ink);
        g.strokePath (arc, PathStrokeType (1.2f));
    }

    const float marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    g.setFont (legend (10.0f, true, 0.0f));
    for (float m : marks)
    {
        const float a = angleFor (m);
        g.setColour (m >= 0 ? Colour (0xffb3261e) : DGColours::ink);
        g.drawLine (Line<float> (pivot.getPointOnCircumference (radius - 3.0f, a), pivot.getPointOnCircumference (radius + 7.0f, a)), 1.4f);
        const auto tp = pivot.getPointOnCircumference (radius + 15.0f, a);
        const String txt = m > 0 ? "+" + String ((int) m) : String ((int) std::abs (m));
        g.drawText (txt, Rectangle<float> (26, 12).withCentre (tp), Justification::centred);
    }
    // minor ticks
    g.setColour (DGColours::ink.withAlpha (0.7f));
    for (float m = -20.0f; m <= 3.0f; m += 0.5f)
        if (m > -10.0f || std::fmod (std::abs (m), 2.0f) == 0.0f)
        {
            const float a = angleFor (m);
            g.drawLine (Line<float> (pivot.getPointOnCircumference (radius - 3.0f, a), pivot.getPointOnCircumference (radius + 2.5f, a)), 0.6f);
        }

    // legends on the face
    g.setColour (DGColours::ink);
    g.setFont (legend (13.0f, true, 0.1f));
    g.drawText ("VU", face.withTrimmedLeft (10).withTrimmedBottom (8).removeFromBottom (18), Justification::centredLeft);
    g.drawText ("VU", face.withTrimmedRight (10).withTrimmedBottom (8).removeFromBottom (18), Justification::centredRight);

    g.setFont (legend (9.0f, true, 0.25f));
    g.setColour (DGColours::goldDeep);
    g.drawText ("DEAD GOLD", face.withTrimmedBottom (30).removeFromBottom (12), Justification::centred);
    g.setColour (DGColours::inkSoft);
    g.setFont (legend (7.5f, false, 0.25f));
    g.drawText (gr ? "GAIN REDUCTION" : "OUTPUT LEVEL", face.withTrimmedBottom (19).removeFromBottom (10), Justification::centred);

    // needle
    const float na = angleFor (value);
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine (Line<float> (pivot.translated (3, 2), pivot.getPointOnCircumference (radius + 6.0f, na).translated (3, 2)), 1.6f);
    g.setColour (Colour (0xff111111));
    g.drawLine (Line<float> (pivot, pivot.getPointOnCircumference (radius + 6.0f, na)), 1.6f);

    // pivot housing
    g.setColour (Colour (0xff1e1d1b));
    g.fillRect (face.withTop (face.getBottom() - 10.0f));
    g.setColour (DGColours::gold.withAlpha (0.8f));
    g.fillRect (face.withTop (face.getBottom() - 10.0f).withHeight (1.0f));

    // glass sheen
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.18f), face.getX(), face.getY(),
                                       Colours::transparentWhite, face.getX(), face.getCentreY(), false));
    g.fillRect (face.withHeight (face.getHeight() * 0.45f));
}

// =============================================================================
FacePlate::FacePlate (GoldOptoAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    setupKnob (gain,   "GAIN",           { "0", "5", "10", "15", "20", "25", "30", "35", "40" }, true,  ParamIDs::gain);
    setupKnob (peak,   "PEAK REDUCTION", { "0", "10", "20", "30", "40", "50", "60", "70", "80", "90", "100" }, true, ParamIDs::peakReduction);
    setupKnob (mix,    "MIX",            { "DRY", "50", "WET" }, false, ParamIDs::mix);
    setupKnob (hf,     "HF EMPHASIS",    { "0", "5", "10" },    false, ParamIDs::hfEmphasis);
    setupKnob (tube,   "TUBE",           { "0", "5", "10" },    false, ParamIDs::tube);
    setupKnob (output, "OUTPUT",         { "-24", "0", "+24" }, false, ParamIDs::output);

    // meter selector: 3 detented positions on a narrow arc
    meterSelect.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    meterSelect.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    meterSelect.setRotaryParameters (MathConstants<float>::twoPi - degreesToRadians (55.0f),
                                     MathConstants<float>::twoPi + degreesToRadians (55.0f), true);
    meterSelect.getProperties().set ("small", true);
    meterSelect.setMouseDragSensitivity (80);
    addAndMakeVisible (meterSelect);
    sliderAttachments.push_back (std::make_unique<SA> (proc.apvts, ParamIDs::meterMode, meterSelect));
    meterSelect.setTooltip ("Meter: Gain Reduction / Output +10 / Output +4");

    limitToggle.setTooltip ("Compress (~3:1, soft knee) / Limit (~20:1)");
    powerToggle.setTooltip ("Power: bypass with a click-free 20 ms crossfade");
    addAndMakeVisible (limitToggle);
    addAndMakeVisible (powerToggle);
    limitAttachment = std::make_unique<BA> (proc.apvts, ParamIDs::limit, limitToggle);
    powerAttachment = std::make_unique<BA> (proc.apvts, ParamIDs::power, powerToggle);

    addAndMakeVisible (vu);
    setSize (baseW, baseH);
}

FacePlate::~FacePlate()
{
    setLookAndFeel (nullptr);
}

void FacePlate::setupKnob (ScaledKnob& k, const String& title, StringArray scale, bool big, const char* paramID)
{
    k.title = title;
    k.scale = std::move (scale);
    k.big   = big;
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (kRotStart, kRotEnd, true);
    s.setPopupDisplayEnabled (true, true, this, 1500);
    s.getProperties().set ("small", ! big);
    s.setMouseDragSensitivity (big ? 260 : 200);
    addAndMakeVisible (s);
    sliderAttachments.push_back (std::make_unique<SA> (proc.apvts, paramID, s));

    if (auto* param = proc.apvts.getParameter (paramID))
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void FacePlate::resized()
{
    gain.slider  .setBounds (Rectangle<int> (100, 100).withCentre ({ 305, 195 }));
    vu.setBounds (435, 58, 230, 160);
    peak.slider  .setBounds (Rectangle<int> (100, 100).withCentre ({ 795, 195 }));
    limitToggle  .setBounds (Rectangle<int> (76, 112).withCentre ({ 130, 205 }));
    meterSelect  .setBounds (Rectangle<int> (46, 46).withCentre ({ 975, 120 }));
    powerToggle  .setBounds (Rectangle<int> (76, 130).withCentre ({ 975, 222 }));

    const int y = 340;
    mix.slider   .setBounds (Rectangle<int> (48, 48).withCentre ({ 330, y }));
    hf.slider    .setBounds (Rectangle<int> (48, 48).withCentre ({ 500, y }));
    tube.slider  .setBounds (Rectangle<int> (48, 48).withCentre ({ 670, y }));
    output.slider.setBounds (Rectangle<int> (48, 48).withCentre ({ 840, y }));
}

void FacePlate::drawKnobScale (Graphics& g, const ScaledKnob& k)
{
    const auto c = k.slider.getBounds().toFloat().getCentre();
    const float r = k.slider.getWidth() * 0.5f;
    const int n = k.scale.size();

    // fine ticks, like a printed dial
    g.setColour (DGColours::ink);
    const int ticks = k.big ? 50 : 20;
    for (int i = 0; i <= ticks; ++i)
    {
        const float a = kRotStart + (kRotEnd - kRotStart) * (float) i / (float) ticks;
        const bool major = (i * (n - 1)) % ticks == 0;
        const float r0 = r + 3.0f, r1 = r + (major ? 10.0f : (k.big ? 6.0f : 5.0f));
        g.drawLine (Line<float> (c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a)), major ? 1.4f : 0.7f);
    }

    // numbers
    g.setFont (legend (k.big ? 14.0f : 10.0f, false, 0.0f));
    for (int i = 0; i < n; ++i)
    {
        const float a  = kRotStart + (kRotEnd - kRotStart) * (float) i / (float) (n - 1);
        const auto  tp = c.getPointOnCircumference (r + (k.big ? 22.0f : 17.0f), a);
        g.drawText (k.scale[i], Rectangle<float> (36, 16).withCentre (tp), Justification::centred);
    }

    // title
    g.setFont (legend (k.big ? 13.0f : 10.5f, true, 0.18f));
    const float ty = c.y + r + (k.big ? 34.0f : 26.0f);
    g.drawText (k.title, Rectangle<float> (180, 16).withCentre ({ c.x, ty }), Justification::centred);
}

void FacePlate::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat();

    // ---- rack ears ----
    const float earW = 42.0f;
    for (auto ear : { all.withWidth (earW), all.withLeft (all.getRight() - earW) })
    {
        g.setGradientFill (ColourGradient (DGColours::ear.brighter (0.1f), ear.getX(), 0, DGColours::ear.darker (0.15f), ear.getRight(), 0, false));
        g.fillRect (ear);
        g.setColour (Colour (0xff8e8d88));
        g.drawRect (ear, 1.0f);
        for (float yy : { 0.22f, 0.78f })
        {
            const auto slot = Rectangle<float> (14.0f, 26.0f).withCentre ({ ear.getCentreX(), all.getHeight() * yy });
            g.setColour (Colour (0xff2a2a28));
            g.fillRoundedRectangle (slot, 7.0f);
            g.setColour (Colours::white.withAlpha (0.4f));
            g.drawRoundedRectangle (slot.translated (0, 1), 7.0f, 0.6f);
        }
    }

    // ---- satin aluminium faceplate ----
    auto panel = all.reduced (earW, 0.0f);
    g.setGradientFill (ColourGradient (DGColours::panelTop, 0, panel.getY(), DGColours::panelBottom, 0, panel.getBottom(), false));
    g.fillRect (panel);
    Random rng (7);
    for (int i = 0; i < 260; ++i) // subtle brushed grain
    {
        const float yy = panel.getY() + rng.nextFloat() * panel.getHeight();
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.025f + rng.nextFloat() * 0.03f));
        g.drawHorizontalLine ((int) yy, panel.getX(), panel.getRight());
    }
    g.setColour (Colours::white.withAlpha (0.55f));
    g.drawHorizontalLine ((int) panel.getY() + 1, panel.getX(), panel.getRight());
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawRect (panel, 1.0f);

    // screws
    for (auto pt : { Point<float> (58, 16), Point<float> (1042, 16), Point<float> (58, 409), Point<float> (1042, 409),
                     Point<float> (550, 409), Point<float> (550, 16) })
        drawScrew (g, pt, 6.0f, pt.x * 0.013f);

    // ---- Dead Gold branding (top-left) ----
    {
        auto brand = Rectangle<float> (78, 30, 300, 80);
        g.setColour (DGColours::ink);
        g.setFont (legend (30.0f, true, 0.04f));
        g.drawText ("DEAD GOLD", brand.removeFromTop (34), Justification::centredLeft);
        g.setColour (DGColours::goldDeep);
        g.setFont (legend (11.0f, true, 0.65f));
        g.drawText ("PLUGINS", brand.removeFromTop (14), Justification::centredLeft);

        // gold slash + product legend
        Path slash;
        slash.startNewSubPath (250, 70);
        slash.lineTo (282, 34);
        g.setColour (DGColours::gold);
        g.strokePath (slash, PathStrokeType (3.0f));
        g.setColour (DGColours::goldDeep);
        g.fillRect (Rectangle<float> (78, 80, 330, 2.0f));

        g.setColour (DGColours::ink);
        g.setFont (legend (11.0f, true, 0.3f));
        g.drawText ("GOLD OPTO", Rectangle<float> (290, 40, 120, 14), Justification::centredLeft);
        g.setFont (legend (8.0f, false, 0.3f));
        g.drawText ("MODEL DG-2", Rectangle<float> (290, 56, 120, 12), Justification::centredLeft);
        g.setFont (legend (8.5f, false, 0.42f));
        g.drawText ("OPTICAL LEVELING AMPLIFIER", Rectangle<float> (78, 87, 300, 12), Justification::centredLeft);
    }

    // ---- knob scales & titles ----
    for (auto* k : { &gain, &peak })
        drawKnobScale (g, *k);

    // ---- meter selector legends ----
    {
        const auto c = meterSelect.getBounds().toFloat().getCentre();
        const float r = 34.0f;
        g.setColour (DGColours::ink);
        g.setFont (legend (9.0f, true, 0.08f));
        const float a0 = -degreesToRadians (55.0f), a1 = degreesToRadians (55.0f);
        const char* labels[] = { "GAIN RED.", "OUT +10", "OUT +4" };
        for (int i = 0; i < 3; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i * 0.5f;
            g.drawLine (Line<float> (c.getPointOnCircumference (25.0f, a), c.getPointOnCircumference (29.0f, a)), 1.2f);
            g.drawText (labels[i], Rectangle<float> (64, 12).withCentre (c.getPointOnCircumference (r + 10.0f, a)), Justification::centred);
        }
        g.setFont (legend (8.5f, true, 0.25f));
        g.drawText ("METER", Rectangle<float> (80, 12).withCentre ({ c.x, c.y + 34.0f }), Justification::centred);
    }

    // ---- lower "Dead Gold" strip: parallel & colour controls ----
    {
        auto strip = Rectangle<float> (72, 294, 956, 104);
        g.setColour (Colour (0xff1a1917));
        g.fillRoundedRectangle (strip, 4.0f);
        g.setColour (DGColours::gold);
        g.drawRoundedRectangle (strip.reduced (3.0f), 3.0f, 1.2f);

        g.setColour (DGColours::goldLight);
        g.setFont (legend (12.0f, true, 0.3f));
        g.drawText ("PARALLEL", Rectangle<float> (98, 318, 140, 14), Justification::centredLeft);
        g.drawText ("& COLOR", Rectangle<float> (98, 334, 140, 14), Justification::centredLeft);
        g.setFont (legend (8.0f, false, 0.25f));
        g.setColour (DGColours::gold.withAlpha (0.75f));
        g.drawText ("SIDECHAIN HF  /  TRIODE", Rectangle<float> (98, 352, 180, 12), Justification::centredLeft);

        g.setFont (legend (8.0f, false, 0.25f));
        g.drawText ("DEAD GOLD PLUGINS", Rectangle<float> (900, 372, 118, 12), Justification::centredRight);

        // re-colour the small-knob scales for the dark strip
        for (auto* k : { &mix, &hf, &tube, &output })
        {
            Graphics::ScopedSaveState ss (g);
            const auto c = k->slider.getBounds().toFloat().getCentre();
            const float r = k->slider.getWidth() * 0.5f;
            g.setColour (DGColours::goldLight);
            const int n = k->scale.size();
            for (int i = 0; i <= 20; ++i)
            {
                const float a = kRotStart + (kRotEnd - kRotStart) * (float) i / 20.0f;
                const bool major = (i * (n - 1)) % 20 == 0;
                g.drawLine (Line<float> (c.getPointOnCircumference (r + 3.0f, a), c.getPointOnCircumference (r + (major ? 8.0f : 5.0f), a)), major ? 1.2f : 0.6f);
            }
            g.setFont (legend (9.0f, false, 0.0f));
            for (int i = 0; i < n; ++i)
            {
                const float a = kRotStart + (kRotEnd - kRotStart) * (float) i / (float) (n - 1);
                g.drawText (k->scale[i], Rectangle<float> (34, 12).withCentre (c.getPointOnCircumference (r + 17.0f, a)), Justification::centred);
            }
            g.setFont (legend (9.5f, true, 0.2f));
            g.drawText (k->title, Rectangle<float> (120, 12).withCentre ({ c.x, c.y + r + 21.0f }), Justification::centred);
        }
    }
}

// =============================================================================
GoldOptoAudioProcessorEditor::GoldOptoAudioProcessorEditor (GoldOptoAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), plate (p)
{
    addAndMakeVisible (plate);

    setResizable (true, true);
    setResizeLimits (FacePlate::baseW / 2, FacePlate::baseH / 2, FacePlate::baseW * 2, FacePlate::baseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) FacePlate::baseW / (double) FacePlate::baseH);
    setSize (FacePlate::baseW, FacePlate::baseH);

    lastTime = Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void GoldOptoAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff111110));
}

void GoldOptoAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) FacePlate::baseW;
    plate.setBounds (0, 0, FacePlate::baseW, FacePlate::baseH);
    plate.setTransform (AffineTransform::scale (scale));
}

void GoldOptoAudioProcessorEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = (float) jlimit (0.0, 0.1, (now - lastTime) * 0.001);
    lastTime = now;

    const int mode = (int) proc.apvts.getRawParameterValue (ParamIDs::meterMode)->load();
    const bool powered = proc.apvts.getRawParameterValue (ParamIDs::power)->load() > 0.5f;

    float target;
    if (mode == GoldOptoAudioProcessor::meterGainReduction)
        target = -proc.meterGrDb.load();                                    // rests at 0 VU, drops with GR
    else
        target = proc.meterOutDb.load() - (mode == GoldOptoAudioProcessor::meterOutput10 ? -12.0f : -18.0f); // 0 VU = -12 / -18 dBFS
    target = jlimit (-30.0f, 6.0f, target);

    // VU-style ballistics (~300 ms to 99 %)
    needle += (target - needle) * (1.0f - std::exp (-dt / 0.065f));
    plate.vu.setNeedle (needle, mode == GoldOptoAudioProcessor::meterGainReduction, powered);
}
