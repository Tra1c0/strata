#pragma once
#include "plugin/PluginProcessor.h"
#include "ui/Bindings.h"
#include "ui/Controls.h"

namespace strata
{
class EqualizerPanel;

class Page final : public juce::Component
{
public:
    Page (int index, StrataProcessor&, Bindings&);
    ~Page() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void refresh();
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void dial (int param, int x, int y, int diameter, int w, juce::String label = {});
    void stomp (FaceButton&, int param, int x, int y);
    void showCaptureMenu();
    void chooseImpulse (int slot);
    void paintFace (juce::Graphics&);
    void showCabView (int);
    juce::String noteText() const;
    void endMic();
    void updateFootswitches();

    int index;
    StrataProcessor& processor;
    Bindings& bindings;
    juce::Image surface;
    PowerSwitch power;
    juce::ComboBox selector, targetSelector;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<EqualizerPanel> equalizer;
    FaceButton solo { "DI SOLO" }, gate { "Gate" }, boost { "Drive" }, useCab { "USE CAB" }, captureMenu { "LOAD CAPTURE" };
    struct CabSlotControls
    {
        FaceButton on { "SLOT ON" }, phase { "PHASE NORMAL" }, load { "LOAD IR" }, remove { "REMOVE" };
    };
    CabSlotControls cabSlots[2];
    FaceButton viewButtons[3] { FaceButton ("MIC"), FaceButton ("A"), FaceButton ("B") };
    juce::ComboBox sourceB;
    int cabView = 0;
    FaceButton checkInput { "SET INPUT" };
    double checkExpires = 0;
    float proposedTrim = 0;
    int checkChannel = 0, checkProgram = 0;
    bool measuring = false, canApply = false;
    FaceButton cabGeneration { "G2 CAB" };
    FaceButton generation { "GEN 2" };
    FaceButton compOn { "Compressor" }, gateKey { "KEY GUITAR" };
    FaceButton effects[4] { FaceButton ("Doubler"), FaceButton ("Chorus"), FaceButton ("Delay"), FaceButton ("Reverb") };
    std::array<float, 4> savedMix { 40.f, 30.f, 25.f, 20.f };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastNote;
    int lastTarget = -1, lastModel = -1, cacheWidth = 0;
    bool lastCabGen = false, lastGen = false;
    bool enabledStage = true;
    FaceButton models[3] { FaceButton ("OBSIDIAN"), FaceButton ("COPPER"), FaceButton ("GLASS") };
    float meterDb = -40;
    float micValue = -1, micStart = 0;
    juce::RangedAudioParameter* draggingMic = nullptr;
};
} // namespace strata
