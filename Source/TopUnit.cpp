#include "TopUnit.h"

using namespace juce;
using dgui::legend;

namespace
{
    const Colour kGold      { 0xffc9a227 };
    const Colour kGoldLight { 0xfff2d77a };
    const Colour kAmber     { 0xffffa53a };
    const Colour kInk       { 0xff1f1606 };
    const char*  kBandNames[4] { "LOW", "LO-MID", "HI-MID", "HIGH" };
    constexpr float kLaneH = 26.0f;    // rider history lane at the bottom of the map
    constexpr float kSpecTop = 0.0f, kSpecBottom = -84.0f;
}

// =============================================================================
//  MAP METER
// =============================================================================
MapMeter::MapMeter (GoldOptoAudioProcessor& p) : proc (p)
{
    setOpaque (true);
}

float MapMeter::xoverHz (int i) const
{
    return proc.apvts.getRawParameterValue (ParamIDs::xover[i])->load();
}

float MapMeter::xToHz (float x) const
{
    const float t = jlimit (0.0f, 1.0f, x / (float) jmax (1, getWidth()));
    return minHz * std::pow (maxHz / minHz, t);
}

float MapMeter::hzToX (float hz) const
{
    return (float) getWidth() * std::log (jmax (minHz, hz) / minHz) / std::log (maxHz / minHz);
}

float MapMeter::specDbToY (float db) const
{
    const float plotH = (float) getHeight() - kLaneH;
    return jmap (jlimit (kSpecBottom, kSpecTop, db), kSpecTop, kSpecBottom, 30.0f, plotH);
}

float MapMeter::eqDbToY (float db) const
{
    const float plotH = (float) getHeight() - kLaneH;
    const float mid = 30.0f + (plotH - 30.0f) * 0.5f;
    return mid - jlimit (-18.0f, 18.0f, db) / 18.0f * (plotH - 30.0f) * 0.45f;
}

void MapMeter::pullAndAnalyse (AnalyzerFifo& fifo, Spectrum& s)
{
    const int n = fifo.pull (scratch.data(), (int) scratch.size());
    for (int i = 0; i < n; ++i)
    {
        s.ring[(size_t) s.writePos] = scratch[(size_t) i];
        s.writePos = (s.writePos + 1) % fftSize;
    }

    std::fill (fftBuffer.begin(), fftBuffer.end(), 0.0f);
    for (int i = 0; i < fftSize; ++i)
        fftBuffer[(size_t) i] = s.ring[(size_t) ((s.writePos + i) % fftSize)];
    window.multiplyWithWindowingTable (fftBuffer.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftBuffer.data());

    const int w = jmax (1, getWidth());
    if ((int) s.displayDb.size() != w)
        s.displayDb.assign ((size_t) w, -120.0f);

    const double sr = jmax (8000.0, proc.getSampleRate());
    const float binHz = (float) (sr / fftSize);
    const float norm  = 4.0f / (float) fftSize;   // Hann: sine of amplitude A peaks at A·N/4
    for (int x = 0; x < w; ++x)
    {
        const float f0 = xToHz ((float) x), f1 = xToHz ((float) x + 1.0f);
        const int b0 = jlimit (1, fftSize / 2 - 1, (int) (f0 / binHz));
        const int b1 = jlimit (b0, fftSize / 2 - 1, (int) (f1 / binHz));
        float mag = 0.0f;
        if (b1 > b0)
            for (int b = b0; b <= b1; ++b) mag = jmax (mag, fftBuffer[(size_t) b]);
        else
        {
            const float pos = f0 / binHz, frac = pos - (float) b0;
            mag = fftBuffer[(size_t) b0] * (1.0f - frac) + fftBuffer[(size_t) jmin (b0 + 1, fftSize / 2)] * frac;
        }
        const float db = Decibels::gainToDecibels (mag * norm, -140.0f)
                       + 3.0f * std::log2 (jmax (20.0f, f0) / 1000.0f);   // +3 dB/oct display tilt
        auto& d = s.displayDb[(size_t) x];
        d = db > d ? d + 0.6f * (db - d) : jmax (db, d - 2.0f);
    }
}

