#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/GoldOptoDSP.h"

namespace ParamIDs
{
    inline constexpr const char* peakReduction = "peakReduction";
    inline constexpr const char* gain          = "gain";
    inline constexpr const char* limit         = "limit";
    inline constexpr const char* mix           = "mix";
    inline constexpr const char* hfEmphasis    = "hfEmphasis";
    inline constexpr const char* tube          = "tube";
    inline constexpr const char* output        = "output";
    inline constexpr const char* power         = "power";
    inline constexpr const char* meterMode     = "meterMode";
}

class GoldOptoAudioProcessor : public juce::AudioProcessor
{
public:
    enum MeterMode { meterGainReduction = 0, meterOutput10 = 1, meterOutput4 = 2 };

    GoldOptoAudioProcessor();
    ~GoldOptoAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Meter values for the GUI (written on the audio thread, read on the message thread)
    std::atomic<float> meterGrDb  { 0.0f };
    std::atomic<float> meterOutDb { -100.0f };

private:
    deadgold::GoldOptoDSP dsp;

    std::atomic<float>* pPeak  = nullptr;
    std::atomic<float>* pGain  = nullptr;
    std::atomic<float>* pLimit = nullptr;
    std::atomic<float>* pMix   = nullptr;
    std::atomic<float>* pHf    = nullptr;
    std::atomic<float>* pTube  = nullptr;
    std::atomic<float>* pOut   = nullptr;
    std::atomic<float>* pPower = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldOptoAudioProcessor)
};
