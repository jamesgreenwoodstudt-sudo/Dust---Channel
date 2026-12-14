#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    using Attr = juce::AudioParameterFloatAttributes;

    Attr withText (std::function<juce::String (float)> fn)
    {
        return Attr().withStringFromValueFunction ([fn] (float v, int) { return fn (v); });
    }

    juce::String db (float v)
    {
        if (std::abs (v) < 0.05f) return "0 dB";
        return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
    }

    float faderToGain (float faderDb)
    {
        // The fader's bottom stop is fully off, like a real long-throw fader
        return faderDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (faderDb);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout DustDeskProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;
    using ID = juce::ParameterID;
    using R = juce::NormalisableRange<float>;

    R freqRange (30.0f, 1200.0f, 1.0f);   freqRange.setSkewForCentre (190.0f);
    R qRange (0.35f, 10.0f, 0.01f);       qRange.setSkewForCentre (1.5f);
    R faderRange (-60.0f, 10.0f, 0.1f);   faderRange.setSkewForCentre (-10.0f);

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<F> (ID { "gain", 1 }, "Gain", R (-20.0f, 30.0f, 0.1f), 0.0f, withText (db)));
    layout.add (std::make_unique<B> (ID { "eqIn", 1 }, "EQ In", true));
    layout.add (std::make_unique<F> (ID { "hf", 1 }, "HF 12k",  R (-16.0f, 16.0f, 0.1f), 0.0f, withText (db)));
    layout.add (std::make_unique<F> (ID { "mf", 1 }, "MF 1k8",  R (-16.0f, 16.0f, 0.1f), 0.0f, withText (db)));
    layout.add (std::make_unique<F> (ID { "lf", 1 }, "LF 60",   R (-16.0f, 16.0f, 0.1f), 0.0f, withText (db)));

    layout.add (std::make_unique<B> (ID { "paraIn", 1 }, "Parametric In", false));
    layout.add (std::make_unique<F> (ID { "paraFreq", 1 }, "Para Freq", freqRange, 300.0f,
                                     withText ([] (float v) { return juce::String (juce::roundToInt (v)) + " Hz (x1)"; })));
    layout.add (std::make_unique<B> (ID { "paraX10", 1 }, "Para x10", false));
    layout.add (std::make_unique<F> (ID { "paraQ", 1 }, "Para Q", qRange, 1.0f,
                                     withText ([] (float v) { return "Q " + juce::String (v, 2); })));
    layout.add (std::make_unique<F> (ID { "paraAmount", 1 }, "Para Boost/Cut", R (-1.0f, 1.0f, 0.01f), 0.0f,
                                     withText ([] (float v) { return (v > 0.004f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + "% of range"; })));

    layout.add (std::make_unique<F> (ID { "fader", 1 }, "Fader", faderRange, 0.0f,
                                     withText ([] (float v) { return v <= -59.9f ? juce::String ("OFF") : db (v); })));
    layout.add (std::make_unique<F> (ID { "pan", 1 }, "Pan", R (-1.0f, 1.0f, 0.01f), 0.0f,
                                     withText ([] (float v)
                                     {
                                         const int p = juce::roundToInt (std::abs (v) * 100.0f);
                                         return p == 0 ? juce::String ("C") : juce::String (v < 0 ? "L " : "R ") + juce::String (p);
                                     })));
    layout.add (std::make_unique<B> (ID { "on", 1 }, "On", true));
    return layout;
}

DustDeskProcessor::DustDeskProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pGain       = apvts.getRawParameterValue ("gain");
    pEqIn       = apvts.getRawParameterValue ("eqIn");
    pHf         = apvts.getRawParameterValue ("hf");
    pMf         = apvts.getRawParameterValue ("mf");
    pLf         = apvts.getRawParameterValue ("lf");
    pParaIn     = apvts.getRawParameterValue ("paraIn");
    pParaFreq   = apvts.getRawParameterValue ("paraFreq");
    pParaX10    = apvts.getRawParameterValue ("paraX10");
    pParaQ      = apvts.getRawParameterValue ("paraQ");
    pParaAmount = apvts.getRawParameterValue ("paraAmount");
    pFader      = apvts.getRawParameterValue ("fader");
    pPan        = apvts.getRawParameterValue ("pan");
    pOn         = apvts.getRawParameterValue ("on");
}