void MapMeter::update()
{
    pullAndAnalyse (proc.preFifo, pre);
    pullAndAnalyse (proc.postFifo, post);

    for (int b = 0; b < 4; ++b)
    {
        grDb[b] = proc.bandGrDb[b].load();
        aiDb[b] = proc.bandAiDb[b].load();
    }
    learning = proc.aiLearning.load();
    aiOn    = proc.apvts.getRawParameterValue (ParamIDs::aiOn)->load() > 0.5f;
    riderOn = proc.apvts.getRawParameterValue (ParamIDs::riderOn)->load() > 0.5f;

    rideHistory[(size_t) historyPos] = proc.riderGainDb.load();
    historyPos = (historyPos + 1) % historySize;
    ++frame;
    repaint();
}

void MapMeter::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth(), plotH = b.getHeight() - kLaneH;

    g.setGradientFill (ColourGradient (Colour (0xff1a1813), 0, 0, Colour (0xff0b0a08), 0, b.getBottom(), false));
    g.fillAll();

    // ---- band zones ----
    float edges[5] { 0.0f, hzToX (xoverHz (0)), hzToX (xoverHz (1)), hzToX (xoverHz (2)), w };
    for (int z = 0; z < 4; ++z)
    {
        g.setColour (kGold.withAlpha (z % 2 == 0 ? 0.045f : 0.085f));
        g.fillRect (Rectangle<float> (edges[z], 0, edges[z + 1] - edges[z], plotH));
    }

    // ---- grid ----
    g.setFont (legend (8.0f, false, 0.05f));
    const float gridHz[] { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    const char* gridTxt[] { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
    for (int i = 0; i < 8; ++i)
    {
        const float x = hzToX (gridHz[i]);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, 30.0f, plotH);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawText (gridTxt[i], Rectangle<float> (x + 2, plotH - 12, 30, 11), Justification::centredLeft);
    }
    const float zeroY = eqDbToY (0.0f);
    g.setColour (Colours::white.withAlpha (0.14f));
    { Path dl; dl.startNewSubPath (0, zeroY); dl.lineTo (w, zeroY);
      Path dashed; const float dash[] { 4.0f, 4.0f }; PathStrokeType (1.0f).createDashedStroke (dashed, dl, dash, 2); g.fillPath (dashed); }
    g.setColour (Colours::white.withAlpha (0.35f));
    for (float db : { 12.0f, 0.0f, -12.0f })
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (w - 26, eqDbToY (db) - 6, 22, 12), Justification::centredRight);

    // ---- spectra ----
    auto specPath = [&] (const Spectrum& s, bool close)
    {
        Path p;
        if (s.displayDb.empty()) return p;
        p.startNewSubPath (0, specDbToY (s.displayDb[0]));
        for (size_t x = 1; x < s.displayDb.size(); x += 2)
            p.lineTo ((float) x, specDbToY (s.displayDb[x]));
        if (close) { p.lineTo (w, plotH); p.lineTo (0, plotH); p.closeSubPath(); }
        return p;
    };
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (Rectangle<int> (0, 0, (int) w, (int) plotH));
        g.setColour (Colours::white.withAlpha (0.10f));
        g.fillPath (specPath (pre, true));
        g.setColour (Colours::white.withAlpha (0.28f));
        g.strokePath (specPath (pre, false), PathStrokeType (1.0f));
        g.setGradientFill (ColourGradient (kGold.withAlpha (0.30f), 0, 40, kGold.withAlpha (0.0f), 0, plotH, false));
        g.fillPath (specPath (post, true));
        g.setColour (kGold);
        g.strokePath (specPath (post, false), PathStrokeType (1.4f));
    }

    // ---- live dynamic-EQ curve (exactly what the AI is applying) ----
    {
        const double sr = jmax (8000.0, proc.getSampleRate());
        float xo[3] { xoverHz (0), xoverHz (1), xoverHz (2) };
        float gains[4];
        for (int i = 0; i < 4; ++i)
            gains[i] = aiOn ? (-grDb[i] + aiDb[i] + proc.apvts.getRawParameterValue (ParamIDs::bandLevel[i])->load()) : 0.0f;
        deadgold::Biquad eq[4];
        deadgold::AIMultiband::designEq (eq, xo, gains, sr);
        Path curve, fill;
        for (int x = 0; x <= (int) w; x += 2)
        {
            const double hz = jmin ((double) xToHz ((float) x), sr * 0.49);
            double db = 0.0;
            for (auto& f : eq) db += f.magnitudeDb (hz, sr);
            const float y = eqDbToY ((float) db);
            if (x == 0) { curve.startNewSubPath (0, y); fill.startNewSubPath (0, zeroY); fill.lineTo (0, y); }
            else        { curve.lineTo ((float) x, y); fill.lineTo ((float) x, y); }
        }
        fill.lineTo (w, zeroY); fill.closeSubPath();
        g.setColour (kAmber.withAlpha (aiOn ? 0.16f : 0.05f));
        g.fillPath (fill);
        g.setColour (kGoldLight.withAlpha (aiOn ? 0.95f : 0.3f));
        g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // ---- crossovers + handles ----
    for (int i = 0; i < 3; ++i)
    {
        const float x = edges[i + 1];
        const bool hot = (i == hoverHandle || i == dragHandle);
        g.setColour (kGold.withAlpha (hot ? 0.9f : 0.45f));
        Path l; l.startNewSubPath (x, 26); l.lineTo (x, plotH);
        Path dashed; const float dash[] { 3.0f, 3.0f };
        PathStrokeType (hot ? 1.5f : 1.0f).createDashedStroke (dashed, l, dash, 2);
        g.fillPath (dashed);
        Path d; d.addPolygon ({ x, plotH - 4 }, 4, hot ? 7.0f : 5.5f, 0.0f);
        g.setColour (hot ? kGoldLight : kGold);
        g.fillPath (d);
        if (hot)
        {
            const float hz = xoverHz (i);
            const String t = hz >= 1000.0f ? String (hz / 1000.0f, 2) + " kHz" : String ((int) hz) + " Hz";
            g.setColour (Colours::black.withAlpha (0.75f));
            const auto r = Rectangle<float> (58, 14).withCentre ({ jlimit (30.0f, w - 30.0f, x), plotH - 20 });
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (kGoldLight);
            g.setFont (legend (9.0f, true, 0.0f));
            g.drawText (t, r, Justification::centred);
        }
    }

    // ---- per-band readouts ----
    for (int z = 0; z < 4; ++z)
    {
        const float x0 = edges[z] + 6.0f, zw = edges[z + 1] - edges[z] - 12.0f;
        if (zw < 30.0f) continue;
        g.setColour (kGoldLight);
        g.setFont (legend (9.5f, true, 0.2f));
        g.drawText (kBandNames[z], Rectangle<float> (x0, 4, zw, 11), Justification::centredLeft);
        g.setFont (legend (8.0f, false, 0.05f));
        g.setColour (Colours::white.withAlpha (0.7f));
        const String txt = aiOn ? "GR " + String (-grDb[z], 1) + "   AI " + (aiDb[z] >= 0 ? "+" : "") + String (aiDb[z], 1)
                                : String ("BYPASSED");
        g.drawText (txt, Rectangle<float> (x0, 15, zw, 10), Justification::centredLeft);
        // GR bar
        const float frac = jlimit (0.0f, 1.0f, grDb[z] / 12.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (Rectangle<float> (x0, 26, zw, 3));
        g.setColour (kAmber);
        g.fillRect (Rectangle<float> (x0, 26, zw * frac, 3));
    }

    // ---- rider history lane ----
    {
        const auto lane = Rectangle<float> (0, plotH, w, kLaneH);
        g.setColour (Colour (0xff050504));
        g.fillRect (lane);
        g.setColour (kGold.withAlpha (0.5f));
        g.drawHorizontalLine ((int) plotH, 0, w);
        const float mid = lane.getCentreY(), half = kLaneH * 0.5f - 3.0f;
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawHorizontalLine ((int) mid, 44, w - 52);
        g.setFont (legend (8.0f, true, 0.2f));
        g.setColour (kGoldLight.withAlpha (0.8f));
        g.drawText ("RIDE", lane.withWidth (40).translated (6, 0), Justification::centredLeft);

        Path p;
        const float x0 = 44.0f, x1 = w - 52.0f;
        for (int i = 0; i < historySize; ++i)
        {
            const float v = rideHistory[(size_t) ((historyPos + i) % historySize)];
            const float x = x0 + (x1 - x0) * (float) i / (float) (historySize - 1);
            const float y = mid - jlimit (-12.0f, 12.0f, v) / 12.0f * half;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (riderOn ? kGold : kGold.withAlpha (0.3f));
        g.strokePath (p, PathStrokeType (1.4f));
        const float now = rideHistory[(size_t) ((historyPos + historySize - 1) % historySize)];
        g.setColour (Colours::white.withAlpha (0.85f));
        g.drawText (riderOn ? (now >= 0 ? "+" : "") + String (now, 1) + " dB" : String ("OFF"),
                    Rectangle<float> (w - 50, plotH, 46, kLaneH), Justification::centredRight);
    }

    // ---- status ----
    {
        String status = ! aiOn ? "AI OFF" : learning ? "AI LEARNING" : "AI ADAPTIVE";
        const float pulse = learning ? 0.5f + 0.5f * std::sin ((float) frame * 0.4f) : 1.0f;
        const Colour c = ! aiOn ? Colours::white.withAlpha (0.4f) : learning ? kAmber.withAlpha (pulse) : Colour (0xff7fd18b);
        auto r = Rectangle<float> (w * 0.5f + 40.0f, plotH + 7.5f, 106, 11);   // in the rider lane
        g.setColour (c);
        g.fillEllipse (r.getX() + 2, r.getCentreY() - 3, 6, 6);
        g.setFont (legend (8.5f, true, 0.2f));
        g.drawText (status, r.withTrimmedLeft (12), Justification::centredLeft);
    }

    g.setColour (kGold);
    g.drawRect (b, 1.2f);
}

int MapMeter::handleAt (float x) const
{
    for (int i = 0; i < 3; ++i)
        if (std::abs (x - hzToX (xoverHz (i))) < 7.0f)
            return i;
    return -1;
}

void MapMeter::mouseMove (const MouseEvent& e)
{
    const int h = e.position.y < (float) getHeight() - kLaneH ? handleAt (e.position.x) : -1;
    if (h != hoverHandle) { hoverHandle = h; repaint(); }
    setMouseCursor (h >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void MapMeter::mouseExit (const MouseEvent&) { hoverHandle = -1; repaint(); }

void MapMeter::mouseDown (const MouseEvent& e)
{
    dragHandle = handleAt (e.position.x);
    if (dragHandle >= 0)
        if (auto* p = proc.apvts.getParameter (ParamIDs::xover[dragHandle]))
            p->beginChangeGesture();
}

void MapMeter::mouseDrag (const MouseEvent& e)
{
    if (dragHandle < 0) return;
    if (auto* p = proc.apvts.getParameter (ParamIDs::xover[dragHandle]))
    {
        float hz = xToHz (e.position.x);
        if (dragHandle > 0) hz = jmax (hz, xoverHz (dragHandle - 1) * 1.3f);
        if (dragHandle < 2) hz = jmin (hz, xoverHz (dragHandle + 1) / 1.3f);
        p->setValueNotifyingHost (p->convertTo0to1 (hz));
        repaint();
    }
}

void MapMeter::mouseUp (const MouseEvent&)
{
    if (dragHandle >= 0)
        if (auto* p = proc.apvts.getParameter (ParamIDs::xover[dragHandle]))
            p->endChangeGesture();
    dragHandle = -1;
}

void MapMeter::mouseDoubleClick (const MouseEvent& e)
{
    const int h = handleAt (e.position.x);
    if (h < 0) return;
    if (auto* p = proc.apvts.getParameter (ParamIDs::xover[h]))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

// =============================================================================
//  RIDER FADER
// =============================================================================
void RiderFader::setState (float rideDb, float inputDb, float targetDb, float rangeDb, bool isGated, bool on)
{
    if (std::abs (rideDb - ride) > 0.01f || std::abs (inputDb - input) > 0.1f || targetDb != target
        || rangeDb != range || isGated != gated || on != enabled)
    {
        ride = rideDb; input = inputDb; target = targetDb; range = rangeDb; gated = isGated; enabled = on;
        repaint();
    }
}

void RiderFader::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d0c0a));
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (kGold);
    g.drawRoundedRectangle (b.reduced (0.6f), 4.0f, 1.2f);

    auto area = b.reduced (8.0f, 10.0f);
    auto readout = area.removeFromBottom (18.0f);
    area.removeFromBottom (6.0f);
    const float top = area.getY() + 6.0f, bot = area.getBottom() - 6.0f;

    // ---- input meter with target + working window ----
    const auto meter = Rectangle<float> (area.getX(), top, 10.0f, bot - top);
    auto inY = [&] (float db) { return jmap (jlimit (-48.0f, 0.0f, db), 0.0f, -48.0f, top, bot); };
    g.setColour (Colour (0xff1e1c18));
    g.fillRect (meter);
    g.setColour (kGold.withAlpha (0.18f));
    g.fillRect (Rectangle<float>::leftTopRightBottom (meter.getX(), inY (target + range), meter.getRight(), inY (target - range)));
    const float lvlY = inY (input);
    g.setGradientFill (ColourGradient (kGoldLight, 0, top, Colour (0xff6b5a2a), 0, bot, false));
    g.fillRect (Rectangle<float>::leftTopRightBottom (meter.getX() + 2, lvlY, meter.getRight() - 2, bot));
    g.setColour (kGoldLight);
    const float ty = inY (target);
    g.fillRect (meter.getX() - 3, ty - 1.0f, meter.getWidth() + 6, 2.0f);
    Path tri; tri.addTriangle (meter.getRight() + 3, ty, meter.getRight() + 8, ty - 4, meter.getRight() + 8, ty + 4);
    g.fillPath (tri);

    // ---- fader track (±12 dB) ----
    const float trackX = area.getRight() - 14.0f;
    auto fy = [&] (float db) { return jmap (jlimit (-12.0f, 12.0f, db), 12.0f, -12.0f, top, bot); };
    g.setColour (kGold.withAlpha (0.12f));
    g.fillRect (Rectangle<float>::leftTopRightBottom (trackX - 9, fy (range), trackX + 9, fy (-range)));
    g.setColour (Colour (0xff000000));
    g.fillRoundedRectangle (trackX - 2.0f, top, 4.0f, bot - top, 2.0f);
    g.setFont (legend (7.5f, false, 0.0f));
    for (float db : { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f })
    {
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawHorizontalLine ((int) fy (db), trackX - 12, trackX - 6);
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (meter.getRight() + 9, fy (db) - 5, trackX - meter.getRight() - 22, 10),
                    Justification::centredRight);
    }

    // fader cap — moves with the rider in real time
    const float cy = fy (enabled ? ride : 0.0f);
    auto cap = Rectangle<float> (26.0f, 15.0f).withCentre ({ trackX, cy });
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (1.5f, 2.0f), 2.0f);
    const bool lit = enabled && ! gated;
    g.setGradientFill (ColourGradient (lit ? Colour (0xfff4f3ee) : Colour (0xff9d9c97), cap.getX(), cap.getY(),
                                       lit ? Colour (0xff9a9993) : Colour (0xff5f5e5a), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.0f);
    g.setColour (lit ? kGold : Colour (0xff3a3a38));
    g.fillRect (cap.getX() + 2, cy - 1.0f, cap.getWidth() - 4, 2.0f);

    // readout
    g.setFont (legend (10.0f, true, 0.0f));
    g.setColour (enabled ? kGoldLight : Colours::white.withAlpha (0.35f));
    const String txt = ! enabled ? String ("OFF") : gated ? String ("HOLD") : (ride >= 0 ? "+" : "") + String (ride, 1);
    g.drawText (txt, readout, Justification::centred);
}

// =============================================================================
//  TOP UNIT
// =============================================================================
TopUnit::TopUnit (GoldOptoAudioProcessor& p) : proc (p), map (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (map);
    addAndMakeVisible (fader);

    auto& st = proc.apvts;
    dgui::setupKnob (aiAmount, *this, st, ParamIDs::aiAmount, "AI AMOUNT", { "0", "50", "100" }, sliderAttachments);
    for (int b = 0; b < 4; ++b)
        dgui::setupKnob (band[b], *this, st, ParamIDs::bandLevel[b], kBandNames[b], { "-12", "0", "+12" }, sliderAttachments);
    dgui::setupKnob (riderTarget, *this, st, ParamIDs::riderTarget, "TARGET", { "-40", "", "-6" }, sliderAttachments);
    dgui::setupKnob (riderRange,  *this, st, ParamIDs::riderRange,  "RANGE",  { "0", "6", "12" }, sliderAttachments);
    dgui::setupKnob (riderSpeed,  *this, st, ParamIDs::riderSpeed,  "SPEED",  { "SLOW", "", "FAST" }, sliderAttachments);

    aiAmount.slider.setTooltip ("How hard the AI works: 0 = transparent, 100 = full adaptive control");
    for (auto& k : band) k.slider.setTooltip ("Band level, applied on top of the AI");
    riderTarget.slider.setTooltip ("Level the Vocal Rider aims for (dBFS RMS)");
    riderRange.slider.setTooltip ("Maximum fader movement up or down");
    riderSpeed.slider.setTooltip ("How quickly the fader rides");

    addAndMakeVisible (aiToggle);
    addAndMakeVisible (riderToggle);
    aiAttachment    = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, ParamIDs::aiOn, aiToggle);
    riderAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (st, ParamIDs::riderOn, riderToggle);
    map.setTooltip ("Drag the gold diamonds to move the crossovers. Double-click one to reset it.");

    setSize (baseW, baseH);
}

