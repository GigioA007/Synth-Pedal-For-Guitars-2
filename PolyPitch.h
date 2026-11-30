#pragma once
// Detector de tono polifónico (hasta 6 notas) basado en FFT + saliencia armónica
// con cancelación iterativa. Sin dependencias de JUCE.
#include <algorithm>
#include <cmath>
#include <vector>

class PolyPitch
{
public:
    static constexpr int L = 2048;      // ventana de análisis (muestras diezmadas)
    static constexpr int NFFT = 8192;   // FFT con zero-padding x4
    static constexpr int MAX_NOTES = 6;

    PolyPitch()
        : ring (L, 0.0f), win (L), re (NFFT), im (NFFT), mag (NFFT / 2 + 1),
          cosT (NFFT / 2), sinT (NFFT / 2)
    {
        const double pi = 3.14159265358979323846;
        for (int i = 0; i < L; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / L));
        for (int k = 0; k < NFFT / 2; ++k)
        {
            cosT[(size_t) k] = (float) std::cos (-2.0 * pi * k / NFFT);
            sinT[(size_t) k] = (float) std::sin (-2.0 * pi * k / NFFT);
        }
    }

    void prepare (double fsDecimated)
    {
        fs = fsDecimated;
        binHz = fs / NFFT;
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos = 0;
    }

    void push (float x) { ring[(size_t) pos] = x; pos = (pos + 1) % L; }

    // Devuelve el número de notas detectadas y rellena freqs[] (Hz).
    int analyze (float* freqs, int maxNotes = MAX_NOTES)
    {
        for (int i = 0; i < L; ++i)
        {
            re[(size_t) i] = ring[(size_t) ((pos + i) % L)] * win[(size_t) i];
            im[(size_t) i] = 0.0f;
        }
        for (int i = L; i < NFFT; ++i) { re[(size_t) i] = 0.0f; im[(size_t) i] = 0.0f; }
        fft();

        float maxMag = 0.0f;
        for (int k = 0; k <= NFFT / 2; ++k)
        {
            mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
            maxMag = std::max (maxMag, mag[(size_t) k]);
        }
        if (maxMag < 1.0e-3f) return 0;

        const double nyq = fs * 0.5;
        int count = 0;
        float firstScore = 0.0f;

        while (count < std::min (maxNotes, MAX_NOTES))
        {
            float best = 0.0f, bestF = 0.0f;
            float scores[100] = {};
            int bestMidi = -1;
            for (int midi = 40; midi <= 88; ++midi)          // E2 .. E6
            {
                const double f0 = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                if (f0 > nyq * 0.45) break;
                if (peakMag (f0, 0.015) < 0.08f * maxMag) continue;  // exige fundamental presente
                float s = 0.0f;
                for (int h = 1; h <= 6; ++h)
                {
                    const double fh = f0 * h;
                    if (fh > nyq * 0.9) break;
                    s += peakMag (fh, 0.015) / std::sqrt ((float) h);
                }
                scores[midi] = s;
                if (s > best) { best = s; bestF = (float) f0; bestMidi = midi; }
            }
            // Evita errores de octava hacia arriba: si la octava inferior es casi igual de buena, se prefiere
            if (bestMidi - 12 >= 40 && scores[bestMidi - 12] >= 0.75f * best)
            {
                bestMidi -= 12;
                best = scores[bestMidi];
                bestF = (float) (440.0 * std::pow (2.0, (bestMidi - 69) / 12.0));
            }

            if (bestF <= 0.0f) break;
            if (count == 0) firstScore = best;
            else if (best < 0.30f * firstScore) break;

            freqs[count++] = refine (bestF);

            for (int h = 1; h <= 8; ++h)                      // cancela sus armónicos
            {
                const double fh = (double) freqs[count - 1] * h;
                if (fh > nyq) break;
                const double half = std::max (0.025 * fh, 6.0);
                const int lo = std::max (0, (int) std::floor ((fh - half) / binHz));
                const int hi = std::min (NFFT / 2, (int) std::ceil ((fh + half) / binHz));
                for (int k = lo; k <= hi; ++k) mag[(size_t) k] = 0.0f;
            }
        }
        return count;
    }

private:
    float peakMag (double f, double tolRel) const
    {
        const int lo = std::max (1, (int) std::floor (f * (1.0 - tolRel) / binHz));
        const int hi = std::min (NFFT / 2 - 1, (int) std::ceil (f * (1.0 + tolRel) / binHz));
        float m = 0.0f;
        for (int k = lo; k <= hi; ++k) m = std::max (m, mag[(size_t) k]);
        return m;
    }

    float refine (float f) const   // interpolación parabólica del pico de la fundamental
    {
        const int lo = std::max (1, (int) std::floor (f * 0.985 / binHz));
        const int hi = std::min (NFFT / 2 - 2, (int) std::ceil (f * 1.015 / binHz));
        int kb = lo;
        for (int k = lo; k <= hi; ++k) if (mag[(size_t) k] > mag[(size_t) kb]) kb = k;
        if (kb <= 1 || kb >= NFFT / 2 - 2) return f;
        const float a = mag[(size_t) kb - 1], b = mag[(size_t) kb], c = mag[(size_t) kb + 1];
        const float den = a - 2.0f * b + c;
        const float d = std::abs (den) > 1e-12f ? 0.5f * (a - c) / den : 0.0f;
        const float out = (float) ((kb + d) * binHz);
        return (std::abs (out / f - 1.0f) < 0.03f) ? out : f;
    }

    void fft()
    {
        float* r = re.data(); float* m = im.data();
        for (int i = 1, j = 0; i < NFFT; ++i)
        {
            int bit = NFFT >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap (r[i], r[j]); std::swap (m[i], m[j]); }
        }
        for (int len = 2; len <= NFFT; len <<= 1)
        {
            const int half = len / 2, step = NFFT / len;
            for (int i = 0; i < NFFT; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = cosT[(size_t) (j * step)], wi = sinT[(size_t) (j * step)];
                    const int a = i + j, b = i + j + half;
                    const float vr = r[b] * wr - m[b] * wi;
                    const float vi = r[b] * wi + m[b] * wr;
                    r[b] = r[a] - vr; m[b] = m[a] - vi;
                    r[a] += vr;       m[a] += vi;
                }
        }
    }

    std::vector<float> ring, win, re, im, mag, cosT, sinT;
    int pos = 0;
    double fs = 11025.0, binHz = 11025.0 / NFFT;
};
