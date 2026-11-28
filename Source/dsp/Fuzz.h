#pragma once
// FUZZ « haute tension ».
//  - ARC   : écrêtage quasi carré, asymétrique, très tranchant (esprit plasma).
//  - CRADE : fuzz redressée, plus baveuse, avec une octave haute dans le grain.
//  CRACHAT : gate. Bas = coupe juste le souffle entre les notes.
//            Haut = la fuzz se coupe et crachote quand la note s'éteint.
// La classe tourne à la fréquence suréchantillonnée (voir PluginProcessor).
#include "Primitives.h"
#include <cstdint>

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
        toneLP.reset(); toneLP2.reset(); gateGain = 0.0f; crackleState = 0.0f; crackleCountdown = 0;
    }

    void setParams (const FuzzParams& p)
    {
        params = p;
        drive = dbToGain (6.0f + 54.0f * p.gain);
        // seuil du gate : -84 dB (léger) à -38 dB (très crachotant), courbe douce
        threshold = dbToGain (-84.0f + 46.0f * std::pow (p.crachat, 1.4f));
        // dernier quart seulement : on « affame » la fuzz, elle se coupe en hachant
        starve = std::max (0.0f, (p.crachat - 0.75f) * 4.0f);
        starve = starve * starve;
        // TIMBRE : passe-bas de 900 Hz à 9 kHz
        const float cutoff = 900.0f * std::pow (10.0f, p.timbre);
        toneLP.setCutoff (cutoff, fs);
        toneLP2.setCutoff (std::min (cutoff * 1.6f, 16000.0f), fs);
        outGain = dbToGain (-44.0f + 42.0f * p.volume + 1.5f * starve); // compense un peu la perte de niveau
        const float closeMs = 6.0f - 5.0f * p.crachat; // coupures sèches = crépitement net
        gateOpen = std::exp (-1.0f / (0.0002f * fs));
        gateClose = std::exp (-1.0f / (0.001f * closeMs * fs));
    }

    float process (float x)
    {
        x = inHP.process (x);
        const float e = env.process (x);

        // gate « plasma » : au-dessus de la zone, ouvert ; en dessous, fermé ;
        // dans la zone de fin de note, il s'ouvre et se ferme au hasard → crépitement.
        float target;
        if (e > threshold * 4.0f)            target = 1.0f;
        else if (e < threshold * 0.25f)      target = 0.0f;
        else
        {
            if (--crackleCountdown <= 0)
            {
                // nouvelle « étincelle » toutes les 1 à 9 ms
                crackleCountdown = (int) ((0.001f + 0.008f * nextRandom()) * fs);
                const float zone = std::clamp ((e - threshold * 0.25f) / (threshold * 3.75f), 0.0f, 1.0f);
                const float prob = std::pow (zone, 0.6f) * (1.0f - 0.5f * params.crachat) + 0.08f * params.crachat;
                crackleState = nextRandom() < prob ? 1.0f : 0.0f;
            }
            target = crackleState;
        }
        const float c = target > gateGain ? gateOpen : gateClose;
        gateGain = target + c * (gateGain - target);

        float v = preLP.process (x) * drive;
        float y;
        if (! params.crade)
        {
            // ARC : polarisation qui se dérobe quand le signal faiblit → crachats
            const float bias = 0.15f + starve * 0.8f * (1.0f - std::min (1.0f, e * 25.0f));
            v += bias;
            y = std::tanh (4.0f * v);
            y = y > 0.0f ? y : 0.55f * y;   // asymétrie
            y = std::clamp (y * 1.15f, -0.9f, 0.9f);
        }
        else
        {
            // CRADE : saturation puis redressement partiel (octave haute dans le grain)
            const float bias = starve * 0.55f * (1.0f - std::min (1.0f, e * 25.0f));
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
    float gateGain = 0.0f, gateOpen = 0.0f, gateClose = 0.0f;
    float crackleState = 0.0f;
    int crackleCountdown = 0;
    uint32_t rng = 0x9E3779B9u;
    float nextRandom() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xFFFFFF) / 16777216.0f; }
};
} // namespace lb
