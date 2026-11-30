#pragma once
#include "PluginProcessor.h"

// Aspecto de los knobs: cuerpo negro gastado con borde estriado e indicador blanco desgastado.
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
    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
          const juce::String& title, SynthLookAndFeel& laf,
          juce::StringArray stepLabels = {}, float scale = 1.0f);
    ~Knob() override;

    float getCentreY() const { return 60.0f * scale; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showReadout();
    void timerCallback() override;

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
    juce::StringArray labels;     // no vacío = knob de posiciones fijas
    float scale = 1.0f;
    bool readoutVisible = false, dragging = false;
};

// Interruptor de palanca ON / OFF con LED y rótulo.
class ToggleSwitch : public juce::Button
{
public:
    explicit ToggleSwitch (const juce::String& captionText);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String caption;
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
    juce::Image worn;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::vector<Knob*>> rows;

    ToggleSwitch compSwitch { "COMP" }, satSwitch { "SATURATION" }, powerSwitch { "POWER" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compAtt, satAtt, powerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthGuitarEditor)
};
