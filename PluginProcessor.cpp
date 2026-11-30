#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kPi = 3.14159265358979f;
    constexpr float kTwoPi = 2.0f * kPi;

    inline float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt;             return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float sawOsc (float t, float dt) { return 2.0f * t - 1.0f - polyBlep (t, dt); }

    inline float sqOsc (float t, float dt, float pw)
    {
        float v = t < pw ? 1.0f : -1.0f;
        v += polyBlep (t, dt);
        float t2 = t + 1.0f - pw;
        t2 -= std::floor (t2);
        v -= polyBlep (t2, dt);
        return v;
    }

    enum Wave { SAW = 0, PULSE, TRI, SINE };

    inline float oscWave (int wave, float t, float dt, float pw)
    {
        switch (wave)
        {
            case SAW:   return sawOsc (t, dt);
            case PULSE: return sqOsc (t, dt, pw);
            case TRI:   return 4.0f * std::abs (t - 0.5f) - 1.0f;
            default:    return std::sin (kTwoPi * t);
        }
    }

    inline void advance (float& ph, float dt)
    {
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }

    inline float centsBetween (float a, float b) { return std::abs (1200.0f * std::log2 (a / b)); }

    // ---- Modos (índices del parámetro "mode") ----
    enum Mode { LEAD = 0, SQUARE, SUB, PAD, PWM, PIANO, STRINGS, ORGAN, SEQ };

    // Motor genérico: oscilador A (ratio 1), B (ratio rB + detune), C (ratio rC fijo)
    struct Patch
    {
        int waveA, waveB, waveC;
        float ratioB, ratioC, mixB, mixC;
        float pw, pwm;          // ancho de pulso base y profundidad del LFO de PWM
        float detMul, atk, rel, cut, lfoHz;
    };

    constexpr Patch mk (int a, int b, int c, float rB, float rC, float mB, float mC,
                        float pw, float pwm, float det, float atk, float rel, float cut, float lfo)
    {
        return { a, b, c, rB, rC, mB, mC, pw, pwm, det, atk, rel, cut, lfo };
    }

    //                      A      B      C      rB    rC    mB    mC    pw    pwm   det  atk  rel  cut  lfo
    constexpr Patch kPatches[5][9] =
    {
        { // LEAD
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 2.0f, 0.5f, 0.40f, 0.00f, 0.5f, 0.00f, 1.0f, 1.0f, 1.0f, 1.1f, 0.8f),
            mk (SAW,   PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 3.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.45f, 0.5f, 0.00f, 1.0f, 1.0f, 1.0f, 0.9f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.5f, 0.5f, 0.35f, 0.00f, 0.5f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.3f, 0.00f, 1.5f, 0.8f, 1.0f, 1.3f, 0.8f),
            mk (TRI,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 1.0f, 1.2f, 1.2f, 0.8f, 0.8f),
            mk (SAW,   SAW,   PULSE, 0.5f, 0.5f, 0.60f, 0.30f, 0.5f, 0.00f, 2.0f, 1.0f, 1.2f, 0.9f, 0.8f)
        },
        { // SQUARE
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f, 0.45f, 0.00f, 0.50f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.50f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 2.0f, 0.5f, 0.40f, 0.00f, 0.25f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, TRI,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.50f, 0.00f, 1.0f, 1.0f, 1.0f, 0.9f, 0.8f),
            mk (PULSE, SINE,  PULSE, 0.5f, 0.5f, 0.50f, 0.00f, 0.50f, 0.00f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 1.5f, 0.5f, 0.40f, 0.00f, 0.15f, 0.00f, 1.0f, 1.0f, 1.0f, 1.2f, 0.8f),
            mk (PULSE, SAW,   PULSE, 2.0f, 0.5f, 0.30f, 0.30f, 0.40f, 0.00f, 2.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.35f, 0.00f, 2.5f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 0.5f, 0.5f, 0.60f, 0.40f, 0.20f, 0.00f, 1.5f, 1.0f, 1.0f, 1.1f, 0.8f)
        },
        { // SUB OCT
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f,  0.00f, 0.50f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f,  0.30f, 0.50f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f,  0.00f, 0.60f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.8f),
            mk (SAW,   SAW,   SINE,  1.0f, 0.5f,  0.00f, 0.80f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 0.7f, 0.8f),
            mk (TRI,   SAW,   PULSE, 1.0f, 0.5f,  0.00f, 0.60f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   PULSE, PULSE, 0.5f, 0.5f,  0.50f, 0.40f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 2.0f, 0.5f,  0.40f, 0.50f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.2f, 0.8f),
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f,  0.40f, 0.70f, 0.3f, 0.0f, 1.5f, 1.0f, 1.0f, 0.8f, 0.8f),
            mk (SAW,   SAW,   SINE,  0.5f, 0.25f, 0.50f, 0.60f, 0.5f, 0.0f, 2.0f, 1.0f, 1.2f, 0.8f, 0.8f)
        },
        { // PAD
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 2.5f,  6.0f, 1.5f, 0.7f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.30f, 0.5f, 0.00f, 3.5f,  8.0f, 2.0f, 0.6f, 0.8f),
            mk (TRI,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.00f, 2.0f,  6.0f, 1.5f, 0.8f, 0.8f),
            mk (SAW,   PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.4f, 0.15f, 2.5f,  6.0f, 1.5f, 0.7f, 0.5f),
            mk (SAW,   SAW,   PULSE, 2.0f, 0.5f, 0.40f, 0.00f, 0.5f, 0.00f, 3.0f, 10.0f, 2.0f, 0.8f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.5f, 0.5f, 0.40f, 0.00f, 0.5f, 0.00f, 3.0f,  6.0f, 1.8f, 0.7f, 0.8f),
            mk (SINE,  SAW,   SINE,  1.0f, 0.5f, 0.60f, 0.20f, 0.5f, 0.00f, 2.0f,  4.0f, 1.5f, 1.0f, 0.8f),
            mk (SAW,   SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.50f, 0.5f, 0.10f, 4.0f, 12.0f, 2.5f, 0.5f, 0.3f),
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.3f, 0.25f, 3.0f,  6.0f, 1.5f, 0.7f, 0.6f)
        },
        { // PWM
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.35f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.15f, 1.0f, 1.0f, 1.0f, 1.0f, 0.4f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.3f, 0.25f, 1.0f, 1.0f, 1.0f, 1.0f, 1.5f),
            mk (PULSE, SAW,   PULSE, 1.0f, 0.5f, 0.40f, 0.00f, 0.5f, 0.40f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.30f, 0.5f, 0.35f, 1.0f, 1.0f, 1.0f, 1.0f, 0.6f),
            mk (PULSE, PULSE, PULSE, 2.0f, 0.5f, 0.40f, 0.00f, 0.5f, 0.30f, 1.0f, 1.0f, 1.0f, 1.0f, 1.2f),
            mk (PULSE, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.45f, 2.0f, 1.0f, 1.0f, 1.0f, 0.3f),
            mk (PULSE, TRI,   PULSE, 1.0f, 0.5f, 0.50f, 0.00f, 0.5f, 0.35f, 1.0f, 1.0f, 1.0f, 1.0f, 2.5f),
            mk (PULSE, PULSE, PULSE, 0.5f, 0.5f, 0.50f, 0.40f, 0.4f, 0.35f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f)
        }
    };

    constexpr Patch kStrings[9] =
    {
        mk (SAW,   SAW,  SAW,  1.0f, 0.997f, 0.50f, 0.40f, 0.5f, 0.0f, 2.0f,  3.0f, 1.5f, 0.8f, 0.8f),
        mk (SAW,   SAW,  SAW,  2.0f, 1.004f, 0.40f, 0.40f, 0.5f, 0.0f, 1.5f,  2.0f, 1.2f, 1.2f, 0.8f),
        mk (SAW,   SAW,  SAW,  0.5f, 0.998f, 0.60f, 0.40f, 0.5f, 0.0f, 2.0f,  4.0f, 1.5f, 0.6f, 0.8f),
        mk (SAW,   SAW,  SAW,  1.0f, 0.995f, 0.50f, 0.50f, 0.5f, 0.0f, 3.0f, 10.0f, 2.5f, 0.7f, 0.8f),
        mk (PULSE, SAW,  SAW,  1.0f, 1.003f, 0.50f, 0.40f, 0.4f, 0.0f, 2.0f,  3.0f, 1.5f, 0.9f, 0.8f),
        mk (TRI,   SAW,  SAW,  1.0f, 0.997f, 0.50f, 0.40f, 0.5f, 0.0f, 2.0f,  3.0f, 1.5f, 0.7f, 0.8f),
        mk (SAW,   SAW,  SAW,  2.0f, 0.5f,   0.40f, 0.40f, 0.5f, 0.0f, 2.0f,  3.0f, 1.5f, 1.0f, 0.8f),
        mk (SAW,   SAW,  SAW,  1.0f, 0.990f, 0.55f, 0.55f, 0.5f, 0.0f, 4.0f,  5.0f, 2.0f, 0.8f, 0.8f),
        mk (TRI,   TRI,  SINE, 1.0f, 2.0f,   0.50f, 0.30f, 0.5f, 0.0f, 2.5f,  6.0f, 2.0f, 0.9f, 0.8f)
    };

    constexpr Patch kSeqPatch = mk (SAW, PULSE, PULSE, 1.0f, 0.5f, 0.50f, 0.25f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f);

    // Piano / teclas eléctricas: síntesis FM de 2 operadores + capa extra
    struct PianoPatch { float ratio, idx0, idxMin, idxTau, ampTau, sustain, layer, layerRatio; };
    constexpr PianoPatch kPiano[9] =
    {
        { 1.0f, 2.0f, 0.2f, 0.30f, 1.4f, 0.08f, 0.20f, 2.0f   },   // 1 Grand
        { 1.0f, 3.0f, 0.3f, 0.45f, 2.4f, 0.25f, 0.35f, 2.0f   },   // 2 Rhodes
        { 2.0f, 3.5f, 0.5f, 0.20f, 1.2f, 0.20f, 0.25f, 3.0f   },   // 3 Wurlitzer
        { 3.5f, 2.5f, 0.1f, 0.50f, 2.0f, 0.05f, 0.30f, 4.0f   },   // 4 Campana
        { 1.0f, 4.5f, 1.0f, 0.08f, 0.35f, 0.05f, 0.40f, 3.0f  },   // 5 Clavinet
        { 1.0f, 2.4f, 0.3f, 0.30f, 1.2f, 0.10f, 0.50f, 1.008f },   // 6 Honky-tonk
        { 1.0f, 1.2f, 0.1f, 0.60f, 3.5f, 0.35f, 0.20f, 2.0f   },   // 7 Suave largo
        { 4.0f, 1.5f, 0.0f, 0.06f, 0.45f, 0.00f, 0.30f, 2.0f  },   // 8 Marimba
        { 5.0f, 2.8f, 0.3f, 0.70f, 2.8f, 0.30f, 0.30f, 2.0f   }    // 9 Cristal
    };

    // Órgano: 8 tiradores [16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1'] (0-8),
    // percusión (clic de 4') y vibrato en cents
    struct OrganPatch { int d[8]; float perc, vibCents; };
    constexpr OrganPatch kOrgan[9] =
    {
        { { 8, 8, 8, 0, 0, 0, 0, 0 }, 0.8f, 0.0f },    // 1 Jazz
        { { 8, 8, 8, 8, 0, 0, 0, 0 }, 0.0f, 0.0f },    // 2 Gospel
        { { 8, 8, 8, 8, 8, 8, 8, 8 }, 0.0f, 0.0f },    // 3 Pleno
        { { 0, 0, 8, 0, 0, 4, 0, 0 }, 0.0f, 0.0f },    // 4 Flauta
        { { 0, 0, 6, 4, 0, 0, 0, 0 }, 0.0f, 0.0f },    // 5 Suave
        { { 8, 8, 6, 0, 0, 0, 0, 0 }, 0.6f, 0.0f },    // 6 Rock
        { { 0, 0, 8, 8, 8, 8, 8, 8 }, 0.0f, 0.0f },    // 7 Brillante
        { { 8, 0, 8, 8, 0, 8, 0, 0 }, 0.0f, 0.0f },    // 8 Iglesia
        { { 8, 8, 8, 8, 0, 0, 0, 0 }, 0.0f, 14.0f }    // 9 Leslie (vibrato)
    };
    constexpr int kOrganHarm[8] = { 1, 3, 2, 4, 6, 8, 10, 16 };   // armónicos de f/2

    // Secuencias: cada paso = desplazamiento en semitonos y puerta
    struct SeqPattern { int len, div; int semis[16]; int gate[16]; };
    constexpr SeqPattern kSeq[9] =
    {
        { 8, 2,  { 0, 0, 0, 0, 0, 0, 0, 0 },                                   { 1, 1, 1, 1, 1, 1, 1, 1 } },                          // 1 Pulso 1/8
        { 16, 1, { 0 },                                                          { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },   // 2 Pulso 1/16
        { 8, 2,  { 0, 12, 0, 12, 0, 12, 0, 12 },                               { 1, 1, 1, 1, 1, 1, 1, 1 } },                          // 3 Octavas
        { 8, 2,  { 0, 7, 12, 7, 0, 7, 12, 7 },                                 { 1, 1, 1, 1, 1, 1, 1, 1 } },                          // 4 Arpegio de quinta
        { 8, 1,  { 0, 7, 12, 19, 24, 19, 12, 7 },                              { 1, 1, 1, 1, 1, 1, 1, 1 } },                          // 5 Ascenso rápido
        { 16, 1, { 0 },                                                          { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0 } },   // 6 Trance gate
        { 4, 3,  { 0, 0, 12, 7 },                                              { 1, 1, 1, 1 } },                                      // 7 Corchea con puntillo
        { 8, 2,  { 12, 7, 0, -12, 12, 7, 0, -12 },                             { 1, 1, 1, 1, 1, 1, 1, 1 } },                          // 8 Descendente
        { 16, 1, { 0, 12, 7, 0, 19, 7, 12, 0, 0, 7, 12, 5, 7, 12, 0, -5 },     { 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1 } }    // 9 Caos
    };
}

