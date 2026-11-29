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
    pAiOn     = apvts.getRawParameterValue (ParamIDs::aiOn);
    pAiAmount = apvts.getRawParameterValue (ParamIDs::aiAmount);
    for (int b = 0; b < 4; ++b) pBand[b]  = apvts.getRawParameterValue (ParamIDs::bandLevel[b]);
    for (int i = 0; i < 3; ++i) pXover[i] = apvts.getRawParameterValue (ParamIDs::xover[i]);
    pRiderOn     = apvts.getRawParameterValue (ParamIDs::riderOn);
    pRiderTarget = apvts.getRawParameterValue (ParamIDs::riderTarget);
    pRiderRange  = apvts.getRawParameterValue (ParamIDs::riderRange);
    pRiderSpeed  = apvts.getRawParameterValue (ParamIDs::riderSpeed);
}

deadgold::GoldOptoDSP::Params GoldOptoAudioProcessor::readParams() const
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

    prm.ai.on     = pAiOn->load() > 0.5f;
    prm.ai.amount = pAiAmount->load();
    for (int b = 0; b < 4; ++b) prm.ai.bandLevelDb[b] = pBand[b]->load();
    for (int i = 0; i < 3; ++i) prm.ai.xoverHz[i]     = pXover[i]->load();

    prm.rider.on       = pRiderOn->load() > 0.5f;
    prm.rider.targetDb = pRiderTarget->load();
    prm.rider.rangeDb  = pRiderRange->load();
    prm.rider.speed    = pRiderSpeed->load();
    return prm;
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

    // ---- AI Multiband ----
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamIDs::aiOn, 1 }, "AI Multiband", true));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::aiAmount, 1 }, "AI Amount",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pct));
    const char* bandNames[4] { "Low Level", "Low-Mid Level", "High-Mid Level", "High Level" };
    for (int b = 0; b < 4; ++b)
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::bandLevel[b], 1 }, bandNames[b],
                                                            NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, db));
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz");
    const char* xoverNames[3] { "Crossover Low", "Crossover Mid", "Crossover High" };
    const float xLo[3] { 40.0f, 300.0f, 2000.0f }, xHi[3] { 400.0f, 3000.0f, 12000.0f }, xDef[3] { 120.0f, 1000.0f, 5000.0f };
    for (int i = 0; i < 3; ++i)
    {
        NormalisableRange<float> r (xLo[i], xHi[i], 1.0f);
        r.setSkewForCentre (xDef[i]);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::xover[i], 1 }, xoverNames[i], r, xDef[i], hz));
    }

    // ---- Vocal Rider ----
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { ParamIDs::riderOn, 1 }, "Vocal Rider", true));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::riderTarget, 1 }, "Rider Target",
                                                        NormalisableRange<float> (-40.0f, -6.0f, 0.1f), -18.0f, db));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::riderRange, 1 }, "Rider Range",
                                                        NormalisableRange<float> (0.0f, 12.0f, 0.1f), 6.0f, db));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::riderSpeed, 1 }, "Rider Speed",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));
    return { p.begin(), p.end() };
}

void GoldOptoAudioProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.setParams (readParams());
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

    dsp.setParams (readParams());

    const int n = buffer.getNumSamples();
    if (numIn <= 0 || n <= 0)
        return;

    float* l = buffer.getWritePointer (0);
    float* r = (numIn > 1 && buffer.getNumChannels() > 1) ? buffer.getWritePointer (1) : nullptr;
    preFifo.push (l, r, n);
    dsp.process (l, r, n);
    postFifo.push (l, r, n);

    meterGrDb.store (dsp.getGainReductionDb());
    meterOutDb.store (dsp.getOutputRmsDb());

    const auto& rider = dsp.getRider();
    riderGainDb.store (rider.getRideDb());
    riderInputDb.store (rider.getInputDb());
    riderGated.store (rider.isGated());

    const auto& mb = dsp.getMultiband();
    aiLearning.store (mb.isLearning());
    for (int b = 0; b < 4; ++b)
    {
        const auto& m = mb.getMeter (b);
        bandGrDb[b].store (pAiOn->load() > 0.5f ? m.grDb : 0.0f);
        bandAiDb[b].store (pAiOn->load() > 0.5f ? m.aiGainDb : 0.0f);
        bandLevelDb[b].store (m.levelDb);
    }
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
