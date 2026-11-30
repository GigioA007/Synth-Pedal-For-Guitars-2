#include "PluginEditor.h"

namespace
{
    constexpr float kPi = 3.14159265358979f;
    constexpr float kStartAngle = 1.25f * kPi;   // abajo a la izquierda
    constexpr float kEndAngle   = 2.75f * kPi;   // abajo a la derecha

    juce::Font makeFont (float height, bool bold)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Point<float> onCircle (juce::Point<float> c, float radius, float angle)
    {
        return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
    }
}

// ----------------------------------------------------------------------------
void SynthLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                         float pos, float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();

    // sombra sobre el panel
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre ({ c.x + 1.5f, c.y + 3.5f }));

    // cuerpo negro
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3b3b), c.x - r * 0.6f, c.y - r * 0.8f,
                                             juce::Colour (0xff040404), c.x + r * 0.6f, c.y + r * 0.9f, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);

    // estrías del borde
    g.setColour (juce::Colours::white.withAlpha (0.13f));
    for (int i = 0; i < 40; ++i)
    {
        const float a = (float) i / 40.0f * 2.0f * kPi;
        g.drawLine (juce::Line<float> (onCircle (c, r * 0.90f, a), onCircle (c, r * 0.99f, a)), 1.0f);
    }
    g.setColour (juce::Colour (0xff777777).withAlpha (0.55f));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.2f);

    // tapa superior
    const float ri = r * 0.78f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a2a), c.x, c.y - ri,
                                             juce::Colour (0xff0b0b0b), c.x, c.y + ri, false));
    g.fillEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri, 1.0f);

    // indicador blanco
    const float a = startAngle + pos * (endAngle - startAngle);
    juce::Path p;
    p.startNewSubPath (onCircle (c, r * 0.28f, a));
    p.lineTo (onCircle (c, r * 0.86f, a));
    g.setColour (juce::Colours::white);
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ----------------------------------------------------------------------------
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
            const juce::String& t, SynthLookAndFeel& laf, juce::StringArray stepLabels)
    : title (t), labels (std::move (stepLabels))
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (kStartAngle, kEndAngle, true);
    slider.setMouseDragSensitivity (220);
    slider.setLookAndFeel (&laf);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramID, slider);

    if (auto* param = apvts.getParameter (paramID))   // doble clic = valor por defecto
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    slider.onDragStart = [this] { dragging = true; stopTimer(); showReadout(); };
    slider.onDragEnd   = [this] { dragging = false; startTimer (900); };
    slider.onValueChange = [this]
    {
        if (labels.size() == 0) showReadout();
        else repaint();
        if (! dragging) startTimer (900);   // rueda del ratón o automatización
    };
}

Knob::~Knob() { slider.setLookAndFeel (nullptr); }

void Knob::resized()
{
    const float d = 2.0f * kKnobRadius;
    slider.setBounds (juce::Rectangle<float> (d, d).withCentre ({ getWidth() * 0.5f, kCentreY }).toNearestInt());
}

void Knob::showReadout()
{
    readoutVisible = true;
    repaint();
}

void Knob::timerCallback()
{
    stopTimer();
    readoutVisible = false;
    repaint();
}