SynthGuitarProcessor::SynthGuitarProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout SynthGuitarProcessor::createLayout()
{
    using namespace juce;
    using PID = ParameterID;
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterChoice> (PID { "input", 1 }, "Input",
           StringArray { "Input 1", "Input 2", "Input 1+2" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "voices", 1 }, "Voices",
           StringArray { "Mono (low latency)", "Poly (6 voices)" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "mode", 1 }, "Mode",
           StringArray { "Lead", "Square", "Sub Oct", "Pad", "PWM", "Piano", "Strings", "Organ", "Sequence" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "variation", 1 }, "Variation",
           StringArray { "1", "2", "3", "4", "5", "6", "7", "8", "9" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "octave", 1 }, "Octave",
           StringArray { "-1", "0", "+1" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (PID { "sens", 1 }, "Sensitivity",
           NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "detune", 1 }, "Detune (cents)",
           NormalisableRange<float> (0.0f, 50.0f), 8.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "cutoff", 1 }, "Cutoff",
           NormalisableRange<float> (80.0f, 12000.0f, 0.0f, 0.3f), 1800.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "tone", 1 }, "Tone",
           NormalisableRange<float> (400.0f, 16000.0f, 0.0f, 0.35f), 10000.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "res", 1 }, "Resonance",
           NormalisableRange<float> (0.0f, 1.0f), 0.25f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "envamt", 1 }, "Env Amount",
           NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "glide", 1 }, "Glide (ms)",
           NormalisableRange<float> (3.0f, 400.0f, 0.0f, 0.5f), 40.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "attack", 1 }, "Attack (ms)",
           NormalisableRange<float> (1.0f, 500.0f, 0.0f, 0.4f), 12.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "release", 1 }, "Release (ms)",
           NormalisableRange<float> (5.0f, 2000.0f, 0.0f, 0.4f), 250.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "tempo", 1 }, "Tempo (BPM)",
           NormalisableRange<float> (40.0f, 240.0f), 120.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "satamt", 1 }, "Saturation",
           NormalisableRange<float> (0.0f, 1.0f), 0.35f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "dry", 1 }, "Dry Level",
           NormalisableRange<float> (0.0f, 1.0f), 0.3f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "synth", 1 }, "Synth Level",
           NormalisableRange<float> (0.0f, 1.5f), 0.8f));
    l.add (std::make_unique<AudioParameterBool> (PID { "comp", 1 }, "Compressor", false));
    l.add (std::make_unique<AudioParameterBool> (PID { "sat", 1 }, "Saturation On", true));
    l.add (std::make_unique<AudioParameterBool> (PID { "power", 1 }, "Power", true));
    return l;
}

