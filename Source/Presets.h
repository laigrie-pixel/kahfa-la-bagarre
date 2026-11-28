#pragma once
// Les 4 presets d'usine de la pédale La Bagarre.
#include "dsp/Engine.h"
#include <array>

namespace lb
{
struct Preset
{
    const char* name;
    EngineParams p;
};

inline EngineParams makeParams (bool octOn, bool octPoly, float s1, float s2, float sec, float grave,
                                bool fuzzOn, bool crade, float gain, float crachat, float ftimbre, float vol,
                                bool shimOn, bool plus24, float dose, float declin, float nappe, float stimbre)
{
    EngineParams e;
    e.octOn = octOn;  e.oct = { octPoly, s1, s2, sec, grave };
    e.fuzzOn = fuzzOn; e.fuzz = { crade, gain, crachat, ftimbre, vol };
    e.shimOn = shimOn; e.shim = { plus24, dose, declin, nappe, stimbre };
    return e;
}

inline const std::array<Preset, 4>& factoryPresets()
{
    static const std::array<Preset, 4> presets {{
        // La Bagarre : tout à fond, grosse octave, fuzz qui crache, nappe derrière
        { "LA BAGARRE",        makeParams (true, false, 0.75f, 0.35f, 0.75f, 0.45f,
                                           true, false, 0.85f, 0.45f, 0.55f, 0.6f,
                                           true, false, 0.35f, 0.55f, 0.45f, 0.5f) },
        // Matin qui se lève : clair-obscur, octave poly douce, shimmer large
        { "MATIN QUI SE LEVE", makeParams (true, true, 0.45f, 0.0f, 0.9f, 0.35f,
                                           false, false, 0.5f, 0.2f, 0.5f, 0.6f,
                                           true, false, 0.6f, 0.8f, 0.7f, 0.6f) },
        // Piètres doléances : fuzz crade et sombre, octave grave, peu de réverbe
        { "PIETRES DOLEANCES", makeParams (true, false, 0.6f, 0.6f, 0.6f, 0.25f,
                                           true, true, 0.7f, 0.3f, 0.35f, 0.62f,
                                           true, false, 0.2f, 0.4f, 0.2f, 0.4f) },
        // K.O. technique : fuzz qui se coupe en hachant, shimmer +24 qui monte au ciel
        { "K.O. TECHNIQUE",    makeParams (false, false, 0.5f, 0.3f, 0.8f, 0.5f,
                                           true, false, 0.95f, 0.85f, 0.7f, 0.58f,
                                           true, true, 0.55f, 0.95f, 0.8f, 0.7f) },
    }};
    return presets;
}
} // namespace lb
