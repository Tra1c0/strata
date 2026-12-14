#include "ui/Footer.h"

#include "ui/Theme.h"
#include "ui/Tooltips.h"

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

    // Which interface input carries the guitar; a setting of the project, not of the sound.
    inputChannel.addItem ("IN 1", 1);
    inputChannel.addItem ("IN 2", 2);
    inputChannel.setTitle ("Guitar input");
    inputChannel.setComponentID ("inputChannel");
    inputChannel.getProperties().set ("compact", true);
    inputChannel.setTooltip ("Interface input with the guitar. It feeds both channels up to the cab.");
    inputChannel.setSelectedId (p.inputChannel() + 1, juce::dontSendNotification);
    inputChannel.onChange = [this] { processor.setInputChannel (inputChannel.getSelectedId() - 1); };
    inputChannel.setBounds (150, 15, 64, 24);
    addAndMakeVisible (inputChannel);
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

    for (int k = 0; k <= defs[Transpose].steps; ++k)
        transpose.addItem (option (Transpose, k), k + 1);
    transpose.setTitle ("Transpose");
    transpose.getProperties().set ("compact", true);
    transpose.setTooltip (tooltipFor (Transpose));
    bindings.combo (Transpose, transpose);
    addAndMakeVisible (transpose);

    // The group sits between the meters (384 ... 739); the standalone app adds DEMO to it.
    const bool standalone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    int x = standalone ? 393 : 425;
    auto place = [&x] (juce::Component& c, int width, int gap = 8)
    {
        c.setBounds (x, 21, width, 37);
        x += width + gap;
    };
    place (a, 44, 5);
    place (b, 44);
    place (copy, standalone ? 92 : 102);
    if (standalone)
    {
        demo.setClickingTogglesState (true);
        demo.setTooltip ("Play the built-in demo riff instead of the guitar input");
        demo.onClick = [this] { processor.setDemoLoop (demo.getToggleState()); };
        demo.setToggleState (p.demoLoop(), juce::dontSendNotification);
        addAndMakeVisible (demo);
        place (demo, 58);
    }
    place (transpose, 70);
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
    note.clear();
    updateGroupVisibility();
}

void Footer::updateGroupVisibility()
{
    // The tuner read-out and the MIDI learn prompt take the place of the group.
    const bool group = ! tunerShown && learning < 0;
    for (auto* button : { &a, &b, &copy })
        button->setVisible (group);
    transpose.setVisible (group);
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        demo.setVisible (group);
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
    if (const int target = processor.midiLearnTarget(); target != learning)
    {
        learning = target;
        updateGroupVisibility();
    }
    updateCompareButtons();
    if (inputChannel.getSelectedId() != processor.inputChannel() + 1)
        inputChannel.setSelectedId (processor.inputChannel() + 1, juce::dontSendNotification);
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

    if (learning >= 0 && ! tunerShown)
    {
        g.setFont (theme::font (theme::labelSize, true));
        g.setColour (theme::ember);
        g.drawText ("MIDI LEARN", 400, 14, 320, 20, juce::Justification::centred);
        g.setFont (theme::font (theme::noteSize));
        g.setColour (theme::pale);
        g.drawText (juce::String ("Move a controller for ") + defs[(size_t) learning].name, 400, 36, 320, 24,
                    juce::Justification::centred, true);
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
