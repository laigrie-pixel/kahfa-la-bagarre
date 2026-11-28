#pragma once
// Chaîne complète de la pédale : OCTAVE → FUZZ → SHIMMER.
// Mono jusqu'au shimmer, stéréo en sortie.
#include <juce_dsp/juce_dsp.h>
#include "Octave.h"
#include "Fuzz.h"
#include "Shimmer.h"

namespace lb
{
struct EngineParams
{
    bool octOn = true, fuzzOn = true, shimOn = true;
    OctaveParams oct;
    FuzzParams fuzz;
    ShimmerParams shim;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = (float) sampleRate;
        maxBlockSize = maxBlock;
        octave.prepare (fs);
        shimmer.prepare (fs);
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing ((size_t) maxBlock);
        fuzz.prepare (fs * 4.0f);
        mono.setSize (1, maxBlock);
        dryCopy.setSize (1, maxBlock);
        for (auto* r : { &octMix, &fuzzMix, &shimMix }) r->prepare (fs, 25.0f);
        reset();
    }

    void reset()
    {
        octave.reset(); fuzz.reset(); shimmer.reset();
        if (oversampler) oversampler->reset();
        octMix.setTarget (params.octOn ? 1.0f : 0.0f, true);
        fuzzMix.setTarget (params.fuzzOn ? 1.0f : 0.0f, true);
        shimMix.setTarget (params.shimOn ? 1.0f : 0.0f, true);
    }

    void setParams (const EngineParams& p)
    {
        params = p;
        octave.setParams (p.oct);
        fuzz.setParams (p.fuzz);
        shimmer.setParams (p.shim);
        octMix.setTarget (p.octOn ? 1.0f : 0.0f);
        fuzzMix.setTarget (p.fuzzOn ? 1.0f : 0.0f);
        shimMix.setTarget (p.shimOn ? 1.0f : 0.0f);
    }

    int getLatencySamples() const { return oversampler ? (int) oversampler->getLatencyInSamples() : 0; }

    // in : mono ; outL/outR : stéréo. n <= maxBlock.
    void process (const float* in, float* outL, float* outR, int n)
    {
        float* m = mono.getWritePointer (0);
        float* d = dryCopy.getWritePointer (0);

        // 1) OCTAVE
        for (int i = 0; i < n; ++i)
        {
            const float x = in[i];
            const float g = octMix.next();
            const float y = octave.process (x); // tourne toujours pour rester prêt
            m[i] = x + g * (y - x);
        }

        // 2) FUZZ (suréchantillonnée x4)
        std::copy (m, m + n, d);
        {
            juce::dsp::AudioBlock<float> block (mono.getArrayOfWritePointers(), 1, (size_t) n);
            auto up = oversampler->processSamplesUp (block);
            float* u = up.getChannelPointer (0);
            const size_t un = up.getNumSamples();
            for (size_t i = 0; i < un; ++i)
                u[i] = fuzz.process (u[i]);
            oversampler->processSamplesDown (block);
        }
        for (int i = 0; i < n; ++i)
        {
            const float g = fuzzMix.next();
            m[i] = d[i] + g * (m[i] - d[i]);
        }

        // 3) SHIMMER (stéréo)
        const float dose = params.shim.dose;
        const float dryG = 1.0f - 0.55f * dose * dose;
        const float wetG = 1.3f * dose;
        for (int i = 0; i < n; ++i)
        {
            float wl, wr;
            shimmer.process (m[i], wl, wr);
            const float g = shimMix.next();
            const float l = m[i] * dryG + wl * wetG;
            const float r = m[i] * dryG + wr * wetG;
            outL[i] = m[i] + g * (l - m[i]);
            outR[i] = m[i] + g * (r - m[i]);
        }

        // sécurité : limiteur doux très tardif contre les pics extrêmes
        for (int i = 0; i < n; ++i)
        {
            outL[i] = softSafety (outL[i]);
            outR[i] = softSafety (outR[i]);
        }
    }

private:
    static float softSafety (float x)
    {
        if (! std::isfinite (x)) return 0.0f;
        const float a = std::abs (x);
        if (a < 0.95f) return x;
        return std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) * 20.0f), x);
    }

    float fs = 48000.0f;
    int maxBlockSize = 512;
    EngineParams params;
    Octave octave;
    Fuzz fuzz;
    Shimmer shimmer;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> mono, dryCopy;
    Ramp octMix, fuzzMix, shimMix;
};
} // namespace lb
