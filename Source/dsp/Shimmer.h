#pragma once
// SHIMMER : réverbe à réseau de retards (8 lignes) avec un décaleur de
// hauteur (+12 ou +24 demi-tons) dans la boucle de réinjection.
//  DOSE   : quantité de réverbe mélangée au son.
//  DÉCLIN : durée de la réverbe (0,8 s à 14 s).
//  NAPPE  : quantité d'octave aiguë réinjectée → la nappe « céleste ».
//  TIMBRE : amortissement des aigus dans la boucle.
#include "Primitives.h"
#include <array>

namespace lb
{
struct ShimmerParams
{
    bool plus24 = false;
    float dose = 0.4f;
    float declin = 0.6f;
    float nappe = 0.5f;
    float timbre = 0.5f;
};

class Shimmer
{
public:
    static constexpr int N = 8;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        static const float baseMs[N] = { 31.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f, 79.3f };
        for (int i = 0; i < N; ++i)
        {
            lens[(size_t) i] = baseMs[i] * 0.001f * fs * 1.6f;
            lines[(size_t) i].prepare ((int) (lens[(size_t) i] * 1.1f) + 64);
            modPhase[(size_t) i] = (float) i / (float) N;
        }
        static const float apMs[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < 4; ++i)
        {
            apLen[(size_t) i] = (int) (apMs[i] * 0.001f * fs);
            ap[(size_t) i].prepare (apLen[(size_t) i] + 4);
        }
        preDelay.prepare ((int) (0.03f * fs) + 4);
        shifter.prepare (fs, 90.0f);
        shiftHP.setCutoff (180.0f, fs);
        reset();
        setParams (params);
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& a : ap) a.clear();
        for (auto& d : damp) d.reset();
        preDelay.clear(); shifter.reset(); shiftHP.reset();
        shimmerFb = 0.0f;
    }

    void setParams (const ShimmerParams& p)
    {
        params = p;
        shifter.setRatio (p.plus24 ? 4.0f : 2.0f);
        const float rt60 = 0.8f * std::pow (14.0f / 0.8f, p.declin);
        for (int i = 0; i < N; ++i)
            fb[(size_t) i] = std::pow (10.0f, -3.0f * lens[(size_t) i] / (rt60 * fs));
        const float cutoff = 1800.0f * std::pow (7.0f, p.timbre); // 1,8 → 12,6 kHz
        for (auto& d : damp) d.setCutoff (cutoff, fs);
        nappeAmt = 0.45f * p.nappe * (1.0f - 0.35f * p.declin);
    }

    // entrée mono → sortie stéréo humide (wet) uniquement
    void process (float x, float& outL, float& outR)
    {
        preDelay.push (x);
        float in = preDelay.readInt ((int) (0.02f * fs));

        // diffusion d'entrée : passe-tout en série
        for (int i = 0; i < 4; ++i)
        {
            const float d = ap[(size_t) i].readInt (apLen[(size_t) i]);
            const float v = in + 0.62f * d;
            ap[(size_t) i].push (v);
            in = d - 0.62f * v;
        }

        // lecture des 8 lignes (légère modulation pour adoucir)
        std::array<float, N> s {};
        for (int i = 0; i < N; ++i)
        {
            auto& ph = modPhase[(size_t) i];
            ph += (0.13f + 0.05f * (float) i) / fs;
            if (ph >= 1.0f) ph -= 1.0f;
            const float mod = 6.0f * std::sin (2.0f * kPi * ph);
            s[(size_t) i] = damp[(size_t) i].process (lines[(size_t) i].read (lens[(size_t) i] + mod));
        }

        // matrice de Householder : mélange sans perte d'énergie
        float sum = 0.0f;
        for (float v : s) sum += v;
        const float k = 2.0f / (float) N * sum;

        // shimmer : la sortie passe dans le décaleur (+12/+24) et revient dans la boucle
        const float tap = 0.5f * (s[0] + s[3] - s[5] + s[6]);
        const float shifted = shiftHP.process (shifter.process (tap));
        shimmerFb = std::tanh (shifted * nappeAmt);

        for (int i = 0; i < N; ++i)
        {
            const float sign = (i & 1) ? -1.0f : 1.0f;
            const float v = (s[(size_t) i] - k) * fb[(size_t) i] + 0.35f * in + 0.25f * sign * shimmerFb;
            lines[(size_t) i].push (std::clamp (v, -4.0f, 4.0f));
        }

        outL = 1.6f * (s[0] - s[2] + s[4] + s[7] * 0.5f);
        outR = 1.6f * (s[1] + s[3] - s[5] + s[6] * 0.5f);
    }

private:
    float fs = 48000.0f;
    ShimmerParams params;
    std::array<DelayLine, N> lines;
    std::array<float, N> lens {}, fb {}, modPhase {};
    std::array<OnePoleLP, N> damp;
    std::array<DelayLine, 4> ap;
    std::array<int, 4> apLen {};
    DelayLine preDelay;
    GranularShifter shifter;
    OnePoleHP shiftHP;
    float shimmerFb = 0.0f, nappeAmt = 0.3f;
};
} // namespace lb
