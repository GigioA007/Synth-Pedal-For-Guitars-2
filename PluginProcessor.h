#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>
#include "PolyPitch.h"

// Detector de tono monofónico YIN sobre señal diezmada x4 (~11 kHz). Baja latencia.
class PitchTracker
{
public:
    static constexpr int W = 384;        // ventana de integración
    static constexpr int TAU_MAX = 256;  // periodo máximo (~43 Hz a 11 kHz)
    static constexpr int N = W + TAU_MAX;

    void prepare (double hostSampleRate) { fsDec = hostSampleRate / 4.0; reset(); }
    void reset() { ring.fill (0.0f); pos = 0; }
    void push (float x) { ring[(size_t) pos] = x; pos = (pos + 1) % N; }

    // Devuelve la frecuencia en Hz, o 0 si no hay tono claro.
    float detect()
    {
        for (int i = 0; i < N; ++i)
            lin[(size_t) i] = ring[(size_t) ((pos + i) % N)];

        cmnd[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau < TAU_MAX; ++tau)
        {
            double d = 0.0;
            for (int j = 0; j < W; ++j)
            {
                const float diff = lin[(size_t) j] - lin[(size_t) (j + tau)];
                d += (double) diff * diff;
            }
            running += d;
            cmnd[(size_t) tau] = running > 1e-12 ? (float) (d * tau / running) : 1.0f;
        }

        int est = -1;
        for (int tau = 8; tau < TAU_MAX - 1; ++tau)
        {
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < TAU_MAX - 1 && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                    ++tau;
                est = tau;
                break;
            }
        }
        if (est < 0) return 0.0f;

        const float s0 = cmnd[(size_t) est - 1], s1 = cmnd[(size_t) est], s2 = cmnd[(size_t) est + 1];
        const float den = s0 - 2.0f * s1 + s2;
        const float shift = std::abs (den) > 1e-9f ? 0.5f * (s0 - s2) / den : 0.0f;
        return (float) (fsDec / ((double) est + shift));
    }

private:
    std::array<float, N> ring{}, lin{};
    std::array<float, TAU_MAX> cmnd{};
    int pos = 0;
    double fsDec = 11025.0;
};

struct Voice
{
    bool active = false, held = false;
    int miss = 0;
    float freq = 110.0f, target = 110.0f;
    float p1 = 0.0f, p2 = 0.0f, pS = 0.0f, env = 0.0f;
    float age = 0.0f;   // segundos desde el inicio de la nota (piano / órgano)
};

class SynthGuitarProcessor : public juce::AudioProcessor
{
public:
    static constexpr int NUM_VOICES = 6;

    SynthGuitarProcessor();
    ~SynthGuitarProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SynthGuitar"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateMono (float f, float octMul);
    void updatePoly (const float* notes, int n, float octMul);
    void releaseAllVoices();

    PitchTracker pitch;
    PolyPitch polyPitch;
    double fs = 44100.0;

    float envF = 0.0f, decAcc = 0.0f;
    int decCount = 0, hop = 0, polyHop = 0;
    bool gateOpen = false;
    bool lastPoly = false;

    // Lógica monofónica
    float rawTarget = 110.0f, cand = 0.0f;
    int candCount = 0;

    // Candidatos pendientes de confirmación (modo polifónico)
    struct Pending { float f = 0.0f; int cnt = 0; bool used = false, seen = false; };
    std::array<Pending, NUM_VOICES> pend;

    std::array<Voice, NUM_VOICES> voices;
    float lfo = 0.0f, lfoV = 0.0f, ic1 = 0.0f, ic2 = 0.0f;

    // Compresor de entrada (estilo GR-300), detector de ataques, secuenciador
    float compEnv = 0.0f, compGain = 1.0f;
    float envSlow = 0.0f;
    int onsetCooldown = 0;
    int seqStep = 0;
    double seqCount = 0.0;
    float seqAmp = 0.0f;

    // Tono (paso-bajo de 2 polos), saturación y interruptor general
    float tone1 = 0.0f, tone2 = 0.0f;
    float satLp = 0.0f, dcX = 0.0f, dcY = 0.0f;
    float powerGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthGuitarProcessor)
};
