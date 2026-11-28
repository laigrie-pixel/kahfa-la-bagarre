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
    float sub1 = 0.7f;   // −1 OCT, 0..1
    float sub2 = 0.3f;   // −2 OCT, 0..1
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
        trackHP.setCutoff (60.0f, fs);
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
        ff1 = ff2 = 1.0f; armed = true;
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
        float o1 = 0.0f, o2 = 0.0f;
        if (params.poly)
        {
            o1 = shift1.process (x);
            o2 = shift2.process (x);
        }
        else
        {
            // détection de la fondamentale : filtrage + passages à zéro avec hystérésis
            const float t = trackLP2.process (trackLP1.process (trackHP.process (x)));
            const float e = env.process (x);
            const float hyst = 0.08f * e + 1.0e-5f;
            if (armed && t > hyst)
            {
                armed = false;
                ff1 = -ff1;                 // f/2
                if (ff1 > 0.0f) ff2 = -ff2; // f/4
            }
            else if (! armed && t < -hyst)
            {
                armed = true;
            }
            // carrés divisés, modulés par l'enveloppe du jeu
            const float gate = std::clamp ((e - 0.002f) * 400.0f, 0.0f, 1.0f);
            o1 = ff1 * e * 0.75f * gate;
            o2 = ff2 * e * 0.75f * gate;
        }
        o1 = toneLP2[0].process (toneLP[0].process (o1));
        o2 = toneLP2[1].process (toneLP[1].process (o2));
        return params.sec * x + params.sub1 * 1.4f * o1 + params.sub2 * 1.4f * o2;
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
    float ff1 = 1.0f, ff2 = 1.0f;
    bool armed = true;
};
} // namespace lb
