#pragma once
// OCTAVE : −1 / −2 octaves.
//  - MONO : diviseur de fréquence façon pédale analogique (bascules sur
//           les passages à zéro), gros grain, idéal sur des notes seules.
//  - POLY : décaleur granulaire, suit aussi les accords (un peu de latence).
#include "Primitives.h"

namespace lb
{
struct OctaveParams
{
    bool poly = false;
    float sub1 = 0.6f;   // −1 OCT, 0..1
    float sub2 = 0.2f;   // −2 OCT, 0..1
    float sec = 0.8f;    // SEC : son direct, 0..1
    float grave = 0.5f;  // GRAVE : 0 = sourd, 1 = mordant
};

class Octave
{
public:
    void prepare (float sampleRate)
    {
        fs = sampleRate;
        trackLP1.setCutoff (900.0f, fs);
        trackLP2.setCutoff (900.0f, fs);
        trackHP.setCutoff (30.0f, fs);   // bas pour suivre aussi les accordages graves (Do = 65 Hz)
        for (int i = 0; i < 3; ++i) subHP[i].setCutoff (35.0f, fs);
        for (int i = 3; i < 7; ++i) subHP[i].setCutoff (40.0f, fs);
        pitchSmooth = std::exp (-1.0f / (0.04f * fs));
        env.setTimes (2.0f, 60.0f, fs);
        shift1.prepare (fs, 70.0f);
        shift1.setRatio (0.5f);
        shift2.prepare (fs, 100.0f);
        shift2.setRatio (0.25f);
        reset();
    }

    void reset()
    {
        trackLP1.reset(); trackLP2.reset(); trackHP.reset(); env.reset();
        shift1.reset(); shift2.reset();
        for (auto& f : toneLP) f.reset();
        for (auto& f : toneLP2) f.reset();
        for (auto& f : subHP) f.reset();
        ff1 = ff2 = 1.0f; armed = true;
        sinceCross = 0; period = 0.0f; lowComp = 1.0f;
    }

    void setParams (const OctaveParams& p)
    {
        params = p;
        // GRAVE : de 180 Hz (très sourd) à 2,5 kHz (mordant)
        const float cutoff = 180.0f * std::pow (2.5f / 0.18f, p.grave);
        for (auto& f : toneLP) f.setCutoff (cutoff, fs);
        for (auto& f : toneLP2) f.setCutoff (cutoff * 1.3f, fs);
    }

    float process (float x)
    {
        // détection de la fondamentale (toujours active : sert au MONO et
        // à la compensation des notes graves dans les deux modes)
        const float t = trackLP2.process (trackLP1.process (trackHP.process (x)));
        const float e = env.process (x);
        const float hyst = 0.08f * e + 1.0e-5f;
        bool cross = false;
        ++sinceCross;
        if (armed && t > hyst)
        {
            armed = false;
            cross = true;
        }
        else if (! armed && t < -hyst)
        {
            armed = true;
        }
        if (cross)
        {
            // période mesurée entre deux passages, gardée si plausible (30–1200 Hz)
            const float per = (float) sinceCross;
            if (per > fs / 1200.0f && per < fs / 30.0f)
                period = period <= 0.0f ? per : 0.7f * period + 0.3f * per;
            sinceCross = 0;
        }

        // Compensation des notes graves : plus la note jouée est basse, plus
        // l'octave se fait discrète. Mi grave standard (82 Hz) ≈ intact,
        // Do grave (65 Hz) ≈ −5 dB sur −1 OCT, encore plus sur −2 OCT.
        float target = 1.0f;
        if (period > 0.0f && e > 0.002f)
        {
            const float f0 = fs / period;
            target = std::clamp (0.4f + 0.6f * (f0 - 58.0f) / (84.0f - 58.0f), 0.4f, 1.0f);
        }
        lowComp = target + pitchSmooth * (lowComp - target);

        float o1 = 0.0f, o2 = 0.0f;
        if (params.poly)
        {
            o1 = shift1.process (x);
            o2 = shift2.process (x);
        }
        else
        {
            if (cross)
            {
                ff1 = -ff1;                 // f/2
                if (ff1 > 0.0f) ff2 = -ff2; // f/4
            }
            // carrés divisés, modulés par l'enveloppe du jeu
            const float gate = std::clamp ((e - 0.002f) * 400.0f, 0.0f, 1.0f);
            o1 = ff1 * e * 0.75f * gate;
            o2 = ff2 * e * 0.75f * gate;
        }
        o1 = toneLP2[0].process (toneLP[0].process (o1));
        o2 = toneLP2[1].process (toneLP[1].process (o2));
        // coupe-bas raide vers 35–40 Hz : enlève l'infra-grave qu'on n'entend pas
        // mais qui mange toute la place (16 Hz sur un Do grave en −2 OCT)
        for (int i = 0; i < 3; ++i) o1 = subHP[i].process (o1);
        for (int i = 3; i < 7; ++i) o2 = subHP[i].process (o2);
        const float c1 = lowComp, c2 = lowComp * lowComp;
        return params.sec * x + params.sub1 * 1.4f * c1 * o1 + params.sub2 * 1.4f * c2 * o2;
    }

    // latence approximative du mode POLY (fenêtre moyenne), pour information
    int latencySamples() const { return params.poly ? (int) (0.035f * fs) : 0; }

private:
    float fs = 48000.0f;
    OctaveParams params;
    OnePoleLP trackLP1, trackLP2;
    OnePoleHP trackHP;
    EnvelopeFollower env;
    GranularShifter shift1, shift2;
    OnePoleLP toneLP[2], toneLP2[2];
    OnePoleHP subHP[7];
    float ff1 = 1.0f, ff2 = 1.0f;
    int sinceCross = 0;
    float period = 0.0f, lowComp = 1.0f, pitchSmooth = 0.0f;
    bool armed = true;
};
} // namespace lb