void SynthGuitarProcessor::releaseAllVoices()
{
    for (auto& v : voices) { v.held = false; v.miss = 0; }
    for (auto& p : pend) p = Pending{};
    candCount = 0;
}

void SynthGuitarProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    pitch.prepare (sampleRate);
    polyPitch.prepare (sampleRate / 4.0);
    envF = decAcc = 0.0f; decCount = hop = polyHop = 0;
    gateOpen = false; candCount = 0;
    for (auto& v : voices) v = Voice{};
    for (auto& p : pend) p = Pending{};
    lfo = lfoV = ic1 = ic2 = 0.0f;
    compEnv = 0.0f; compGain = 1.0f; envSlow = 0.0f; onsetCooldown = 0;
    seqStep = 0; seqCount = 0.0; seqAmp = 0.0f;
    tone1 = tone2 = satLp = dcX = dcY = 0.0f;
    powerGain = 1.0f;
}

bool SynthGuitarProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == l.getMainInputChannelSet();
}

// ---- Modo mono: una sola voz, con confirmación de saltos de octava ----
void SynthGuitarProcessor::updateMono (float f, float octMul)
{
    auto& v = voices[0];
    if (! v.active || std::abs (std::log2 (f / rawTarget)) < 0.8f)
    {
        rawTarget = f; candCount = 0;
    }
    else if (candCount > 0 && std::abs (std::log2 (f / cand)) < 0.1f)
    {
        rawTarget = f; candCount = 0;   // salto de octava confirmado
    }
    else { cand = f; candCount = 1; }

    const float newTarget = rawTarget * octMul;
    if (! v.active || centsBetween (newTarget, v.target) > 70.0f) v.age = 0.0f;   // nota nueva
    v.target = newTarget;
    if (! v.active) { v.freq = v.target; v.env = 0.0f; v.active = true; }
    v.held = true;
    v.miss = 0;
}

