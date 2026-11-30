#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kPi = 3.14159265358979f;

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

    inline void advance (float& ph, float dt)
    {
        ph += dt;
        if (ph >= 1.0f) ph -= 1.0f;
    }

    inline float centsBetween (float a, float b) { return std::abs (1200.0f * std::log2 (a / b)); }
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

    l.add (std::make_unique<AudioParameterChoice> (PID { "voices", 1 }, "Voices",
           StringArray { "Mono (low latency)", "Poly (6 voices)" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "mode", 1 }, "Mode",
           StringArray { "Lead (GR)", "Square", "Sub Oct", "Pad", "PWM" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (PID { "octave", 1 }, "Octave",
           StringArray { "-1", "0", "+1" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (PID { "cutoff", 1 }, "Cutoff",
           NormalisableRange<float> (80.0f, 12000.0f, 0.0f, 0.3f), 1800.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "res", 1 }, "Resonance",
           NormalisableRange<float> (0.0f, 1.0f), 0.25f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "envamt", 1 }, "Env Amount",
           NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "detune", 1 }, "Detune (cents)",
           NormalisableRange<float> (0.0f, 50.0f), 8.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "glide", 1 }, "Glide (ms)",
           NormalisableRange<float> (3.0f, 400.0f, 0.0f, 0.5f), 40.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "sens", 1 }, "Sensitivity",
           NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "attack", 1 }, "Attack (ms)",
           NormalisableRange<float> (1.0f, 500.0f, 0.0f, 0.4f), 12.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "release", 1 }, "Release (ms)",
           NormalisableRange<float> (5.0f, 2000.0f, 0.0f, 0.4f), 250.0f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "dry", 1 }, "Dry Level",
           NormalisableRange<float> (0.0f, 1.0f), 0.3f));
    l.add (std::make_unique<AudioParameterFloat> (PID { "synth", 1 }, "Synth Level",
           NormalisableRange<float> (0.0f, 1.5f), 0.8f));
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
    lfo = ic1 = ic2 = 0.0f;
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

    v.target = rawTarget * octMul;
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
            int free = -1, quietest = 0;
            for (int k = 0; k < NUM_VOICES; ++k)
            {
                if (! voices[(size_t) k].active) { free = k; break; }
                if (voices[(size_t) k].env < voices[(size_t) quietest].env) quietest = k;
            }
            const int k = free >= 0 ? free : quietest;
            auto& v = voices[(size_t) k];
            if (free >= 0) v.env = 0.0f;           // si se roba una voz, se conserva su envolvente
            v.active = true; v.held = true; v.miss = 0;
            v.target = f; v.freq = f;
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

    const bool  poly     = (int) apvts.getRawParameterValue ("voices")->load() == 1;
    const int   mode     = (int) apvts.getRawParameterValue ("mode")->load();
    const float octMul   = std::pow (2.0f, apvts.getRawParameterValue ("octave")->load() - 1.0f);
    const float cutoff   = apvts.getRawParameterValue ("cutoff")->load();
    const float res      = apvts.getRawParameterValue ("res")->load();
    const float envAmt   = apvts.getRawParameterValue ("envamt")->load();
    const float cents    = apvts.getRawParameterValue ("detune")->load();
    const float glideMs  = apvts.getRawParameterValue ("glide")->load();
    const float sens     = apvts.getRawParameterValue ("sens")->load();
    float       atkMs    = apvts.getRawParameterValue ("attack")->load();
    const float relMs    = apvts.getRawParameterValue ("release")->load();
    const float dryLvl   = apvts.getRawParameterValue ("dry")->load();
    const float synthLvl = apvts.getRawParameterValue ("synth")->load();

    if (poly != lastPoly) { releaseAllVoices(); lastPoly = poly; }
    if (mode == 3) atkMs *= 6.0f; // Pad: ataque lento

    const float fsF = (float) fs;
    const float detRatio = std::pow (2.0f, (mode == 3 ? cents * 2.5f : cents) / 1200.0f);
    const float thrOpen  = 0.1f * std::pow (0.01f, sens);
    const float thrClose = thrOpen * 0.4f;

    const float envAtk  = 1.0f - std::exp (-1.0f / (0.002f * fsF));
    const float envRel  = 1.0f - std::exp (-1.0f / (0.060f * fsF));
    const float glideC  = 1.0f - std::exp (-1.0f / (glideMs * 0.001f * fsF));
    const float ampAtkC = 1.0f - std::exp (-1.0f / (atkMs * 0.001f * fsF));
    const float ampRelC = 1.0f - std::exp (-1.0f / (relMs * 0.001f * fsF));
    const float k       = 2.0f - 1.9f * res; // 1/Q

    for (int i = 0; i < n; ++i)
    {
        float in = 0.0f;
        for (int ch = 0; ch < nCh; ++ch) in += buf.getSample (ch, i);
        in /= (float) nCh;

        // Seguidor de envolvente + compuerta con histéresis
        const float a = std::abs (in);
        envF += (a > envF ? envAtk : envRel) * (a - envF);
        if (! gateOpen && envF > thrOpen)       gateOpen = true;
        else if (gateOpen && envF < thrClose)   gateOpen = false;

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

            const float dt  = juce::jmin (v.freq / fsF, 0.45f);
            const float dt2 = juce::jmin (dt * detRatio, 0.45f);
            const float dtS = dt * 0.5f;

            float s = 0.0f;
            switch (mode)
            {
                case 0: s = 0.5f * sawOsc (v.p1, dt) + 0.5f * sawOsc (v.p2, dt2); break;
                case 1: s = 0.45f * sqOsc (v.p1, dt, 0.5f) + 0.45f * sawOsc (v.p2, dt2); break;
                case 2: s = 0.5f * sawOsc (v.p1, dt) + 0.4f * sqOsc (v.pS, dtS, 0.5f); break;
                case 3: s = 0.5f * sawOsc (v.p1, dt) + 0.5f * sawOsc (v.p2, dt2); break;
                default:
                {
                    const float pw = 0.5f + 0.35f * std::sin (2.0f * kPi * lfo);
                    s = 0.5f * sqOsc (v.p1, dt, pw) + 0.5f * sqOsc (v.p2, dt2, 1.0f - pw);
                    break;
                }
            }
            advance (v.p1, dt); advance (v.p2, dt2); advance (v.pS, dtS);

            sum += s * v.env;
            freqSum += v.freq;
            ++nAct;
        }
        lfo += 0.8f / fsF; if (lfo >= 1.0f) lfo -= 1.0f;

        float y = 0.0f;
        if (nAct > 0)
        {
            sum *= 1.0f / std::sqrt ((float) nAct);

            // Filtro paso-bajo resonante (SVF TPT), compartido (paraphonic)
            const float envShape = juce::jlimit (0.0f, 1.0f, envF * 8.0f);
            float fc = cutoff * std::pow (2.0f, envAmt * 4.0f * envShape);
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
        }

        const float out = in * dryLvl + y * synthLvl;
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
