#include "PluginProcessor.h"
#include "PluginEditor.h"

GoldOptoAudioProcessor::GoldOptoAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoldOptoState", createLayout())
{
    pPeak  = apvts.getRawParameterValue (ParamIDs::peakReduction);
    pGain  = apvts.getRawParameterValue (ParamIDs::gain);
    pLimit = apvts.getRawParameterValue (ParamIDs::limit);
    pMix   = apvts.getRawParameterValue (ParamIDs::mix);
    pHf    = apvts.getRawParameterValue (ParamIDs::hfEmphasis);
    pTube  = apvts.getRawParameterValue (ParamIDs::tube);
    pOut   = apvts.getRawParameterValue (ParamIDs::output);
    pPower = apvts.getRawParameterValue (ParamIDs::power);
}

juce::AudioProcessorValueTreeState::ParameterLayout GoldOptoAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct = AudioParameterFloatAttributes().withLabel ("%");
    auto db  = AudioParameterFloatAttributes().withLabel ("dB");

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::peakReduction, 1 }, "Peak Reduction",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::gain, 1 }, "Gain",
                                                        NormalisableRange<float> (0.0f, 40.0f, 0.01f), 6.0f, db));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamIDs::limit, 1 }, "Limit", false,
                                                        AudioParameterBoolAttributes().withStringFromValueFunction (
                                                            [] (bool v, int) { return v ? String ("Limit") : String ("Compress"); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::hfEmphasis, 1 }, "HF Emphasis",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tube, 1 }, "Tube",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::output, 1 }, "Output",
                                                        NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, db));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamIDs::power, 1 }, "Power", true));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::meterMode, 1 }, "Meter",
                                                         StringArray { "Gain Reduction", "Output +10", "Output +4" }, 0));
    return { p.begin(), p.end() };
}

void GoldOptoAudioProcessor::prepareToPlay (double sampleRate, int)
{
    deadgold::GoldOptoDSP::Params prm;
    prm.peakReduction = pPeak->load();
    prm.gainDb        = pGain->load();
    prm.limit         = pLimit->load() > 0.5f;
    prm.mixPercent    = pMix->load();
    prm.hfEmphasis    = pHf->load();
    prm.tube          = pTube->load();
    prm.outputDb      = pOut->load();
    prm.power         = pPower->load() > 0.5f;
    dsp.setParams (prm);
    dsp.prepare (sampleRate);
    setLatencySamples (0);
}

bool GoldOptoAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GoldOptoAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    deadgold::GoldOptoDSP::Params prm;
    prm.peakReduction = pPeak->load();
    prm.gainDb        = pGain->load();
    prm.limit         = pLimit->load() > 0.5f;
    prm.mixPercent    = pMix->load();
    prm.hfEmphasis    = pHf->load();
    prm.tube          = pTube->load();
    prm.outputDb      = pOut->load();
    prm.power         = pPower->load() > 0.5f;
    dsp.setParams (prm);

    const int n = buffer.getNumSamples();
    if (numIn <= 0 || n <= 0)
        return;

    float* l = buffer.getWritePointer (0);
    float* r = (numIn > 1 && buffer.getNumChannels() > 1) ? buffer.getWritePointer (1) : nullptr;
    dsp.process (l, r, n);

    meterGrDb.store (dsp.getGainReductionDb());
    meterOutDb.store (dsp.getOutputRmsDb());
}

juce::AudioProcessorEditor* GoldOptoAudioProcessor::createEditor()
{
    return new GoldOptoAudioProcessorEditor (*this);
}

void GoldOptoAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GoldOptoAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoldOptoAudioProcessor();
}