// ---- Modo poly: asigna las notas detectadas a hasta 6 voces ----
void SynthGuitarProcessor::updatePoly (const float* notes, int n, float octMul)
{
    bool matched[NUM_VOICES] = {};
    bool noteUsed[PolyPitch::MAX_NOTES] = {};

    // 1) Notas que ya suenan: seguir la voz más cercana (< 70 cents)
    for (int i = 0; i < n; ++i)
    {
        const float f = notes[i] * octMul;
        int best = -1; float bestC = 70.0f;
        for (int k = 0; k < NUM_VOICES; ++k)
        {
            if (! voices[(size_t) k].active || matched[k]) continue;
            const float c = centsBetween (f, voices[(size_t) k].target);
            if (c < bestC) { bestC = c; best = k; }
        }
        if (best >= 0)
        {
            auto& v = voices[(size_t) best];
            v.target = f; v.miss = 0; v.held = true;
            matched[best] = true; noteUsed[i] = true;
        }
    }

    // 2) Notas nuevas: se confirman en 2 análisis seguidos (la primera nota entra directo)
    for (auto& p : pend) p.seen = false;
    for (int i = 0; i < n; ++i)
    {
        if (noteUsed[i]) continue;
        const float f = notes[i] * octMul;

        Pending* slot = nullptr;
        for (auto& p : pend)
            if (p.used && centsBetween (f, p.f) < 70.0f) { slot = &p; break; }
        if (slot == nullptr)
            for (auto& p : pend)
                if (! p.used) { slot = &p; slot->used = true; slot->cnt = 0; break; }
        if (slot == nullptr) continue;
        slot->f = f; slot->cnt++; slot->seen = true;

        bool anyHeld = false;
        for (auto& v : voices) anyHeld = anyHeld || (v.active && v.held);

        if (slot->cnt >= 2 || ! anyHeld)
        {
            int freeIdx = -1, quietest = 0;
            for (int k = 0; k < NUM_VOICES; ++k)
            {
                if (! voices[(size_t) k].active) { freeIdx = k; break; }
                if (voices[(size_t) k].env < voices[(size_t) quietest].env) quietest = k;
            }
            const int k = freeIdx >= 0 ? freeIdx : quietest;
            auto& v = voices[(size_t) k];
            if (freeIdx >= 0) v.env = 0.0f;        // si se roba una voz, se conserva su envolvente
            v.active = true; v.held = true; v.miss = 0;
            v.target = f; v.freq = f; v.age = 0.0f;
            matched[k] = true;
            slot->used = false;
        }
    }
    for (auto& p : pend) if (p.used && ! p.seen) p.used = false;

    // 3) Voces cuya nota ya no aparece: se liberan tras 2 análisis sin verla
    for (int k = 0; k < NUM_VOICES; ++k)
        if (voices[(size_t) k].active && ! matched[k] && ++voices[(size_t) k].miss >= 2)
            voices[(size_t) k].held = false;
}

void SynthGuitarProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int nCh = juce::jmin (buf.getNumChannels(), 2);
    const int n = buf.getNumSamples();
    if (nCh == 0) return;

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const int   inSel    = (int) P ("input");
    const bool  poly     = (int) P ("voices") == 1;
    const int   mode     = (int) P ("mode");
    const int   var      = juce::jlimit (0, 8, (int) P ("variation"));
    const float octMul   = std::pow (2.0f, P ("octave") - 1.0f);
    const float sens     = P ("sens");
    const float cents    = P ("detune");
    const float cutoff   = P ("cutoff");
    const float toneHz   = P ("tone");
    const float res      = P ("res");
    const float envAmt   = P ("envamt");
    const float glideMs  = P ("glide");
    float       atkMs    = P ("attack");
    float       relMs    = P ("release");
    const float bpm      = P ("tempo");
    const float satAmt   = P ("satamt");
    const float dryLvl   = P ("dry");
    const float synthLvl = P ("synth");
    const bool  compOn   = P ("comp") > 0.5f;
    const bool  satOn    = P ("sat") > 0.5f;
    const float pwrTgt   = P ("power") > 0.5f ? 1.0f : 0.0f;

    if (poly != lastPoly) { releaseAllVoices(); lastPoly = poly; }

    // Patch activo según modo y variación
    Patch pt = kSeqPatch;
    if (mode >= LEAD && mode <= PWM) pt = kPatches[mode][var];
    else if (mode == STRINGS)        pt = kStrings[var];
    const bool patchMode = (mode != PIANO && mode != ORGAN);
    if (patchMode) { atkMs *= pt.atk; relMs *= pt.rel; }

    const bool isSeq = (mode == SEQ);
    const SeqPattern& pat = kSeq[isSeq ? var : 0];
    const double stepSamples = (double) pat.div * 60.0 / (double) bpm / 4.0 * fs;

    const float fsF = (float) fs;
    const float detRatio = std::pow (2.0f, cents * pt.detMul / 1200.0f);

    // Sensibilidad: umbral de 0.30 (solo púas fuertes) a 0.0004 (casi cualquier señal)
    const float thrOpen  = 0.30f * std::pow (0.0013f, sens);
    const float thrClose = thrOpen * 0.5f;

    const float envAtk   = 1.0f - std::exp (-1.0f / (0.002f * fsF));
    const float envRel   = 1.0f - std::exp (-1.0f / (0.060f * fsF));
    const float slowAtk  = 1.0f - std::exp (-1.0f / (0.030f * fsF));
    const float slowRel  = 1.0f - std::exp (-1.0f / (0.250f * fsF));
    const float glideC   = 1.0f - std::exp (-1.0f / (glideMs * 0.001f * fsF));
    const float ampAtkC  = 1.0f - std::exp (-1.0f / (atkMs * 0.001f * fsF));
    const float ampRelC  = 1.0f - std::exp (-1.0f / (relMs * 0.001f * fsF));
    const float seqC     = 1.0f - std::exp (-1.0f / (0.004f * fsF));
    const float cAtk     = 1.0f - std::exp (-1.0f / (0.003f * fsF));
    const float cRel     = 1.0f - std::exp (-1.0f / (0.150f * fsF));
    const float cSmooth  = 1.0f - std::exp (-1.0f / (0.002f * fsF));
    const float pwrC     = 1.0f - std::exp (-1.0f / (0.010f * fsF));
    const float toneC    = 1.0f - std::exp (-kTwoPi * juce::jmin (toneHz, 0.45f * fsF) / fsF);
    const float k        = 2.0f - 1.9f * res; // 1/Q

    // Saturación: asimetría (armónicos pares) + curva suave + filtro que quita lo "digital"
    const float satDrive = 1.0f + 11.0f * std::pow (satAmt, 1.6f);
    const float satBias  = 0.18f * satAmt;
    const float satComp  = 1.0f / std::sqrt (satDrive);
    const float satLpHz  = 14000.0f - 9000.0f * satAmt;
    const float satLpC   = 1.0f - std::exp (-kTwoPi * satLpHz / fsF);
    const float satBiasOut = std::tanh (satBias);

    for (int i = 0; i < n; ++i)
    {
        // Selección de entrada (permite usar solo el canal 1 o solo el 2 del ASIO)
        float raw;
        if (nCh == 1 || inSel == 0)  raw = buf.getSample (0, i);
        else if (inSel == 1)         raw = buf.getSample (1, i);
        else                         raw = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));

        // Compresor de entrada (sustain parejo, como el del GR-300)
        const float ar = std::abs (raw);
        compEnv += (ar > compEnv ? cAtk : cRel) * (ar - compEnv);
        float tgtGain = 1.0f;
        if (compOn)
        {
            const float lvl = 20.0f * std::log10 (juce::jmax (compEnv, 1.0e-5f));
            const float over = lvl + 30.0f;                       // umbral -30 dB, relación 4:1
            const float gdb = (over > 0.0f ? -over * 0.75f : 0.0f) + 8.0f;   // +8 dB de ganancia
            tgtGain = std::pow (10.0f, gdb / 20.0f);
        }
        compGain += (tgtGain - compGain) * cSmooth;
        const float in = juce::jlimit (-2.0f, 2.0f, raw * compGain);

        // Seguidor de envolvente + compuerta con histéresis
        const float a = std::abs (in);
        envF += (a > envF ? envAtk : envRel) * (a - envF);
        envSlow += (a > envSlow ? slowAtk : slowRel) * (a - envSlow);
        if (! gateOpen && envF > thrOpen)       gateOpen = true;
        else if (gateOpen && envF < thrClose)   gateOpen = false;

        // Detección de ataque de púa: reinicia piano / percusión de órgano
        if (onsetCooldown > 0) --onsetCooldown;
        else if (gateOpen && envF > 1.8f * envSlow && envF > thrOpen * 2.0f)
        {
            onsetCooldown = (int) (0.08f * fsF);
            if (mode == PIANO || mode == ORGAN)
                for (auto& v : voices) if (v.active && v.held) v.age = 0.0f;
        }

        // Diezmado x4 y análisis de tono
        decAcc += in;
        if (++decCount == 4)
        {
            const float x = decAcc * 0.25f;
            decAcc = 0.0f; decCount = 0;

            if (! poly)
            {
                pitch.push (x);
                if (++hop >= 32)
                {
                    hop = 0;
                    if (gateOpen)
                    {
                        const float f = pitch.detect();
                        if (f > 40.0f && f < 1500.0f) updateMono (f, octMul);
                    }
                }
            }
            else
            {
                polyPitch.push (x);
                if (++polyHop >= 256)            // ~23 ms
                {
                    polyHop = 0;
                    if (gateOpen)
                    {
                        float notes[PolyPitch::MAX_NOTES];
                        const int cnt = polyPitch.analyze (notes);
                        updatePoly (notes, cnt, octMul);
                    }
                }
            }
        }

        // Secuenciador
        float seqMul = 1.0f;
        if (isSeq)
        {
            seqCount += 1.0;
            if (seqCount >= stepSamples) { seqCount -= stepSamples; seqStep = (seqStep + 1) % pat.len; }
            const float phase = (float) (seqCount / stepSamples);
            const float tgt = (pat.gate[seqStep] != 0 && phase < 0.6f) ? 1.0f : 0.0f;
            seqAmp += (tgt - seqAmp) * seqC;
            seqMul = std::exp2 ((float) pat.semis[seqStep] / 12.0f);
        }

        const float sinLfo = std::sin (kTwoPi * lfo);
        const float sinVib = std::sin (kTwoPi * lfoV);

        // Render de voces
        float sum = 0.0f, freqSum = 0.0f;
        int nAct = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;

            v.freq += (v.target - v.freq) * glideC;
            const float tgt = (v.held && gateOpen) ? 1.0f : 0.0f;
            v.env += (tgt - v.env) * (tgt > v.env ? ampAtkC : ampRelC);
            if (v.env < 1.0e-4f && tgt == 0.0f) { v.active = false; v.held = false; continue; }

            const float f = v.freq * seqMul;
            const float dt = juce::jmin (f / fsF, 0.45f);
            float s = 0.0f;

            if (mode == PIANO)
            {
                const auto& pp = kPiano[var];
                const float dtM = juce::jmin (dt * pp.ratio, 0.45f);
                const float dtL = juce::jmin (dt * pp.layerRatio, 0.45f);
                const float idx = pp.idx0 * std::exp (-v.age / pp.idxTau) + pp.idxMin;
                const float m = std::sin (kTwoPi * v.pS);
                s = std::sin (kTwoPi * v.p1 + idx * m)
                    + pp.layer * std::sin (kTwoPi * v.p2 + 0.5f * idx * m);
                s *= 0.55f * (pp.sustain + (1.0f - pp.sustain) * std::exp (-v.age / pp.ampTau));
                advance (v.p1, dt); advance (v.pS, dtM); advance (v.p2, dtL);
            }
            else if (mode == ORGAN)
            {
                const auto& og = kOrgan[var];
                const float vib = 1.0f + og.vibCents * 0.000578f * sinVib;
                const float dtH = juce::jmin (dt * 0.5f * vib, 0.45f);   // fase a f/2
                for (int h = 0; h < 8; ++h)
                    if (og.d[h] > 0)
                        s += ((float) og.d[h] / 8.0f) * std::sin (kTwoPi * (float) kOrganHarm[h] * v.p1);
                s *= 0.28f;
                if (og.perc > 0.0f)
                    s += og.perc * 0.25f * std::exp (-v.age / 0.18f) * std::sin (kTwoPi * 4.0f * v.p1);
                advance (v.p1, dtH);
            }
            else
            {
                const float dtB = juce::jmin (dt * pt.ratioB * detRatio, 0.45f);
                const float dtC = juce::jmin (dt * pt.ratioC, 0.45f);
                const float pwA = juce::jlimit (0.08f, 0.92f, pt.pw + pt.pwm * sinLfo);
                const float pwB = pt.pwm > 0.0f ? 1.0f - pwA : pt.pw;
                s = 0.5f * oscWave (pt.waveA, v.p1, dt, pwA)
                  + pt.mixB * oscWave (pt.waveB, v.p2, dtB, pwB)
                  + pt.mixC * oscWave (pt.waveC, v.pS, dtC, 0.5f);
                advance (v.p1, dt); advance (v.p2, dtB); advance (v.pS, dtC);
            }
            v.age += 1.0f / fsF;

            sum += s * v.env;
            freqSum += v.freq;
            ++nAct;
        }
        lfo += pt.lfoHz / fsF;  if (lfo >= 1.0f) lfo -= 1.0f;
        lfoV += 6.0f / fsF;     if (lfoV >= 1.0f) lfoV -= 1.0f;

        float y = 0.0f;
        if (nAct > 0)
        {
            sum *= 1.0f / std::sqrt ((float) nAct);
            if (isSeq) sum *= seqAmp;

            // Filtro paso-bajo resonante (SVF TPT), compartido (paraphonic)
            const float envShape = juce::jlimit (0.0f, 1.0f, envF * 8.0f);
            float fc = cutoff * (patchMode ? pt.cut : 1.0f) * std::pow (2.0f, envAmt * 4.0f * envShape);
            fc *= std::pow ((freqSum / (float) nAct) / 220.0f, 0.4f);   // seguimiento de teclado
            fc = juce::jlimit (40.0f, 0.45f * fsF, fc);
            const float g  = std::tan (kPi * fc / fsF);
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1, a3 = g * a2;
            const float v3 = sum - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;

            const float dyn = 0.6f + 0.4f * juce::jlimit (0.0f, 1.0f, envF * 6.0f);
            y = std::tanh (v2 * 1.5f) * dyn * 0.6f;
        }
        else
        {
            ic1 = ic2 = 0.0f;
            seqStep = 0; seqCount = 0.0; seqAmp = 0.0f;   // el secuenciador arranca con cada nota nueva
        }

        // Tono: paso-bajo de 2 polos sobre el sintetizador
        tone1 += toneC * (y - tone1);
        tone2 += toneC * (tone1 - tone2);
        y = tone2;

        float out = in * dryLvl + y * synthLvl;

        // Saturación vintage
        if (satOn)
        {
            float x = std::tanh (out * satDrive + satBias) - satBiasOut;
            const float dc = x - dcX + 0.995f * dcY;     // bloqueo de continua
            dcX = x; dcY = dc;
            satLp += satLpC * (dc - satLp);
            out = satLp * satComp;
        }

        // Interruptor general (con rampa para evitar clics)
        powerGain += (pwrTgt - powerGain) * pwrC;
        out *= powerGain;

        for (int ch = 0; ch < nCh; ++ch) buf.setSample (ch, i, out);
    }
}

juce::AudioProcessorEditor* SynthGuitarProcessor::createEditor()
{
    return new SynthGuitarEditor (*this);
}

void SynthGuitarProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SynthGuitarProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynthGuitarProcessor();
}
