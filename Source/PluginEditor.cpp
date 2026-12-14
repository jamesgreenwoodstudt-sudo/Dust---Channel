#include "PluginEditor.h"

namespace
{
    namespace Col
    {
        const juce::Colour panel    { 0xff3b3f44 };
        const juce::Colour inset    { 0xff2f3236 };
        const juce::Colour print    { 0xffecebe6 };
        const juce::Colour printDim { 0xffa7aaa9 };
        const juce::Colour stripe   { 0xffc8402f };
        const juce::Colour ledGreen { 0xff52e05a };
        const juce::Colour ledAmber { 0xffffb03a };
        const juce::Colour ledRed   { 0xffff3b2f };
        const juce::Colour ledYellow{ 0xffffe066 };
    }

    // Knob cap colours, in the usual console colour code
    struct KnobInfo { const char* paramId; juce::uint32 cap; };
    const std::array<KnobInfo, 8> knobInfo {{
        { "gain",       0xff8a8d91 },
        { "hf",         0xffc8402f },
        { "mf",         0xff3f9a4a },
        { "lf",         0xff2f6fb8 },
        { "pan",        0xffd9d7d0 },
        { "paraFreq",   0xffd98a2b },
        { "paraQ",      0xffd98a2b },
        { "paraAmount", 0xffd98a2b },
    }};

    struct SwitchInfo { const char* paramId; const char* text; juce::uint32 lit; };
    const std::array<SwitchInfo, 4> switchInfo {{
        { "eqIn",    "EQ IN", 0xff52e05a },
        { "on",      "ON",    0xffffe066 },
        { "paraIn",  "EQ IN", 0xff52e05a },
        { "paraX10", "x10",   0xffffb03a },
    }};

    // Fixed layout (440 x 640)
    const juce::Rectangle<int> knobBounds[8] = {
        { 48, 82, 72, 72 },    // gain
        { 52, 220, 64, 64 },   // hf
        { 52, 314, 64, 64 },   // mf
        { 52, 408, 64, 64 },   // lf
        { 54, 506, 60, 60 },   // pan
        { 276, 122, 60, 60 },  // para freq
        { 354, 122, 60, 60 },  // para q
        { 312, 214, 66, 66 },  // para boost/cut
    };
    const juce::Rectangle<int> switchBounds[4] = {
        { 44, 180, 80, 24 },   // eq in
        { 174, 80, 70, 24 },   // on
        { 278, 80, 82, 24 },   // para in
        { 368, 80, 46, 24 },   // x10
    };
    const juce::Rectangle<int> faderBounds { 184, 156, 50, 450 };

    juce::Font font (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    // 16-LED bargraph in VU, where 0 VU = +4 dBu = -18 dBFS
    const float meterSteps[16] = { -20, -15, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3, 5, 7, 10, 15 };
}

//==============================================================================
void DeskLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto cap = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("cap", (juce::int64) 0xff8a8d91));

    // Silkscreened scale
    g.setColour (Col::print.withAlpha (0.8f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const bool major = i == 0 || i == 5 || i == 10;
        g.drawLine ({ centre.getPointOnCircumference (radius - 0.5f, a),
                      centre.getPointOnCircumference (radius - (major ? 5.0f : 3.0f), a) }, major ? 1.4f : 1.0f);
    }

    // Black skirt
    const float kr = radius - 7.0f;
    const auto skirt = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (skirt.translated (0.0f, 2.0f));
    g.setColour (juce::Colour (0xff141516));
    g.fillEllipse (skirt);

    // Coloured cap
    const auto capRect = skirt.reduced (kr * 0.3f);
    g.setGradientFill (juce::ColourGradient (cap.brighter (0.35f), capRect.getX(), capRect.getY(),
                                             cap.darker (0.35f), capRect.getRight(), capRect.getBottom(), false));
    g.fillEllipse (capRect);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawEllipse (capRect, 0.8f);

    // White pointer across the skirt
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.1f, -kr + 1.0f, 2.2f, kr * 0.5f, 1.0f);
    g.setColour (Col::print);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void DeskLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();

    // Slot
    const auto slot = juce::Rectangle<float> (4.0f, area.getHeight() + 20.0f).withCentre (area.getCentre());
    g.setColour (juce::Colour (0xff0b0c0d));
    g.fillRoundedRectangle (slot, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (slot.expanded (1.0f), 2.5f, 0.8f);

    // Fader cap
    const auto capRect = juce::Rectangle<float> (area.getWidth() - 4.0f, 30.0f).withCentre ({ area.getCentreX(), sliderPos });
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (capRect.translated (0.0f, 3.0f), 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4c4f), capRect.getX(), capRect.getY(),
                                             juce::Colour (0xff1c1d1f), capRect.getX(), capRect.getBottom(), false));
    g.fillRoundedRectangle (capRect, 3.0f);
    for (int i = 1; i <= 3; ++i)   // grip ridges
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawHorizontalLine ((int) (capRect.getY() + 4.0f * (float) i), capRect.getX() + 3.0f, capRect.getRight() - 3.0f);
        g.drawHorizontalLine ((int) (capRect.getBottom() - 4.0f * (float) i), capRect.getX() + 3.0f, capRect.getRight() - 3.0f);
    }
    g.setColour (Col::print);
    g.fillRect (capRect.withSizeKeepingCentre (capRect.getWidth() - 6.0f, 2.0f));
}

void DeskLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool down)
{
    auto b = button.getLocalBounds().toFloat().reduced (1.0f);
    if (down) b = b.translated (0.0f, 1.0f);
    const bool on = button.getToggleState();
    const auto lit = juce::Colour ((juce::uint32) (juce::int64) button.getProperties().getWithDefault ("lit", (juce::int64) 0xff52e05a));

    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (b.expanded (1.0f), 3.5f);

    if (on)
    {
        g.setColour (lit.withAlpha (0.25f));
        g.fillRoundedRectangle (b.expanded (3.0f), 5.0f);
        g.setGradientFill (juce::ColourGradient (lit.brighter (0.25f), b.getX(), b.getY(), lit.darker (0.25f), b.getX(), b.getBottom(), false));
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (highlighted ? 0xff5a5d61 : 0xff4b4e52), b.getX(), b.getY(),
                                                 juce::Colour (0xff2b2d30), b.getX(), b.getBottom(), false));
    }
    g.fillRoundedRectangle (b, 3.0f);

    g.setColour (on ? juce::Colour (0xff1a1a1a) : Col::print);
    g.setFont (font (11.0f));
    g.drawText (button.getButtonText(), b, juce::Justification::centred);
}

//==============================================================================
DustDeskEditor::DustDeskEditor (DustDeskProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& s = knobs[i].slider;
        s.setLookAndFeel (&deskLnf);
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.getProperties().set ("cap", (juce::int64) knobInfo[i].cap);
        addAndMakeVisible (s);
        knobs[i].attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, knobInfo[i].paramId, s);
        if (auto* param = proc.apvts.getParameter (knobInfo[i].paramId))
            s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        s.onValueChange = [this] { repaint (readoutArea); };
    }

    for (size_t i = 0; i < switches.size(); ++i)
    {
        auto& b = switches[i].button;
        b.setButtonText (switchInfo[i].text);
        b.setLookAndFeel (&deskLnf);
        b.getProperties().set ("lit", (juce::int64) switchInfo[i].lit);
        addAndMakeVisible (b);
        switches[i].attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, switchInfo[i].paramId, b);
        b.onClick = [this] { repaint (readoutArea); };
    }

    auto& f = fader.slider;
    f.setLookAndFeel (&deskLnf);
    f.setSliderStyle (juce::Slider::LinearVertical);
    f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    f.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (f);
    fader.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "fader", f);
    f.setDoubleClickReturnValue (true, 0.0);

    setSize (440, 640);
    startTimerHz (30);
}

DustDeskEditor::~DustDeskEditor()
{
    stopTimer();
    for (auto& k : knobs) k.slider.setLookAndFeel (nullptr);
    for (auto& s : switches) s.button.setLookAndFeel (nullptr);
    fader.slider.setLookAndFeel (nullptr);
}

void DustDeskEditor::resized()
{
    for (size_t i = 0; i < knobs.size(); ++i) knobs[i].slider.setBounds (knobBounds[i]);
    for (size_t i = 0; i < switches.size(); ++i) switches[i].button.setBounds (switchBounds[i]);
    fader.slider.setBounds (faderBounds);

    readoutArea = { 276, 302, 138, 70 };
    meterArea   = { 264, 410, 162, 216 };
    clipArea    = { 189, 114, 40, 34 };
    renderBackground();
}

