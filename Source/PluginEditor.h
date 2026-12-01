#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

/** Farben und Zeichenroutinen im thisismade-Design (wie VCA-1 / CDP-2). */
namespace pal
{
    const juce::Colour frame     { 0xff000000 };
    const juce::Colour panel     { 0xfff3f3f1 };
    const juce::Colour panelEdge { 0xffd9d9d7 };
    const juce::Colour dot       { 0xffd2d2d0 };
    const juce::Colour line      { 0xffc9c9c7 };
    const juce::Colour ink       { 0xff1c1c1e };
    const juce::Colour label     { 0xff6a6a68 };
    const juce::Colour button    { 0xfffbfbf9 };
    const juce::Colour buttonDown{ 0xffe9e9e7 };
    const juce::Colour border    { 0xffd3d3d1 };
    const juce::Colour orange    { 0xfffd6900 };
    const juce::Colour ledOff    { 0xffdacabd };
    const juce::Colour tickOff   { 0xffbdbdbb };
    const juce::Colour display   { 0xff100c0b };
    const juce::Colour red       { 0xffff2014 };
    const juce::Colour redDim    { 0xff8e1713 };
}

juce::Font ovcaSans (float height, bool bold = false);
juce::Font ovcaMono (float height);

class OrangeVcaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
};

/** Zwei Zeigerinstrumente mit VU-Skala (-20 bis +3), links und rechts. */
class DualVuMeter : public juce::Component
{
public:
    /** vu: Zeigerstellung in VU-Einheiten (0 = Vollausschlag-Marke), limiting: Limit-Anzeige. */
    void setValues (float vuLeft, float vuRight, bool limitLeft, bool limitRight);
    void paint (juce::Graphics&) override;

    /** Skalenposition 0..1 fuer einen Wert in VU. */
    static float fractionFor (float vu);

private:
    void paintMeter (juce::Graphics&, juce::Point<float> pivot, float radius, int ch);

    float value[2] = { -40.0f, -40.0f };
    bool limit[2] = { false, false };
};

class OrangeVcaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OrangeVcaEditor (OrangeVcaProcessor&);
    ~OrangeVcaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Liest die Anzeigewerte vom Processor und stellt die Zeiger nach (30-mal je Sekunde). */
    void refreshMeters();

    static constexpr int editorWidth = 960;
    static constexpr int editorHeight = 700;

private:
    struct Tick { float value; const char* text; };
    struct Knob
    {
        juce::String paramId, label;
        std::vector<Tick> ticks;
        juce::Rectangle<int> cell;
        float sweepDeg = 135.0f;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override { refreshMeters(); }
    float needleTarget (int ch) const;
    void addKnob (const juce::String& paramId, const juce::String& label, std::vector<Tick> ticks,
                  juce::Rectangle<int> cell, float sweepDeg = 135.0f);
    void paintKnobScale (juce::Graphics&, const Knob&);
    void showPresetMenu();
    void stepPreset (int delta);

    OrangeVcaProcessor& proc;
    OrangeVcaLookAndFeel lnf;

    std::vector<std::unique_ptr<Knob>> knobs;
    DualVuMeter meter;
    float needle[2] = { -40.0f, -40.0f };

    juce::TextButton compButton { "in" }, limButton { "in" }, autoButton { "auto" };
    juce::TextButton linkButton { "link l/r" }, keyButton { "external key" };
    juce::TextButton grButton { "gain change" }, rangeButton { "+14 dB" };
    juce::TextButton undoButton { "undo" }, redoButton { "redo" }, aButton { "a" }, bButton { "b" };
    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton { "default" };

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<ButtonAttachment> compAttachment, limAttachment, autoAttachment, linkAttachment,
                                      keyAttachment, grAttachment, rangeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrangeVcaEditor)
};
