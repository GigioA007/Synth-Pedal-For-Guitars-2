#include "PluginEditor.h"

namespace
{
    constexpr float kPi = 3.14159265358979f;
    constexpr float kStartAngle = 1.25f * kPi;   // abajo a la izquierda
    constexpr float kEndAngle   = 2.75f * kPi;   // abajo a la derecha

    constexpr int kWinW = 760, kWinH = 540;
    constexpr int kHeaderH = 100;

    juce::Font makeFont (float height, bool bold)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Point<float> onCircle (juce::Point<float> c, float radius, float angle)
    {
        return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
    }

    // Textura de producto usado: grano, pintura saltada, óxido, chorreados, rayones y mugre.
    juce::Image makeWornTexture (int w, int h)
    {
        juce::Image img (juce::Image::ARGB, w, h, true);
        juce::Random rng (20261130);
        const float fw = (float) w, fh = (float) h;

        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto v = (juce::uint8) rng.nextInt (256);
                img.setPixelAt (x, y, juce::Colour::fromRGBA (v, v, v, 34));
            }

        juce::Graphics g (img);

        auto edgeWeight = [&] (float x, float y)
        {
            const float d = juce::jmin (juce::jmin (x, fw - x), juce::jmin (y, fh - y));
            return std::exp (-d / 70.0f);
        };
        auto randomPoint = [&] (float baseProb) -> juce::Point<float>
        {
            for (int tries = 0; tries < 50; ++tries)
            {
                const float x = rng.nextFloat() * fw, y = rng.nextFloat() * fh;
                if (rng.nextFloat() < baseProb + (1.0f - baseProb) * edgeWeight (x, y))
                    return { x, y };
            }
            return { rng.nextFloat() * fw, rng.nextFloat() * fh };
        };
        auto blob = [&] (float cx, float cy, float r)
        {
            juce::Path p;
            const int pts = 9;
            for (int i = 0; i < pts; ++i)
            {
                const float a = 2.0f * kPi * (float) i / (float) pts;
                const float rr = r * (0.55f + 0.75f * rng.nextFloat());
                const juce::Point<float> pt (cx + rr * std::cos (a), cy + rr * std::sin (a));
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            p.closeSubPath();
            return p.createPathWithRoundedCorners (juce::jmax (1.0f, r * 0.4f));
        };

        const juce::Colour rust1 (0xff8a3f12), rust2 (0xffb0531c), rust3 (0xff6e2f0e);

        // Nubes de óxido en los bordes
        for (int i = 0; i < 16; ++i)
        {
            const auto pt = randomPoint (0.02f);
            const float r = 25.0f + rng.nextFloat() * 40.0f;
            g.setGradientFill (juce::ColourGradient (rust1.withAlpha (0.24f), pt.x, pt.y,
                                                     rust1.withAlpha (0.0f), pt.x + r, pt.y, true));
            g.fillEllipse (pt.x - r, pt.y - r, 2 * r, 2 * r);
        }

        // Pintura saltada: metal expuesto con óxido
        for (int i = 0; i < 70; ++i)
        {
            const auto pt = randomPoint (0.12f);
            const float big = rng.nextFloat();
            const float r = 1.5f + big * big * 11.0f * (0.5f + edgeWeight (pt.x, pt.y));

            g.setColour (rust1.withAlpha (0.30f));
            g.fillPath (blob (pt.x, pt.y, r * 1.7f));

            g.setColour ((rng.nextFloat() < 0.5f ? juce::Colour (0xff9ba1a8) : juce::Colour (0xff6c7278)).withAlpha (0.88f));
            const auto metal = blob (pt.x, pt.y, r);
            g.fillPath (metal);

            if (rng.nextFloat() < 0.65f)
            {
                g.setColour (rust2.withAlpha (0.55f));
                g.fillPath (blob (pt.x + 0.5f, pt.y + 0.5f, r * 0.65f));
            }
            g.setColour (juce::Colour (0xff071f45).withAlpha (0.55f));
            g.strokePath (metal, juce::PathStrokeType (0.8f));

            if (r > 4.0f && rng.nextFloat() < 0.5f)       // chorreado de óxido
            {
                const float len = 12.0f + rng.nextFloat() * 40.0f;
                g.setGradientFill (juce::ColourGradient (rust3.withAlpha (0.40f), pt.x, pt.y + r * 0.5f,
                                                         rust3.withAlpha (0.0f), pt.x, pt.y + len, false));
                g.fillRect (juce::Rectangle<float> (pt.x - 1.0f, pt.y + r * 0.5f, 2.0f, len));
            }
        }

        // Motas de óxido
        for (int i = 0; i < 700; ++i)
        {
            const auto pt = randomPoint (0.25f);
            const float r = 0.4f + rng.nextFloat() * 1.3f;
            g.setColour ((rng.nextBool() ? rust1 : rust2).withAlpha (0.40f));
            g.fillEllipse (pt.x - r, pt.y - r, 2 * r, 2 * r);
        }

        // Rayones
        for (int i = 0; i < 110; ++i)
        {
            const float x = rng.nextFloat() * fw, y = rng.nextFloat() * fh;
            const float ang = rng.nextFloat() * kPi;
            const float len = 8.0f + rng.nextFloat() * 60.0f;
            g.setColour (rng.nextBool() ? juce::Colours::white.withAlpha (0.20f)
                                        : juce::Colours::black.withAlpha (0.16f));
            g.drawLine (x, y, x + len * std::cos (ang), y + len * std::sin (ang), 0.6f + rng.nextFloat() * 0.5f);
        }

        // Mugre en las esquinas
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, fw * 0.5f, fh * 0.5f,
                                                 juce::Colours::black.withAlpha (0.38f), 0.0f, 0.0f, true));
        g.fillRect (0, 0, w, h);

        return img;
    }
}