//==============================================================================
void DustDeskEditor::renderBackground()
{
    const int w = getWidth(), h = getHeight();
    background = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (background);

    g.fillAll (Col::panel);
    juce::Random speckle (93);
    for (int i = 0; i < 2500; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (speckle.nextFloat() * 0.03f));
        g.fillRect ((float) speckle.nextInt (w), (float) speckle.nextInt (h), 1.0f, 1.0f);
    }

    // Header
    g.setColour (Col::print);
    g.setFont (font (24.0f).withExtraKerningFactor (0.12f));
    g.drawText ("DUST DESK", 16, 12, 220, 30, juce::Justification::centredLeft);
    g.setColour (Col::printDim);
    g.setFont (font (10.0f).withExtraKerningFactor (0.2f));
    g.drawText ("DS-93  CHANNEL STRIP", 16, 40, 220, 14, juce::Justification::centredLeft);
    g.drawText ("GREENWOOD", w - 140, 18, 124, 14, juce::Justification::centredRight);
    g.setColour (Col::stripe);
    g.fillRect (16, 58, w - 32, 2);

    // Section insets with silkscreened titles
    struct Section { juce::Rectangle<int> r; const char* title; };
    const Section sections[] = {
        { { 14, 66, 140, 562 },  "INPUT / EQ" },
        { { 164, 66, 90, 562 },  "CHANNEL" },
        { { 264, 66, 162, 334 }, "OUTPUT PARAMETRIC" },
        { { 264, 410, 162, 218 }, "METER" },
    };
    for (const auto& s : sections)
    {
        g.setColour (Col::inset);
        g.fillRoundedRectangle (s.r.toFloat(), 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (s.r.toFloat(), 5.0f, 1.0f);
        g.setColour (Col::printDim);
        g.setFont (font (8.5f).withExtraKerningFactor (0.2f));
        g.drawText (s.title, s.r.getX(), s.r.getBottom() - 16, s.r.getWidth(), 12, juce::Justification::centred);
    }

    // Knob labels
    auto label = [&g] (const char* text, int cx, int y, juce::Colour c = Col::print, float size = 10.5f)
    {
        g.setColour (c);
        g.setFont (font (size).withExtraKerningFactor (0.12f));
        g.drawText (text, cx - 60, y, 120, 14, juce::Justification::centred);
    };
    label ("GAIN", 84, 156);
    label ("-20", 38, 144, Col::printDim, 8.5f);
    label ("+30", 130, 144, Col::printDim, 8.5f);
    label ("HF  12k", 84, 286);
    label ("MF  1k8", 84, 380);
    label ("LF  60", 84, 474);
    label ("PAN", 84, 568);
    label ("L", 44, 556, Col::printDim, 8.5f);
    label ("R", 124, 556, Col::printDim, 8.5f);
    for (int y : { 286, 380, 474 })
    {
        label ("-16", 36, y - 14, Col::printDim, 8.5f);
        label ("+16", 132, y - 14, Col::printDim, 8.5f);
    }
    label ("FREQ", 306, 186);
    label ("Q", 384, 186);
    label ("BOOST / CUT", 345, 284);
    label ("CLIP", 209, 136, Col::printDim, 8.5f);

    // Fader scale, matching the fader's taper
    if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter ("fader")))
    {
        const auto& range = param->getNormalisableRange();
        const float top = (float) faderBounds.getY() + 16.0f;
        const float len = (float) faderBounds.getHeight() - 32.0f;
        g.setFont (font (8.5f));
        for (float v : { 10.0f, 5.0f, 0.0f, -5.0f, -10.0f, -20.0f, -30.0f, -40.0f, -60.0f })
        {
            const float yy = top + (1.0f - range.convertTo0to1 (v)) * len;
            g.setColour (v == 0.0f ? Col::print : Col::printDim);
            g.drawHorizontalLine ((int) yy, 236.0f, 248.0f);
            g.drawHorizontalLine ((int) yy, 170.0f, 182.0f);
            const juce::String t = v <= -59.0f ? "OFF" : (v > 0 ? "+" : "") + juce::String ((int) v);
            g.drawText (t, 236, (int) yy - 13, 18, 11, juce::Justification::centred);
        }
    }

    // Recessed readout window
    g.setColour (juce::Colour (0xff111214));
    g.fillRoundedRectangle (readoutArea.toFloat(), 3.0f);
}

