#include "ui/Footer.h"

#include "ui/Theme.h"

namespace strata
{
namespace
{
constexpr int meterWidth = 286;
constexpr int meterY = 48; // 655 on the canvas
constexpr float tunerCentre = 560.0f;

float meterFraction (float peak)
{
    return std::clamp (1.0f + std::log10 (std::max (0.000001f, peak)) / 3.0f, 0.0f, 1.0f);
}
} // namespace

Footer::Footer (StrataProcessor& p, Bindings& bindings_)
    : processor (p), bindings (bindings_), input (bindings_, Input, true), output (bindings_, Output, true)
{
    addAndMakeVisible (input);
    addAndMakeVisible (output);
    input.placeAt ({ 56, 40 });
    output.placeAt ({ 1063, 40 });

    a.setTooltip ("Compare slot A");
    b.setTooltip ("Compare slot B");
    copy.setTooltip ("Copy the active slot to the other one");
    a.onClick = [this] { processor.selectSlot (0); updateCompareButtons(); };
    b.onClick = [this] { processor.selectSlot (1); updateCompareButtons(); };
    copy.onClick = [this] { processor.copyToOtherSlot(); };
    for (auto* button : { &a, &b, &copy })
        addAndMakeVisible (*button);
    // The standalone app adds DEMO to the group, so the group moves left to keep it centred.
    const bool standalone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    const int shift = standalone ? -32 : 0;
    a.setBounds (451 + shift, 21, 48, 37);
    b.setBounds (504 + shift, 21, 48, 37);
    copy.setBounds (563 + shift, 21, 102, 37);

    if (standalone)
    {
        demo.setClickingTogglesState (true);
        demo.setTooltip ("Play the built-in demo riff instead of the guitar input");
        demo.onClick = [this] { processor.setDemoLoop (demo.getToggleState()); };
        demo.setToggleState (p.demoLoop(), juce::dontSendNotification);
        addAndMakeVisible (demo);
        demo.setBounds (674 + shift, 21, 64, 37);
    }
    updateCompareButtons();
}

void Footer::updateCompareButtons()
{
    const int slot = processor.activeSlot();
    a.setToggleState (slot == 0, juce::dontSendNotification);
    b.setToggleState (slot == 1, juce::dontSendNotification);
    copy.setButtonText (slot == 0 ? "COPY A > B" : "COPY B > A");
}

void Footer::setTunerVisible (bool shown)
{
    tunerShown = shown;
    for (auto* button : { &a, &b, &copy })
        button->setVisible (! shown);
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        demo.setVisible (! shown);
    note.clear();
    repaint();
}

void Footer::refresh()
{
    const float in = processor.inputPeak(), out = processor.outputPeak();
    if (in != meterIn || out != meterOut)
    {
        meterIn = in;
        meterOut = out;
        repaint (98, meterY, meterWidth, 6);
        repaint (739, meterY, meterWidth, 6);
    }
    if (tunerShown)
    {
        const float hz = processor.tuner().frequency();
        juce::String text;
        if (hz > 25 && hz < 1320)
        {
            const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
            const int nearest = (int) std::round (midi);
            cents = (int) std::round (100.0f * (midi - (float) nearest));
            static constexpr const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            text = juce::String (names[nearest % 12]) + juce::String (nearest / 12 - 1) + "     "
                   + juce::String (hz, 1) + " Hz     " + (cents >= 0 ? "+" : "") + juce::String (cents) + " ct";
        }
        if (text != note)
        {
            note = text;
            repaint (418, 0, 283, getHeight());
        }
    }
    updateCompareButtons();
    const float inTrim = bindings.value (Input), outTrim = bindings.value (Output);
    if (inTrim != lastInput || outTrim != lastOutput)
    {
        lastInput = inTrim;
        lastOutput = outTrim;
        repaint (98 + 182, 17, 104, 20);
        repaint (739 + 182, 17, 104, 20);
    }
}

void Footer::paint (juce::Graphics& g)
{
    g.fillAll (theme::ink);
    g.setColour (theme::line);
    g.drawLine (0, 0.5f, (float) getWidth(), 0.5f, 1.0f);

    for (int i = 0; i < 2; ++i)
    {
        const int param = i ? Output : Input;
        const int x = i ? 739 : 98;
        g.setFont (theme::font (theme::labelSize, true));
        g.setColour (theme::dim);
        g.drawText (i ? "OUTPUT" : "INPUT", x, 17, 100, 20, juce::Justification::centredLeft);
        g.setFont (theme::font (theme::readoutSize, true));
        g.setColour (theme::pale);
        g.drawText (format (param, bindings.value (param)), x + 182, 17, 104, 20, juce::Justification::centredRight);

        const float level = i ? meterOut : meterIn;
        g.setColour (theme::meterTrack);
        g.fillRect (x, meterY, meterWidth, 6);
        g.setColour (level > 0.96f ? theme::clip : theme::ember);
        g.fillRect ((float) x, (float) meterY, meterWidth * meterFraction (level), 6.0f);
        g.setColour (theme::ink);
        for (int k = 1; k < 36; ++k)
            g.fillRect ((float) x + (float) k * meterWidth / 36.0f, (float) meterY, 1.3f, 6.0f);
    }

    if (tunerShown)
    {
        g.setFont (theme::font (theme::tunerSize, true));
        g.setColour (theme::pale);
        g.drawText (note.isEmpty() ? "Play a single string" : note, 418, 38 - 14, 283, 28, juce::Justification::centred);
        g.setColour (theme::sliderTrack);
        g.drawLine (442, 55, 678, 55, 2.0f);
        g.setColour (theme::dim);
        g.drawLine (tunerCentre, 48, tunerCentre, 62, 1.3f);
        if (note.isNotEmpty())
        {
            g.setColour (std::abs (cents) < 4 ? theme::live : theme::ember);
            g.fillEllipse (tunerCentre + 2.36f * (float) cents - 4, 51, 8, 8);
        }
    }
}
} // namespace strata