// ----------------------------------------------------------------------------
void SynthLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                         float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();

    // cada knob tiene su propio patrón de desgaste (estable entre repintados)
    int seed = 7;
    if (auto* parent = slider.getParentComponent())
        seed = parent->getX() * 977 + parent->getY() * 131 + 5;
    juce::Random rng (seed);

    // sombra sobre el panel
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre ({ c.x + 1.5f, c.y + 3.5f }));

    // cuerpo negro
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff353535), c.x - r * 0.6f, c.y - r * 0.8f,
                                             juce::Colour (0xff060606), c.x + r * 0.6f, c.y + r * 0.9f, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);

    // estrías del borde
    g.setColour (juce::Colours::white.withAlpha (0.11f));
    for (int i = 0; i < 40; ++i)
    {
        const float a = (float) i / 40.0f * 2.0f * kPi;
        g.drawLine (juce::Line<float> (onCircle (c, r * 0.90f, a), onCircle (c, r * 0.99f, a)), 1.0f);
    }
    g.setColour (juce::Colour (0xff777777).withAlpha (0.50f));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.2f);

    // tapa superior
    const float ri = r * 0.78f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a2a), c.x, c.y - ri,
                                             juce::Colour (0xff0b0b0b), c.x, c.y + ri, false));
    g.fillEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri, 1.0f);

    // zona de más uso: plástico pulido por los dedos
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f), c.x - ri * 0.35f, c.y - ri * 0.45f,
                                             juce::Colours::transparentWhite, c.x + ri * 0.5f, c.y + ri * 0.2f, true));
    g.fillEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri);

    // rayones en la tapa
    for (int i = 0; i < 16; ++i)
    {
        const float a = rng.nextFloat() * 2.0f * kPi;
        const auto p0 = onCircle (c, rng.nextFloat() * ri * 0.8f, a);
        const float la = rng.nextFloat() * 2.0f * kPi;
        const float len = 4.0f + rng.nextFloat() * 12.0f * (r / 31.0f);
        const juce::Point<float> p1 (p0.x + len * std::cos (la), p0.y + len * std::sin (la));
        if (p1.getDistanceFrom (c) > ri * 0.95f) continue;
        g.setColour (juce::Colours::white.withAlpha (0.08f + 0.16f * rng.nextFloat()));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 0.7f);
    }

    // mellas en el borde (plástico saltado)
    for (int i = 0; i < 18; ++i)
    {
        const auto pt = onCircle (c, r * (0.93f + 0.06f * rng.nextFloat()), rng.nextFloat() * 2.0f * kPi);
        const float s = (0.6f + rng.nextFloat() * 1.3f) * juce::jmax (0.6f, r / 31.0f);
        g.setColour (juce::Colour (0xff9a9a9a).withAlpha (0.30f + 0.30f * rng.nextFloat()));
        g.fillEllipse (pt.x - s, pt.y - s, 2 * s, 2 * s);
    }

    // polvo y picaduras
    for (int i = 0; i < 30; ++i)
    {
        const auto pt = onCircle (c, rng.nextFloat() * ri * 0.95f, rng.nextFloat() * 2.0f * kPi);
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colour (0xff8a5a30)).withAlpha (0.14f + 0.14f * rng.nextFloat()));
        g.fillEllipse (pt.x - 0.6f, pt.y - 0.6f, 1.2f, 1.2f);
    }

    // indicador: pintura blanca envejecida y con saltaduras
    const float a = startAngle + pos * (endAngle - startAngle);
    juce::Path p;
    p.startNewSubPath (onCircle (c, r * 0.28f, a));
    p.lineTo (onCircle (c, r * 0.86f, a));
    g.setColour (juce::Colour (0xffe6e1d2));
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (int i = 0; i < 4; ++i)
    {
        const auto pt = onCircle (c, r * (0.32f + 0.5f * rng.nextFloat()), a);
        g.setColour (juce::Colour (0xff101010).withAlpha (0.85f));
        g.fillEllipse (pt.x - 1.0f, pt.y - 1.0f, 2.0f, 2.0f);
    }
}