TopUnit::~TopUnit()
{
    setLookAndFeel (nullptr);
}

void TopUnit::resized()
{
    map.setBounds (62, 24, 690, 160);
    fader.setBounds (772, 24, 84, 256);

    aiToggle.setBounds (Rectangle<int> (60, 90).withCentre ({ 100, 236 }));
    aiAmount.slider.setBounds (Rectangle<int> (50, 50).withCentre ({ 205, 230 }));
    const int bx[4] { 335, 465, 595, 715 };
    for (int b = 0; b < 4; ++b)
        band[b].slider.setBounds (Rectangle<int> (42, 42).withCentre ({ bx[b], 232 }));

    riderToggle.setBounds (Rectangle<int> (60, 90).withCentre ({ 910, 74 }));
    riderTarget.slider.setBounds (Rectangle<int> (50, 50).withCentre ({ 1000, 70 }));
    riderRange.slider.setBounds  (Rectangle<int> (44, 44).withCentre ({ 915, 212 }));
    riderSpeed.slider.setBounds  (Rectangle<int> (44, 44).withCentre ({ 1000, 212 }));
}

void TopUnit::paint (Graphics& g)
{
    panelCache.draw (g, getLocalBounds().toFloat(), 11, false);

    g.setColour (kInk);
    g.setFont (legend (9.5f, true, 0.3f));
    g.drawText ("AI MULTIBAND  /  MAP METER", Rectangle<float> (80, 6, 300, 14), Justification::centredLeft);
    g.drawText ("VOCAL RIDER", Rectangle<float> (772, 6, 260, 14), Justification::centredLeft);
    g.setColour (DGColours::engraveDeep);
    g.setFont (legend (8.0f, true, 0.4f));
    g.drawText ("DEAD GOLD", Rectangle<float> (600, 6, 150, 14), Justification::centredRight);

    for (auto* k : { &aiAmount, &band[0], &band[1], &band[2], &band[3], &riderTarget, &riderRange, &riderSpeed })
        dgui::drawKnobScale (g, *k, kInk);

    g.setColour (kInk.withAlpha (0.5f));
    g.drawLine (162.0f, 196.0f, 162.0f, 268.0f, 1.0f);   // divider: AI amount | band levels
}

void TopUnit::timerTick (float)
{
    auto& st = proc.apvts;
    fader.setState (proc.riderGainDb.load(), proc.riderInputDb.load(),
                    st.getRawParameterValue (ParamIDs::riderTarget)->load(),
                    st.getRawParameterValue (ParamIDs::riderRange)->load(),
                    proc.riderGated.load(),
                    st.getRawParameterValue (ParamIDs::riderOn)->load() > 0.5f);
    if ((++tick & 1) == 0)
        map.update();
}
