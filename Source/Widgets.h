// Gold Opto — Dead Gold Plugins. Shared widgets (definitions in PluginEditor.cpp).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// =============================================================================
//  Dead Gold look: vintage rack faceplate (gold-plated brushed metal, brass ears,
//  black bakelite knobs with printed scales, bat-handle toggles, VU in the
//  middle) with Dead Gold branding and gold accents.
// =============================================================================
namespace DGColours
{
    const juce::Colour panelTop    { 0xffd9d8d3 };
    const juce::Colour panelBottom { 0xffc3c2bc };
    const juce::Colour ear         { 0xffb9b8b2 };
    const juce::Colour ink         { 0xff1f1606 };  // engraved legends on gold
    const juce::Colour inkSoft     { 0xff4a4844 };
    const juce::Colour engraveDeep { 0xff4a3206 };  // secondary engraving
    const juce::Colour engraveLight{ 0xfffff3c4 };  // highlight edge of an engraving
    const juce::Colour gold        { 0xffc9a227 };
    const juce::Colour goldDeep    { 0xff8a6b12 };
    const juce::Colour goldLight   { 0xfff2d77a };
    const juce::Colour knobBlack   { 0xff141414 };
    const juce::Colour meterFace   { 0xfff3e6c2 };
    const juce::Colour lampOn      { 0xffffb238 };
}

class DeadGoldLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DeadGoldLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

/// Chrome bat-handle toggle switch. "Up" = toggled on.
class BatToggle : public juce::ToggleButton
{
public:
    BatToggle (juce::String upText, juce::String downText, bool withLamp = false);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    juce::String up, down;
    bool lamp;
};