void Knob::paint (juce::Graphics& g)
{
    const juce::Point<float> c (getWidth() * 0.5f, kCentreY);
    const bool stepped = labels.size() > 0;
    const int n = stepped ? labels.size() : 11;
    const int current = stepped ? juce::roundToInt (slider.getValue()) : -1;

    for (int i = 0; i < n; ++i)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        const float a = kStartAngle + t * (kEndAngle - kStartAngle);
        const bool active = stepped && i == current;

        g.setColour (juce::Colours::white.withAlpha (active ? 1.0f : 0.85f));
        g.drawLine (juce::Line<float> (onCircle (c, kKnobRadius + 4.0f, a),
                                       onCircle (c, kKnobRadius + (active ? 10.0f : 8.0f), a)),
                    active ? 2.2f : 1.3f);

        const auto text = stepped ? labels[i] : juce::String (i);
        const auto pt = onCircle (c, kKnobRadius + (stepped ? 19.0f : 17.0f), a);
        g.setColour (juce::Colours::white.withAlpha (stepped ? (active ? 1.0f : 0.6f) : 0.92f));
        g.setFont (makeFont (stepped ? 10.0f : 11.5f, stepped ? active : true));
        g.drawText (text, juce::Rectangle<float> (34.0f, 14.0f).withCentre (pt), juce::Justification::centred, false);
    }

    // nombre del control
    g.setColour (juce::Colours::white);
    g.setFont (makeFont (12.5f, true));
    g.drawText (title.toUpperCase(), 0, getHeight() - 24, getWidth(), 18, juce::Justification::centred, false);

    // valor numérico (solo mientras se cambia)
    if (readoutVisible && ! stepped)
    {
        const double prop = slider.valueToProportionOfLength (slider.getValue());
        const auto text = juce::String (prop * 10.0, 2);
        const auto box = juce::Rectangle<float> (54.0f, 19.0f).withCentre ({ c.x, kCentreY + 43.0f });
        g.setColour (juce::Colour (0xff050505).withAlpha (0.92f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (box, 5.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (makeFont (13.0f, true));
        g.drawText (text, box, juce::Justification::centred, false);
    }
}

// ----------------------------------------------------------------------------
SynthGuitarEditor::SynthGuitarEditor (SynthGuitarProcessor& p)
    : AudioProcessorEditor (&p)
{
    auto& s = p.apvts;
    auto add = [&] (const char* id, const char* name, juce::StringArray labels = {})
    {
        knobs.push_back (std::make_unique<Knob> (s, id, name, laf, std::move (labels)));
        addAndMakeVisible (*knobs.back());
    };

    // Fila 1: fuente
    add ("voices", "Voices", { "MONO", "POLY" });
    add ("mode",   "Mode",   { "LEAD", "SQR", "SUB", "PAD", "PWM" });
    add ("octave", "Octave", { "-1", "0", "+1" });
    add ("sens",   "Sensitivity");
    add ("detune", "Detune");
    // Fila 2: filtro
    add ("cutoff", "Cutoff");
    add ("res",    "Resonance");
    add ("envamt", "Env Amount");
    add ("glide",  "Glide");
    // Fila 3: envolvente y mezcla
    add ("attack",  "Attack");
    add ("release", "Release");
    add ("dry",     "Dry Level");
    add ("synth",   "Synth Level");
    rowSizes = { 5, 4, 4 };

    // Textura de grano para el fondo
    noise = juce::Image (juce::Image::ARGB, 128, 128, true);
    juce::Random rng (42);
    for (int yy = 0; yy < 128; ++yy)
        for (int xx = 0; xx < 128; ++xx)
        {
            const auto v = (juce::uint8) rng.nextInt (256);
            noise.setPixelAt (xx, yy, juce::Colour::fromRGBA (v, v, v, 24));
        }

    setSize (680, 540);
    setResizable (false, false);
}

void SynthGuitarEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // azul con degradado
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f86d6), 0.0f, 0.0f,
                                             juce::Colour (0xff12448a), 0.0f, b.getHeight(), false));
    g.fillAll();

    // brillo suave arriba
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), b.getCentreX(), 0.0f,
                                             juce::Colours::transparentWhite, b.getCentreX(), b.getHeight() * 0.75f, true));
    g.fillAll();

    // grano
    g.setTiledImageFill (noise, 0, 0, 1.0f);
    g.fillAll();

    // borde del panel
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (b.reduced (6.0f), 10.0f, 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawRoundedRectangle (b.reduced (9.0f), 8.0f, 1.0f);

    // título
    g.setColour (juce::Colours::white);
    g.setFont (makeFont (28.0f, true));
    g.drawText ("SYNTH GUITAR", 28, 18, 400, 34, juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.setFont (makeFont (12.0f, false));
    g.drawText ("POLYPHONIC GUITAR SYNTHESIZER", 30, 50, 400, 16, juce::Justification::centredLeft, false);

    g.setColour (juce::Colours::white.withAlpha (0.3f));
    g.drawLine (28.0f, 74.0f, b.getWidth() - 28.0f, 74.0f, 1.0f);
}

void SynthGuitarEditor::resized()
{
    int idx = 0, y = 84;
    for (int count : rowSizes)
    {
        int x = (getWidth() - count * Knob::kWidth) / 2;
        for (int i = 0; i < count; ++i, ++idx)
        {
            knobs[(size_t) idx]->setBounds (x, y, Knob::kWidth, Knob::kHeight);
            x += Knob::kWidth;
        }
        y += Knob::kHeight;
    }
}
