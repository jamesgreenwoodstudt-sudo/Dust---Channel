#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "StripEngine.h"

// Dust Desk DS-93: an early-90s British console channel strip
class DustDeskProcessor : public juce::AudioProcessor
{
public:
    DustDeskProcessor();
    ~DustDeskProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // For the editor: output peaks and the clip LED (each read and reset by the editor)
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f };
    std::atomic<bool> clipFlag { false };

private:
    std::atomic<float>* pGain = nullptr;
    std::atomic<float>* pEqIn = nullptr;
    std::atomic<float>* pHf = nullptr;
    std::atomic<float>* pMf = nullptr;
    std::atomic<float>* pLf = nullptr;
    std::atomic<float>* pParaIn = nullptr;
    std::atomic<float>* pParaFreq = nullptr;
    std::atomic<float>* pParaX10 = nullptr;
    std::atomic<float>* pParaQ = nullptr;
    std::atomic<float>* pParaAmount = nullptr;
    std::atomic<float>* pFader = nullptr;
    std::atomic<float>* pPan = nullptr;
    std::atomic<float>* pOn = nullptr;

    std::array<ds::Channel, 2> channels;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::SmoothedValue<float> faderGain, panPos, onGain;
    juce::Random rng;
    int numPrepared = 2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DustDeskProcessor)
};
