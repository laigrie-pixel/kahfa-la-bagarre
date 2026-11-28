#pragma once
// Petites briques DSP partagées par les trois effets de la pédale La Bagarre.
#include <cmath>
#include <vector>
#include <algorithm>

namespace lb
{
constexpr float kPi = 3.14159265358979f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// Filtre passe-bas à un pôle (TPT), stable pour toute fréquence.
struct OnePoleLP
{
    float g = 0.0f, z = 0.0f;
    void setCutoff (float hz, float fs)
    {
        hz = std::clamp (hz, 5.0f, 0.45f * fs);
        const float wc = std::tan (kPi * hz / fs);
        g = wc / (1.0f + wc);
    }
    float process (float x)
    {
        const float v = (x - z) * g;
        const float y = v + z;
        z = y + v;
        return y;
    }
    void reset() { z = 0.0f; }
};

// Passe-haut à un pôle (pour couper le continu et les infra-graves).
struct OnePoleHP
{
    OnePoleLP lp;
    void setCutoff (float hz, float fs) { lp.setCutoff (hz, fs); }
    float process (float x) { return x - lp.process (x); }
    void reset() { lp.reset(); }
};

// Suiveur d'enveloppe à attaque / relâchement séparés.
struct EnvelopeFollower
{
    float att = 0.0f, rel = 0.0f, env = 0.0f;
    void setTimes (float attackMs, float releaseMs, float fs)
    {
        att = std::exp (-1.0f / (0.001f * attackMs * fs));
        rel = std::exp (-1.0f / (0.001f * releaseMs * fs));
    }
    float process (float x)
    {
        const float a = std::abs (x);
        const float c = a > env ? att : rel;
        env = a + c * (env - a);
        return env;
    }
    void reset() { env = 0.0f; }
};

// Ligne à retard circulaire avec lecture interpolée.
struct DelayLine
{
    std::vector<float> buf;
    int w = 0;
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        w = 0;
    }
    void push (float x)
    {
        buf[(size_t) w] = x;
        w = (w + 1) & ((int) buf.size() - 1);
    }
    // delay en échantillons (>= 1), interpolation linéaire.
    float read (float delay) const
    {
        const int mask = (int) buf.size() - 1;
        float r = (float) w - delay;
        while (r < 0.0f) r += (float) buf.size();
        const int i0 = (int) r;
        const float f = r - (float) i0;
        const float a = buf[(size_t) (i0 & mask)];
        const float b = buf[(size_t) ((i0 + 1) & mask)];
        return a + f * (b - a);
    }
    float readInt (int delay) const
    {
        const int mask = (int) buf.size() - 1;
        return buf[(size_t) ((w - delay) & mask)];
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
};

// Décaleur de hauteur granulaire à deux têtes de lecture croisées.
// ratio = 0.5 → une octave plus bas, 2.0 → une octave plus haut.
struct GranularShifter
{
    DelayLine line;
    float window = 2048.0f, phase = 0.0f, ratio = 1.0f;

    void prepare (float fs, float windowMs)
    {
        window = std::max (64.0f, windowMs * 0.001f * fs);
        line.prepare ((int) window * 2 + 8);
        phase = 0.0f;
    }
    void setRatio (float r) { ratio = r; }
    float process (float x)
    {
        line.push (x);
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f;
        p2 -= std::floor (p2);
        const float d1 = 2.0f + phase * window;
        const float d2 = 2.0f + p2 * window;
        // fenêtres en sinus : somme d'énergie constante
        const float g1 = std::sin (kPi * phase);
        const float g2 = std::sin (kPi * p2);
        return line.read (d1) * g1 + line.read (d2) * g2;
    }
    void reset() { line.clear(); phase = 0.0f; }
};

// Rampe linéaire simple pour éviter les clics.
struct Ramp
{
    float cur = 0.0f, target = 0.0f, step = 0.0f;
    int left = 0, len = 1;
    void prepare (float fs, float ms) { len = std::max (1, (int) (fs * ms * 0.001f)); }
    void setTarget (float t, bool instant = false)
    {
        if (instant) { cur = target = t; left = 0; return; }
        if (std::abs (t - target) < 1.0e-9f) return;
        target = t; left = len; step = (target - cur) / (float) len;
    }
    float next()
    {
        if (left > 0) { cur += step; if (--left == 0) cur = target; }
        return cur;
    }
};
} // namespace lb
