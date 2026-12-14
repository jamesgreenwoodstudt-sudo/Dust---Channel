#pragma once

#include "PluginProcessor.h"

// Console knobs with coloured caps, a long-throw fader and lit push switches
class DeskLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    int getSliderThumbRadius (juce::Slider&) override { return 16; }

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class DustDeskEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DustDeskEditor (DustDeskProcessor&);
    ~DustDeskEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void renderBackground();
    void drawMeters (juce::Graphics&) const;
    void drawReadout (juce::Graphics&) const;

    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Switch
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    DustDeskProcessor& proc;
    DeskLookAndFeel deskLnf;
    std::array<Knob, 8> knobs;     // gain, hf, mf, lf, pan, paraFreq, paraQ, paraAmount
    std::array<Switch, 4> switches; // eqIn, on, paraIn, paraX10
    Knob fader;

    juce::Image background;
    juce::Rectangle<int> meterArea, readoutArea, clipArea;

    float levelL = 0.0f, levelR = 0.0f;
    int clipHold = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DustDeskEditor)
};
