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

    // AI Multiband
    inline constexpr const char* aiOn          = "aiOn";
    inline constexpr const char* aiAmount      = "aiAmount";
    inline constexpr const char* bandLevel[4]  { "bandLow", "bandLoMid", "bandHiMid", "bandHigh" };
    inline constexpr const char* xover[3]      { "xoverLow", "xoverMid", "xoverHigh" };

    // Vocal Rider
    inline constexpr const char* riderOn       = "riderOn";
    inline constexpr const char* riderTarget   = "riderTarget";
    inline constexpr const char* riderRange    = "riderRange";
    inline constexpr const char* riderSpeed    = "riderSpeed";
}

/// Lock-free mono sample FIFO from the audio thread to the analyzer.
class AnalyzerFifo
{
public:
    static constexpr int size = 1 << 15;
    void push (const float* l, const float* r, int n) noexcept
    {
        const auto scope = fifo.write (n);   // silently drops what doesn't fit
        auto put = [&] (int start, int count, int offset)
        {
            for (int i = 0; i < count; ++i)
            {
                const int k = offset + i;
                data[(size_t) (start + i)] = r != nullptr ? 0.5f * (l[k] + r[k]) : l[k];
            }
        };
        put (scope.startIndex1, scope.blockSize1, 0);
        put (scope.startIndex2, scope.blockSize2, scope.blockSize1);
    }
    int pull (float* dest, int maxN) noexcept
    {
        const auto scope = fifo.read (juce::jmin (maxN, fifo.getNumReady()));
        std::copy_n (data.begin() + scope.startIndex1, scope.blockSize1, dest);
        std::copy_n (data.begin() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
        return scope.blockSize1 + scope.blockSize2;
    }
private:
    juce::AbstractFifo fifo { size };
    std::vector<float> data = std::vector<float> ((size_t) size, 0.0f);
};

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

    std::atomic<float> riderGainDb  { 0.0f };
    std::atomic<float> riderInputDb { -100.0f };
    std::atomic<bool>  riderGated   { true };
    std::atomic<bool>  aiLearning   { false };
    std::atomic<float> bandGrDb[4]    {};
    std::atomic<float> bandAiDb[4]    {};
    std::atomic<float> bandLevelDb[4] {};

    AnalyzerFifo preFifo, postFifo; // input (dry) and output spectra for the Map Meter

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
    std::atomic<float>* pAiOn = nullptr;
    std::atomic<float>* pAiAmount = nullptr;
    std::atomic<float>* pBand[4] {};
    std::atomic<float>* pXover[3] {};
    std::atomic<float>* pRiderOn = nullptr;
    std::atomic<float>* pRiderTarget = nullptr;
    std::atomic<float>* pRiderRange = nullptr;
    std::atomic<float>* pRiderSpeed = nullptr;

    deadgold::GoldOptoDSP::Params readParams() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldOptoAudioProcessor)
};
