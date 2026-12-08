#include "PluginProcessor.h"

SwagBassProcessor::SwagBassProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout SwagBassProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<P> (juce::ParameterID { "bass", 1 }, "Bass Boost (dB)",
                                     R (0.0f, 18.0f, 0.1f), 6.0f));
    layout.add (std::make_unique<P> (juce::ParameterID { "freq", 1 }, "Bass Freq (Hz)",
                                     R (40.0f, 200.0f, 1.0f, 0.5f), 90.0f));
    layout.add (std::make_unique<P> (juce::ParameterID { "swag", 1 }, "Swag",
                                     R (0.0f, 1.0f, 0.001f), 0.4f));
    layout.add (std::make_unique<P> (juce::ParameterID { "out", 1 }, "Output (dB)",
                                     R (-18.0f, 6.0f, 0.1f), 0.0f));
    return layout;
}

void SwagBassProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    splitter.prepare (spec);
    splitter.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    splitter.reset();

    bassGain.reset (sampleRate, 0.03);
    outGain.reset  (sampleRate, 0.03);
    swagAmt.reset  (sampleRate, 0.03);
    bassGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("bass")->load()));
    outGain.setCurrentAndTargetValue  (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    swagAmt.setCurrentAndTargetValue  (apvts.getRawParameterValue ("swag")->load());
}

bool SwagBassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void SwagBassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    splitter.setCutoffFrequency (apvts.getRawParameterValue ("freq")->load());
    bassGain.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("bass")->load()));
    outGain.setTargetValue  (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    swagAmt.setTargetValue  (apvts.getRawParameterValue ("swag")->load());

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples  = buffer.getNumSamples();

    for (int i = 0; i < numSamples; ++i)
    {
        const float bg    = bassGain.getNextValue();
        const float og    = outGain.getNextValue();
        const float swag  = swagAmt.getNextValue();
        const float drive = 1.0f + swag * 6.0f;
        const float norm  = 1.0f / std::tanh (drive);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float in = buffer.getSample (ch, i);

            float low = 0.0f, high = 0.0f;
            splitter.processSample (ch, in, low, high);

            // Boost the lows, then saturate them for warm harmonics ("swag")
            const float boosted   = low * bg;
            const float saturated = std::tanh (boosted * drive) * norm;
            const float lowOut    = boosted + swag * (saturated - boosted);

            // Soft safety clip so big boosts don't hard-clip the master
            const float out = std::tanh ((lowOut + high) * og * 0.9f) / 0.9f;
            buffer.setSample (ch, i, out);
        }
    }
}

juce::AudioProcessorEditor* SwagBassProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void SwagBassProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SwagBassProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SwagBassProcessor();
}