bool DustDeskProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void DustDeskProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    numPrepared = juce::jlimit (1, 2, getTotalNumOutputChannels());

    // 2x oversampling keeps op-amp clipping free of digital aliasing
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) numPrepared, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    oversampler->reset();
    setLatencySamples (juce::roundToInt (oversampler->getLatencyInSamples()));

    const auto osRate = (float) sampleRate * 2.0f;
    for (auto& c : channels) c.prepare (osRate);

    faderGain.reset (osRate, 0.02);
    panPos.reset (osRate, 0.02);
    onGain.reset (osRate, 0.005);
    faderGain.setCurrentAndTargetValue (faderToGain (pFader->load()));
    panPos.setCurrentAndTargetValue (pPan->load());
    onGain.setCurrentAndTargetValue (pOn->load() > 0.5f ? 1.0f : 0.0f);
}

void DustDeskProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = juce::jmin (buffer.getNumChannels(), numPrepared);
    if (n == 0 || numOut == 0 || oversampler == nullptr) return;

    const bool monoIn = numIn == 1;
    if (monoIn && numOut == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // ---- Settings ----
    ds::Settings s;
    s.gainDb     = pGain->load();
    s.eqIn       = pEqIn->load() > 0.5f;
    s.hfDb       = pHf->load();
    s.mfDb       = pMf->load();
    s.lfDb       = pLf->load();
    s.paraIn     = pParaIn->load() > 0.5f;
    s.paraFreq   = pParaFreq->load() * (pParaX10->load() > 0.5f ? 10.0f : 1.0f);
    s.paraQ      = pParaQ->load();
    s.paraAmount = pParaAmount->load();
    for (auto& c : channels) c.update (s);

    // Fader feeds a +10 dB make-up amp; the fader scale already reads up to +10
    faderGain.setTargetValue (faderToGain (pFader->load()));
    panPos.setTargetValue (pPan->load());
    onGain.setTargetValue (pOn->load() > 0.5f ? 1.0f : 0.0f);
    const float noiseAmp = ds::noiseRms (s.gainDb, s.eqIn) * 1.7320508f;   // uniform noise with that RMS

    juce::dsp::AudioBlock<float> block (buffer);
    auto io = block.getSubsetChannelBlock (0, (size_t) numOut);
    auto up = oversampler->processSamplesUp (io);

    float* L = up.getChannelPointer (0);
    float* R = numOut > 1 ? up.getChannelPointer (1) : nullptr;
    bool warn = false;

    for (size_t i = 0; i < up.getNumSamples(); ++i)
    {
        const float fg = faderGain.getNextValue();
        const float pan = panPos.getNextValue();
        const float on = onGain.getNextValue();

        float l = channels[0].processPreFader (L[i] + (rng.nextFloat() * 2.0f - 1.0f) * noiseAmp, warn);
        l = ds::Channel::processPostFader (l, fg, warn);

        if (R == nullptr)
        {
            L[i] = l * on;
            continue;
        }

        float r = channels[1].processPreFader (R[i] + (rng.nextFloat() * 2.0f - 1.0f) * noiseAmp, warn);
        r = ds::Channel::processPostFader (r, fg, warn);

        float gl, gr;
        if (monoIn)
        {
            // Mono channel: constant-power pan like a console (-3 dB law),
            // scaled so the centre position stays at unity in a DAW
            const float theta = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            gl = std::cos (theta) * 1.41421356f;
            gr = std::sin (theta) * 1.41421356f;
        }
        else
        {
            // Stereo source: balance control
            gl = juce::jmin (1.0f, 1.0f - pan);
            gr = juce::jmin (1.0f, 1.0f + pan);
        }

        L[i] = l * gl * on;
        R[i] = r * gr * on;
    }

    oversampler->processSamplesDown (io);

    if (warn) clipFlag.store (true);
    meterL.store (juce::jmax (meterL.load(), buffer.getMagnitude (0, 0, n)));
    meterR.store (juce::jmax (meterR.load(), numOut > 1 ? buffer.getMagnitude (1, 0, n) : buffer.getMagnitude (0, 0, n)));
}

juce::AudioProcessorEditor* DustDeskProcessor::createEditor()
{
    return new DustDeskEditor (*this);
}

void DustDeskProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DustDeskProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DustDeskProcessor();
}