//==============================================================================
void DustDeskEditor::drawReadout (juce::Graphics& g) const
{
    auto get = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool x10 = get ("paraX10") > 0.5f;
    const bool in = get ("paraIn") > 0.5f;
    const float freq = get ("paraFreq") * (x10 ? 10.0f : 1.0f);
    const float q = get ("paraQ");
    const float range = ds::paraRangeDb (q);
    const float now = get ("paraAmount") * range;

    const juce::String f = freq >= 1000.0f ? juce::String (freq / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (freq)) + " Hz";
    auto r = readoutArea.reduced (8, 6);
    g.setColour (in ? Col::ledGreen : Col::ledGreen.withAlpha (0.35f));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold)));
    g.drawText (f + "  Q" + juce::String (q, 2), r.removeFromTop (20), juce::Justification::centredLeft);
    g.drawText ("RANGE +/-" + juce::String (range, 1), r.removeFromTop (20), juce::Justification::centredLeft);
    g.drawText ("NOW " + juce::String (now > 0.05f ? "+" : "") + juce::String (now, 1) + " dB", r.removeFromTop (20),
                juce::Justification::centredLeft);
}

void DustDeskEditor::drawMeters (juce::Graphics& g) const
{
    const float levels[2] = { levelL, levelR };
    const int xs[2] = { 330, 370 };
    const float top = 424.0f, ledH = 8.0f, gap = 2.5f;

    g.setFont (font (8.5f));
    for (int i = 0; i < 16; ++i)
    {
        const float yy = top + (float) (15 - i) * (ledH + gap);
        const float vu = meterSteps[i];
        g.setColour (Col::printDim);
        g.drawText ((vu > 0 ? "+" : "") + juce::String ((int) vu), 280, (int) yy - 1, 40, 11, juce::Justification::centredRight);
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        const float vuNow = juce::Decibels::gainToDecibels (levels[ch], -100.0f) + 18.0f;
        for (int i = 0; i < 16; ++i)
        {
            const float yy = top + (float) (15 - i) * (ledH + gap);
            const auto c = meterSteps[i] < 0.5f ? Col::ledGreen : (meterSteps[i] < 7.5f ? Col::ledAmber : Col::ledRed);
            const auto led = juce::Rectangle<float> ((float) xs[ch], yy, 26.0f, ledH);
            const bool lit = vuNow >= meterSteps[i];
            if (lit)
            {
                g.setColour (c.withAlpha (0.3f));
                g.fillRoundedRectangle (led.expanded (2.0f), 2.0f);
            }
            g.setColour (lit ? c : c.withMultipliedBrightness (0.2f));
            g.fillRoundedRectangle (led, 1.5f);
        }
        g.setColour (Col::print);
        g.drawText (ch == 0 ? "L" : "R", xs[ch], 594, 26, 10, juce::Justification::centred);
    }
}

void DustDeskEditor::paint (juce::Graphics& g)
{
    if (background.isValid())
        g.drawImageAt (background, 0, 0);

    // Clip LED
    const auto led = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ 209.0f, 124.0f });
    if (clipHold > 0)
    {
        g.setColour (Col::ledRed.withAlpha (0.35f));
        g.fillEllipse (led.expanded (4.0f));
    }
    g.setColour (clipHold > 0 ? Col::ledRed : juce::Colour (0xff4a1612));
    g.fillEllipse (led);

    drawReadout (g);
    drawMeters (g);
}

void DustDeskEditor::timerCallback()
{
    levelL = juce::jmax (proc.meterL.exchange (0.0f), levelL * 0.85f);
    levelR = juce::jmax (proc.meterR.exchange (0.0f), levelR * 0.85f);
    if (proc.clipFlag.exchange (false)) clipHold = 9;   // ~300 ms
    else if (clipHold > 0) --clipHold;

    repaint (meterArea);
    repaint (clipArea);
}
