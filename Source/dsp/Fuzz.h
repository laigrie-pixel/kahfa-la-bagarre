#pragma once
// FUZZ « haute tension ».
//  - ARC   : écrêtage quasi carré, asymétrique, très tranchant (esprit plasma).
//  - CRADE : fuzz redressée, plus baveuse, avec une octave haute dans le grain.
//  CRACHAT : gate. Bas = coupe juste le souffle entre les notes.
//            Haut = la fuzz se coupe et crachote quand la note s'éteint.
// La classe tourne à la fréquence suréchantillonnée (voir PluginProcessor).
#include "Primitives.h"

namespace lb
{
struct FuzzParams
{
    bool crade = false;
    float gain = 0.75f;     // 0..1
    float crachat = 0.3f;   // 0..1
    float timbre = 0.55f;   // 0 = sombre, 1 = brillant
    float volume = 0.6f;    // 0..1
};

class Fuzz
{
public:
    void prepare (float oversampledRate)
    {
        fs = oversampledRate;
        inHP.setCutoff (70.0f, fs);
        preLP.setCutoff (6000.0f, fs);
        dcBlock.setCutoff (20.0f, fs);
        env.setTimes (0.5f, 25.0f, fs);
        reset();
        setParams (params);
    }

    void reset()
    {
        inHP.reset(); preLP.reset(); dcBlock.reset(); env.reset();
        toneLP.reset(); toneLP2.reset(); gateGain = 0.0f;
    }

    void setParams (const FuzzParams& p)
    {
        params = p;
        drive = dbToGain (6.0f + 54.0f * p.gain);
        // seuil du gate : -80 dB (léger) à -16 dB (très crachotant)
        threshold = dbToGain (-80.0f + 64.0f * p.crachat);
        // à partir de la moitié, on « affame » la fuzz : elle se coupe en hachant
        starve = std::max (0.0f, (p.crachat - 0.5f) * 2.0f);
        // TIMBRE : passe-bas de 900 Hz à 9 kHz
        const float cutoff = 900.0f * std::pow (10.0f, p.timbre);
        toneLP.setCutoff (cutoff, fs);
        toneLP2.setCutoff (std::min (cutoff * 1.6f, 16000.0f), fs);
        outGain = dbToGain (-44.0f + 42.0f * p.volume);
        const float closeMs = 18.0f - 15.0f * p.crachat; // plus de crachat = coupure plus sèche
        gateOpen = std::exp (-1.0f / (0.0004f * fs));
        gateClose = std::exp (-1.0f / (0.001f * closeMs * fs));
    }

    float process (float x)
    {
        x = inHP.process (x);
        const float e = env.process (x);

        // gate avec hystérésis
        const float target = e > threshold ? 1.0f : (e < threshold * 0.6f ? 0.0f : gateTarget);
        gateTarget = target;
        const float c = target > gateGain ? gateOpen : gateClose;
        gateGain = target + c * (gateGain - target);

        float v = preLP.process (x) * drive;
        float y;
        if (! params.crade)
        {
            // ARC : polarisation qui se dérobe quand le signal faiblit → crachats
            const float bias = 0.15f + starve * 1.2f * (1.0f - std::min (1.0f, e * 6.0f));
            v += bias;
            y = std::tanh (4.0f * v);
            y = y > 0.0f ? y : 0.55f * y;   // asymétrie
            y = std::clamp (y * 1.15f, -0.9f, 0.9f);
        }
        else
        {
            // CRADE : saturation puis redressement partiel (octave haute dans le grain)
            const float bias = starve * 0.8f * (1.0f - std::min (1.0f, e * 6.0f));
            const float s1 = std::tanh (0.8f * v);
            const float rect = std::abs (s1) * 0.65f + s1 * 0.35f - bias;
            y = 1.7f * std::tanh (2.2f * (rect - 0.3f));
        }
        y = dcBlock.process (y);
        y *= gateGain;
        y = toneLP2.process (toneLP.process (y));
        return y * outGain;
    }

private:
    float fs = 192000.0f;
    FuzzParams params;
    OnePoleHP inHP, dcBlock;
    OnePoleLP preLP, toneLP, toneLP2;
    EnvelopeFollower env;
    float drive = 1.0f, threshold = 0.0f, starve = 0.0f, outGain = 1.0f;
    float gateGain = 0.0f, gateTarget = 0.0f, gateOpen = 0.0f, gateClose = 0.0f;
};
} // namespace lb
