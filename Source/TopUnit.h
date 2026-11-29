// Gold Opto — Dead Gold Plugins. Top rack unit: AI Multiband Map Meter + Vocal Rider.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Widgets.h"
#include "UIShared.h"

/// Real-time "map" of the whole processor: input & output spectrum, the four
/// AI bands with their live compression / AI gain, the exact dynamic-EQ curve
/// being applied, draggable crossovers, and a scrolling Vocal Rider history.
class MapMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MapMeter (GoldOptoAudioProcessor&);
    void update();                              // call from the GUI timer (~30 Hz)
    void paint (juce::Graphics&) override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;
    static constexpr int historySize = 300;
    static constexpr float minHz = 20.0f, maxHz = 20000.0f;

    struct Spectrum
    {
        std::vector<float> ring = std::vector<float> (fftSize, 0.0f);
        int writePos = 0;
        std::vector<float> displayDb;           // one value per pixel column
    };

    void pullAndAnalyse (AnalyzerFifo&, Spectrum&);
    float xToHz (float x) const;
    float hzToX (float hz) const;
    float specDbToY (float db) const;
    float eqDbToY (float db) const;
    int  handleAt (float x) const;
    float xoverHz (int i) const;

    GoldOptoAudioProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fftBuffer = std::vector<float> (2 * fftSize, 0.0f);
    std::vector<float> scratch = std::vector<float> (AnalyzerFifo::size, 0.0f);
    Spectrum pre, post;

    float grDb[4] {}, aiDb[4] {};
    std::vector<float> rideHistory = std::vector<float> (historySize, 0.0f);
    int historyPos = 0;
    bool learning = false, aiOn = true, riderOn = true;
    int hoverHandle = -1, dragHandle = -1;
    int frame = 0;
};

/// Vertical fader that moves in real time with the Vocal Rider's gain, next to
/// an input meter showing the target line and the rider's working window.
class RiderFader : public juce::Component
{
public:
    void setState (float rideDb, float inputDb, float targetDb, float rangeDb, bool gated, bool on);
    void paint (juce::Graphics&) override;
private:
    float ride = 0, input = -100, target = -18, range = 6;
    bool gated = true, enabled = true;
};

class TopUnit : public juce::Component
{
public:
    static constexpr int baseW = 1100, baseH = 290;

    explicit TopUnit (GoldOptoAudioProcessor&);
    ~TopUnit() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerTick (float dt);

private:
    GoldOptoAudioProcessor& proc;
    DeadGoldLookAndFeel lnf;
    dgui::PanelCache panelCache;

    MapMeter map;
    RiderFader fader;
    dgui::Knob aiAmount, band[4], riderTarget, riderRange, riderSpeed;
    BatToggle aiToggle    { "AI", "OFF" };
    BatToggle riderToggle { "RIDE", "OFF" };

    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aiAttachment, riderAttachment;

    float shownRide = 0.0f;
    int tick = 0;
};
