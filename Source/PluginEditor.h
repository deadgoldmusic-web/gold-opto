#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

#include "Widgets.h"
#include "TopUnit.h"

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
    dgui::PanelCache panelCache;

    ScaledKnob gain, peak, mix, hf, tube, output;
    juce::Slider meterSelect;
    BatToggle limitToggle { "LIMIT", "COMPRESS" };
    BatToggle powerToggle { "ON", "POWER", true };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SA>> sliderAttachments;
    std::unique_ptr<BA> limitAttachment, powerAttachment;
};

/// Both rack units stacked: AI Multiband / Vocal Rider on top, the opto below.
class Rack : public juce::Component
{
public:
    static constexpr int baseW = 1100, baseH = TopUnit::baseH + FacePlate::baseH;
    explicit Rack (GoldOptoAudioProcessor& p) : top (p), plate (p)
    {
        addAndMakeVisible (top);
        addAndMakeVisible (plate);
        setSize (baseW, baseH);
    }
    void resized() override
    {
        top.setBounds (0, 0, baseW, TopUnit::baseH);
        plate.setBounds (0, TopUnit::baseH, baseW, FacePlate::baseH);
    }
    TopUnit top;
    FacePlate plate;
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
    Rack rack;
    juce::TooltipWindow tooltips { this, 600 };
    float needle = 0.0f;
    double lastTime = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldOptoAudioProcessorEditor)
};
