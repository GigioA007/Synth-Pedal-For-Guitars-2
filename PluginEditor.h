#pragma once
#include "PluginProcessor.h"

// Aspecto de los knobs: cuerpo negro con borde estriado e indicador blanco.
class SynthLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
};

// Un knob con su nombre, la escala circular 0-10 (o las etiquetas de sus posiciones)
// y un indicador numérico "0.00" que solo aparece mientras se modifica el valor.
class Knob : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 124, kHeight = 140;

    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
          const juce::String& title, SynthLookAndFeel& laf,
          juce::StringArray stepLabels = {});
    ~Knob() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showReadout();
    void timerCallback() override;

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
    juce::StringArray labels;     // no vacío = knob de posiciones fijas
    bool readoutVisible = false, dragging = false;

    static constexpr float kKnobRadius = 31.0f;
    static constexpr float kCentreY = 60.0f;
};

class SynthGuitarEditor : public juce::AudioProcessorEditor
{
public:
    explicit SynthGuitarEditor (SynthGuitarProcessor&);
    ~SynthGuitarEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    SynthLookAndFeel laf;
    juce::Image noise;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<int> rowSizes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthGuitarEditor)
};
