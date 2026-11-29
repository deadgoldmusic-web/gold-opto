#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

// =============================================================================
//  Dead Gold look: vintage rack faceplate (light satin aluminium, rack ears,
//  black bakelite knobs with printed scales, bat-handle toggles, VU in the
//  middle) with Dead Gold branding and gold accents.
// =============================================================================
namespace DGColours
{
    const juce::Colour panelTop    { 0xffd9d8d3 };
    const juce::Colour panelBottom { 0xffc3c2bc };
    const juce::Colour ear         { 0xffb9b8b2 };
    const juce::Colour ink         { 0xff1d1c1a };  // printed legends
    const juce::Colour inkSoft     { 0xff4a4844 };
    const juce::Colour gold        { 0xffc9a227 };
    const juce::Colour goldDeep    { 0xff8a6b12 };
    const juce::Colour goldLight   { 0xfff2d77a };
    const juce::Colour knobBlack   { 0xff141414 };
    const juce::Colour meterFace   { 0xfff3e6c2 };
    const juce::Colour lampOn      { 0xffffb238 };
}

class DeadGoldLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DeadGoldLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

/// Chrome bat-handle toggle switch. "Up" = toggled on.
class BatToggle : public juce::ToggleButton
{
public:
    BatToggle (juce::String upText, juce::String downText, bool withLamp = false);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    juce::String up, down;
    bool lamp;
};

/// VU meter with Dead Gold face.
class VUMeter : public juce::Component
{
public:
    void setNeedle (float vuDb, bool grMode, bool isLit)
    {
        if (std::abs (vuDb - value) > 0.005f || grMode != gr || isLit != lit)
        {
            value = vuDb; gr = grMode; lit = isLit;
            repaint();
        }
    }
    void paint (juce::Graphics&) override;
private:
    static float dbToPos (float db);
    float value = 0.0f;
    bool  gr = true, lit = true;
};

/// The fixed-size faceplate; the editor scales it to any window size.
class FacePlate : public juce::Component
{
public:
    static constexpr int baseW = 1100, baseH = 420;

    explicit FacePlate (GoldOptoAudioProcessor&);
    ~FacePlate() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    VUMeter vu;

private:
    struct ScaledKnob
    {
        juce::Slider slider;
        juce::String title;
        juce::StringArray scale;   // printed numbers, spread evenly from min to max
        bool big = true;
    };

    void setupKnob (ScaledKnob&, const juce::String& title, juce::StringArray scale, bool big, const char* paramID);
    void drawKnobScale (juce::Graphics&, const ScaledKnob&);

    GoldOptoAudioProcessor& proc;
    DeadGoldLookAndFeel lnf;

    ScaledKnob gain, peak, mix, hf, tube, output;
    juce::Slider meterSelect;
    BatToggle limitToggle { "LIMIT", "COMPRESS" };
    BatToggle powerToggle { "ON", "POWER", true };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SA>> sliderAttachments;
    std::unique_ptr<BA> limitAttachment, powerAttachment;
};

class GoldOptoAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GoldOptoAudioProcessorEditor (GoldOptoAudioProcessor&);
    ~GoldOptoAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    GoldOptoAudioProcessor& proc;
    FacePlate plate;
    float needle = 0.0f;
    double lastTime = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldOptoAudioProcessorEditor)
};
