#pragma once

// The single place for the editor's colours, type and fixed measures.
// Values come from the 0.2 prototype's interface (editor.cpp) so the look stays the same.

#include <juce_gui_basics/juce_gui_basics.h>

namespace strata::theme
{
// Base canvas; the editor scales this as a whole.
inline constexpr int width = 1120;
inline constexpr int height = 686;

// Bars and regions (y positions and sizes on the base canvas)
inline constexpr int headerHeight = 76;
inline constexpr int tabsTop = 76;
inline constexpr int tabsHeight = 69;
inline constexpr int stageTop = 145;
inline constexpr int stageWidth = 463;
inline constexpr int footerTop = 607;

// Palette
inline const juce::Colour ink { 0xff101215 };        // window, header, footer
inline const juce::Colour coal { 0xff181b1f };       // neutral control face
inline const juce::Colour pale { 0xffeeeae3 };       // primary text, pointers
inline const juce::Colour dim { 0xffa7abaf };        // secondary text, values
inline const juce::Colour ember { 0xffff7943 };      // accent, active state
inline const juce::Colour emberHot { 0xffffab7e };   // accent under the pointer
inline const juce::Colour line { 0xff35383c };       // dividers, outlines
inline const juce::Colour live { 0xff82d0ac };       // audio running, tuner in tune
inline const juce::Colour clip { 0xffff443d };       // meter above -0.35 dBFS

inline const juce::Colour tabRow { 0xff16191c };
inline const juce::Colour tabActiveTop { 0xff33231e };
inline const juce::Colour tabActiveBottom { 0xff211d1c };
inline const juce::Colour tabHover { 0xff22262b };
inline const juce::Colour tabOff { 0xff888d91 };
inline const juce::Colour tabArrow { 0xff64686c };

inline const juce::Colour stageShadeTop { 0xff212429 };
inline const juce::Colour stageShadeBottom { 0xff101113 };
inline const juce::Colour fieldLine { 0xffa9a098 };
inline const juce::Colour fieldAccent { 0xffff8351 };
inline const juce::Colour panelTop { 0xff202328 };
inline const juce::Colour panelBottom { 0xff17191c };

inline const juce::Colour buttonFace { 0xff1d2024 };
inline const juce::Colour buttonFaceHot { 0xff303439 };
inline const juce::Colour buttonFaceOn { 0xff3e261e };
inline const juce::Colour buttonEdge { 0xff3d4146 };
inline const juce::Colour buttonEdgeHot { 0xff67696b };
inline const juce::Colour buttonEdgeOn { 0xffad5834 };
inline const juce::Colour powerFaceOn { 0xff40271f };
inline const juce::Colour powerEdgeOn { 0xff955335 };

inline const juce::Colour selectorFace { 0xff1c1e22 };
inline const juce::Colour selectorEdge { 0xff474a4e };
inline const juce::Colour presetFace { 0xff191c20 };
inline const juce::Colour presetEdge { 0xff373b40 };

inline const juce::Colour knobTickMinor { 0xff57595b };
inline const juce::Colour knobTickMajor { 0xff868788 };
inline const juce::Colour knobTrack { 0xff404349 };
inline const juce::Colour knobFace { 0xff181a1c };
inline const juce::Colour knobRimLight { 0xff797d80 };
inline const juce::Colour knobRimDark { 0xff111215 };
inline const juce::Colour knobCapLight { 0xff53575a };
inline const juce::Colour knobCapDark { 0xff17191b };
inline const juce::Colour knobTopLight { 0xff303337 };
inline const juce::Colour knobTopDark { 0xff191b1e };
inline const juce::Colour knobShadowFar = juce::Colours::black.withAlpha (72 / 255.0f);
inline const juce::Colour knobShadowNear = juce::Colours::black.withAlpha (138 / 255.0f);
inline const juce::Colour knobKnurl { 0xff494c50 };
inline const juce::Colour sliderTrack { 0xff494c50 };
inline const juce::Colour meterTrack { 0xff313438 };
inline const juce::Colour faderSlot { 0xff0d0e10 };
inline const juce::Colour faderSlotEdge { 0xff35373a };
inline const juce::Colour faderCap { 0xff36393d };
inline const juce::Colour faderCapEdge { 0xff707273 };
inline const juce::Colour faderCentre { 0xff8e9092 };

// Type: Segoe UI, sizes in pixels of the base canvas (em size, as in the prototype).
inline juce::Font font (float px, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", px, bold ? juce::Font::bold : juce::Font::plain).withPointHeight (px));
}

inline constexpr float titleSize = 32;    // stage title
inline constexpr float tabSize = 15;      // section tabs
inline constexpr float captionSize = 15;  // knob name
inline constexpr float valueSize = 13;    // knob value
inline constexpr float categorySize = 11; // label above a selector
inline constexpr float selectorSize = 16; // selector text
inline constexpr float buttonSize = 12;   // button labels
inline constexpr float noteSize = 14;     // descriptive line under the controls
inline constexpr float noteLargeSize = 15; // descriptive line on FX2 and AMP
inline constexpr float logoSize = 24;     // "S T R A T A"
inline constexpr float presetSize = 15;   // program name
inline constexpr float labelSize = 12;    // small bold labels: program number, INPUT/OUTPUT, fader bands
inline constexpr float readoutSize = 13;  // bold readouts: trim values, mix caption
inline constexpr float mixValueSize = 14; // mix slider value
inline constexpr float tunerSize = 17;    // tuner note read-out
inline constexpr float menuSize = 15;     // popup menu items
} // namespace strata::theme