// ----------------------------------------------------------------------------
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
            const juce::String& t, SynthLookAndFeel& laf, juce::StringArray stepLabels, float s)
    : title (t), labels (std::move (stepLabels)), scale (s)
{
    setSize (juce::roundToInt (124.0f * scale), juce::roundToInt (140.0f * scale));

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
    const float d = 2.0f * 31.0f * scale;
    slider.setBounds (juce::Rectangle<float> (d, d).withCentre ({ getWidth() * 0.5f, getCentreY() }).toNearestInt());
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
    const juce::Point<float> c (getWidth() * 0.5f, getCentreY());
    const float R = 31.0f * scale;
    const bool stepped = labels.size() > 0;
    const int n = stepped ? labels.size() : 11;
    const int current = stepped ? juce::roundToInt (slider.getValue()) : -1;

    for (int i = 0; i < n; ++i)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        const float a = kStartAngle + t * (kEndAngle - kStartAngle);
        const bool active = stepped && i == current;

        g.setColour (juce::Colours::white.withAlpha (active ? 1.0f : 0.85f));
        g.drawLine (juce::Line<float> (onCircle (c, R + 4.0f * scale, a),
                                       onCircle (c, R + (active ? 10.0f : 8.0f) * scale, a)),
                    active ? 2.2f : 1.3f);

        const auto text = stepped ? labels[i] : juce::String (i);
        const auto pt = onCircle (c, R + (stepped ? 19.0f : 17.0f) * scale, a);
        g.setColour (juce::Colours::white.withAlpha (stepped ? (active ? 1.0f : 0.6f) : 0.92f));
        g.setFont (makeFont (juce::jmax (8.5f, (stepped ? 10.0f : 11.5f) * scale), stepped ? active : true));
        g.drawText (text, juce::Rectangle<float> (34.0f * scale + 4.0f, 14.0f).withCentre (pt),
                    juce::Justification::centred, false);
    }

    // nombre del control
    g.setColour (juce::Colours::white);
    g.setFont (makeFont (juce::jmax (9.0f, 12.5f * scale), true));
    g.drawText (title.toUpperCase(), 0, getHeight() - juce::roundToInt (24.0f * scale), getWidth(), 18,
                juce::Justification::centred, false);

    // valor numérico (solo mientras se cambia)
    if (readoutVisible && ! stepped)
    {
        const double prop = slider.valueToProportionOfLength (slider.getValue());
        const auto text = juce::String (prop * 10.0, 2);
        const auto box = juce::Rectangle<float> (juce::jmax (44.0f, 54.0f * scale), 17.0f)
                             .withCentre ({ c.x, c.y + R + 12.0f * scale });
        g.setColour (juce::Colour (0xff050505).withAlpha (0.92f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (box, 5.0f, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (makeFont (12.5f, true));
        g.drawText (text, box, juce::Justification::centred, false);
    }
}

// ----------------------------------------------------------------------------
ToggleSwitch::ToggleSwitch (const juce::String& captionText)
    : juce::Button (captionText), caption (captionText)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setSize (96, 92);
}

void ToggleSwitch::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const bool on = getToggleState();
    const auto plate = juce::Rectangle<float> (32.0f, 4.0f, 52.0f, 68.0f);

    // rótulos ON / OFF
    g.setFont (makeFont (11.5f, true));
    g.setColour (juce::Colour (0xff050505).withAlpha (on ? 1.0f : 0.55f));
    g.drawText ("ON", juce::Rectangle<float> (0.0f, 14.0f, 29.0f, 14.0f), juce::Justification::centredRight, false);
    g.setColour (juce::Colour (0xff050505).withAlpha (on ? 0.55f : 1.0f));
    g.drawText ("OFF", juce::Rectangle<float> (0.0f, 50.0f, 29.0f, 14.0f), juce::Justification::centredRight, false);

    // placa
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillRoundedRectangle (plate.translated (1.5f, 3.0f), 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d3d3d), plate.getX(), plate.getY(),
                                             juce::Colour (0xff0a0a0a), plate.getRight(), plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 8.0f);
    g.setColour (juce::Colour (0xff808080).withAlpha (highlighted ? 0.8f : 0.5f));
    g.drawRoundedRectangle (plate, 8.0f, 1.2f);

    // ranura
    const auto slot = juce::Rectangle<float> (18.0f, 52.0f).withCentre (plate.getCentre());
    g.setColour (juce::Colour (0xff020202));
    g.fillRoundedRectangle (slot, 9.0f);

    // palanca metálica
    const float ly = on ? slot.getY() + 14.0f : slot.getBottom() - 14.0f;
    const auto lever = juce::Rectangle<float> (36.0f, 21.0f).withCentre ({ plate.getCentreX(), ly });
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2e2e2), lever.getX(), lever.getY(),
                                             juce::Colour (0xff6a6a6a), lever.getX(), lever.getBottom(), false));
    g.fillRoundedRectangle (lever, 5.0f);
    g.setColour (juce::Colour (0xff1a1a1a).withAlpha (0.8f));
    g.drawRoundedRectangle (lever, 5.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    for (int i = -1; i <= 1; ++i)
        g.drawLine (lever.getX() + 5.0f, lever.getCentreY() + (float) i * 4.0f,
                    lever.getRight() - 5.0f, lever.getCentreY() + (float) i * 4.0f, 1.0f);
    g.setColour (juce::Colour (0xff8a4a1c).withAlpha (0.5f));          // un toque de óxido
    g.fillEllipse (lever.getX() + 4.0f, lever.getBottom() - 6.0f, 4.0f, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (lever.getX() + 10.0f, lever.getY() + 4.0f, lever.getX() + 20.0f, lever.getY() + 6.0f, 0.8f);

    // LED
    const juce::Point<float> led (90.0f, 12.0f);
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff4a2a).withAlpha (0.55f), led.x, led.y,
                                                 juce::Colour (0xffff4a2a).withAlpha (0.0f), led.x + 8.0f, led.y, true));
        g.fillEllipse (led.x - 8.0f, led.y - 8.0f, 16.0f, 16.0f);
    }
    g.setColour (on ? juce::Colour (0xffff3b2a) : juce::Colour (0xff3a0d0a));
    g.fillEllipse (led.x - 3.5f, led.y - 3.5f, 7.0f, 7.0f);

    // nombre
    g.setColour (juce::Colour (0xff050505));
    g.setFont (makeFont (11.0f, true));
    g.drawText (caption, juce::Rectangle<float> (0.0f, 74.0f, 96.0f, 16.0f), juce::Justification::centred, false);
}

// ----------------------------------------------------------------------------
SynthGuitarEditor::SynthGuitarEditor (SynthGuitarProcessor& p)
    : AudioProcessorEditor (&p)
{
    auto& s = p.apvts;
    auto add = [&] (const char* id, const char* name, juce::StringArray labels = {}, float scale = 1.0f) -> Knob*
    {
        knobs.push_back (std::make_unique<Knob> (s, id, name, laf, std::move (labels), scale));
        addAndMakeVisible (*knobs.back());
        return knobs.back().get();
    };

    auto* input   = add ("input",   "Input", { "1", "2", "1+2" });
    auto* voices  = add ("voices",  "Voices", { "MONO", "POLY" });
    auto* mode    = add ("mode",    "Mode", { "LEAD", "SQR", "SUB", "PAD", "PWM", "PNO", "STR", "ORG", "SEQ" });
    auto* variat  = add ("variation", "Variation", { "1", "2", "3", "4", "5", "6", "7", "8", "9" });
    auto* octave  = add ("octave",  "Octave", { "-1", "0", "+1" });
    auto* sens    = add ("sens",    "Sensitivity");

    auto* detune  = add ("detune",  "Detune");
    auto* cutoff  = add ("cutoff",  "Cutoff");
    auto* tone    = add ("tone",    "Tone", {}, 0.66f);
    auto* res     = add ("res",     "Resonance");
    auto* envamt  = add ("envamt",  "Env Amount");
    auto* glide   = add ("glide",   "Glide");

    auto* attack  = add ("attack",  "Attack");
    auto* release = add ("release", "Release");
    auto* tempo   = add ("tempo",   "Tempo");
    auto* satamt  = add ("satamt",  "Saturation");
    auto* dry     = add ("dry",     "Dry Level");
    auto* synth   = add ("synth",   "Synth Level");

    rows = { { input, voices, mode, variat, octave, sens },
             { detune, cutoff, tone, res, envamt, glide },
             { attack, release, tempo, satamt, dry, synth } };

    addAndMakeVisible (compSwitch);
    addAndMakeVisible (satSwitch);
    addAndMakeVisible (powerSwitch);
    compAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "comp", compSwitch);
    satAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "sat", satSwitch);
    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "power", powerSwitch);

    worn = makeWornTexture (kWinW, kWinH);

    setSize (kWinW, kWinH);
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

    // desgaste: grano, pintura saltada, óxido, rayones y mugre
    g.drawImageAt (worn, 0, 0);

    // borde del panel
    g.setColour (juce::Colours::white.withAlpha (0.30f));
    g.drawRoundedRectangle (b.reduced (6.0f), 10.0f, 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.drawRoundedRectangle (b.reduced (9.0f), 8.0f, 1.0f);

    // título en negro
    g.setColour (juce::Colour (0xff050505));
    g.setFont (makeFont (30.0f, true));
    g.drawText ("SYNTH GUITAR", 28, 22, 400, 36, juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xff050505).withAlpha (0.78f));
    g.setFont (makeFont (12.0f, false));
    g.drawText ("POLYPHONIC GUITAR SYNTHESIZER", 30, 58, 400, 16, juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff050505).withAlpha (0.35f));
    g.drawLine (28.0f, (float) kHeaderH - 4.0f, b.getWidth() - 28.0f, (float) kHeaderH - 4.0f, 1.0f);
}

void SynthGuitarEditor::resized()
{
    // interruptores en la cabecera
    const int sx = getWidth() - 28 - 3 * 96;
    compSwitch.setBounds  (sx,      4, 96, 92);
    satSwitch.setBounds   (sx + 96, 4, 96, 92);
    powerSwitch.setBounds (sx + 192, 4, 96, 92);

    int y = kHeaderH + 6;
    for (auto& row : rows)
    {
        int total = 0;
        for (auto* k : row) total += k->getWidth();
        int x = (getWidth() - total) / 2;
        for (auto* k : row)
        {
            // alinea el centro de cada knob (los pequeños quedan a la misma altura)
            k->setBounds (x, y + juce::roundToInt (60.0f - k->getCentreY()), k->getWidth(), k->getHeight());
            x += k->getWidth();
        }
        y += 140;
    }
}
