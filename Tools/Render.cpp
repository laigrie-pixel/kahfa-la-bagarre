// Outil de test : fabrique une guitare de synthèse (Karplus-Strong),
// la passe dans la pédale et écrit des fichiers WAV à écouter.
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/Presets.h"
#include <random>

static constexpr double kFs = 48000.0;

struct Pluck
{
    std::vector<float> buf; size_t pos = 0; float damp = 0.996f; float prev = 0.0f;
    void start (float hz, float amp, float dampF, std::mt19937& rng)
    {
        buf.assign ((size_t) (kFs / hz), 0.0f); pos = 0; damp = dampF; prev = 0.0f;
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        float lp = 0.0f;
        for (auto& v : buf) { lp = 0.6f * lp + 0.4f * u (rng); v = lp * amp; }
    }
    float tick()
    {
        if (buf.empty()) return 0.0f;
        const float a = buf[pos];
        const float b = buf[(pos + 1) % buf.size()];
        const float y = damp * 0.5f * (a + b);
        buf[pos] = y; pos = (pos + 1) % buf.size();
        return a;
    }
};

static std::vector<float> makeGuitar (int transpose = 0)
{
    std::mt19937 rng (42);
    const int total = (int) (kFs * 14.0);
    std::vector<float> out ((size_t) total, 0.0f);
    std::vector<Pluck> voices (6);
    struct Ev { double t; int voice; float hz; float amp; float damp; };
    std::vector<Ev> ev;
    auto hz = [transpose] (int midi) { return 440.0f * std::pow (2.0f, (float) (midi + transpose - 69) / 12.0f); };
    // palm mutes sur Mi grave
    for (int k = 0; k < 8; ++k) ev.push_back ({ 0.2 + k * 0.22, 0, hz (40), 0.5f, 0.97f });
    // power chord Mi5 tenu
    ev.push_back ({ 2.1, 0, hz (40), 0.6f, 0.9993f });
    ev.push_back ({ 2.11, 1, hz (47), 0.5f, 0.9993f });
    ev.push_back ({ 2.12, 2, hz (52), 0.45f, 0.9993f });
    // petit riff en notes seules
    const int riff[] = { 57, 55, 52, 50, 52, 55 };
    for (int k = 0; k < 6; ++k) ev.push_back ({ 5.6 + k * 0.38, 3 + (k % 3), hz (riff[k]), 0.45f, 0.9985f });
    // dernière note longue
    ev.push_back ({ 8.2, 3, hz (52), 0.55f, 0.9996f });

    size_t next = 0;
    std::sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.t < b.t; });
    for (int i = 0; i < total; ++i)
    {
        const double t = i / kFs;
        while (next < ev.size() && ev[next].t <= t)
        {
            voices[(size_t) ev[next].voice].start (ev[next].hz, ev[next].amp, ev[next].damp, rng);
            ++next;
        }
        float s = 0.0f;
        for (auto& v : voices) s += v.tick();
        // coupe les cordes avant la fin (silence pour entendre les queues)
        out[(size_t) i] = t < 11.0 ? s * 0.5f : s * 0.5f * (float) std::max (0.0, 1.0 - (t - 11.0) * 20.0);
    }
    return out;
}

static void writeWav (const juce::File& f, const std::vector<float>& l, const std::vector<float>& r)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (
        new juce::FileOutputStream (f), kFs, 2, 24, {}, 0));
    juce::AudioBuffer<float> b (2, (int) l.size());
    b.copyFrom (0, 0, l.data(), (int) l.size());
    b.copyFrom (1, 0, r.data(), (int) r.size());
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void render (const juce::File& dir, const juce::String& name, const lb::EngineParams& p,
                    const std::vector<float>& in)
{
    lb::Engine e;
    const int block = 256;
    e.prepare (kFs, block);
    e.setParams (p);
    e.reset();
    std::vector<float> l (in.size()), r (in.size());
    for (size_t i = 0; i < in.size(); i += block)
    {
        const int n = (int) std::min<size_t> (block, in.size() - i);
        e.process (in.data() + i, l.data() + i, r.data() + i, n);
    }
    float peak = 0.0f; double rms = 0.0; bool bad = false;
    for (size_t i = 0; i < l.size(); ++i)
    {
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) bad = true;
        peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
        rms += l[i] * l[i];
    }
    rms = std::sqrt (rms / (double) l.size());
    std::printf ("%-28s peak %6.1f dBFS  rms %6.1f dBFS %s\n", name.toRawUTF8(),
                 20.0 * std::log10 (peak + 1e-9), 20.0 * std::log10 (rms + 1e-9), bad ? "NaN!" : "");
    writeWav (dir.getChildFile (name + ".wav"), l, r);
}

int main (int argc, char** argv)
{
    juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    dir.createDirectory();
    const auto guitar = makeGuitar();
    const auto guitarDo = makeGuitar (-4);   // accordage en Do (Mi grave → Do grave)
    if (argc > 2 && juce::String (argv[2]) == "octave")
    {
        auto base = lb::EngineParams {};
        base.octOn = true; base.fuzzOn = false; base.shimOn = false;
        for (int poly = 0; poly < 2; ++poly)
        {
            auto q = base; q.oct.poly = poly == 1;
            const juce::String m = poly ? "poly" : "mono";
            render (dir, "oct_" + m + "_standard", q, guitar);
            render (dir, "oct_" + m + "_do", q, guitarDo);
        }
        const auto& pr = lb::factoryPresets()[0];
        render (dir, "preset_bagarre_standard", pr.p, guitar);
        render (dir, "preset_bagarre_do", pr.p, guitarDo);
        return 0;
    }

    lb::EngineParams off; off.octOn = off.fuzzOn = off.shimOn = false;
    render (dir, "00_guitare_seule", off, guitar);

    auto only = [] (bool o, bool f, bool s) { lb::EngineParams p = lb::factoryPresets()[0].p; p.octOn = o; p.fuzzOn = f; p.shimOn = s; return p; };
    auto p = only (true, false, false); p.oct.poly = false; render (dir, "01_octave_mono", p, guitar);
    p.oct.poly = true;                                       render (dir, "02_octave_poly", p, guitar);
    p = only (false, true, false); p.fuzz.crachat = 0.15f;   render (dir, "03_fuzz_arc", p, guitar);
    p.fuzz.crachat = 0.9f;                                   render (dir, "04_fuzz_arc_crachat_a_fond", p, guitar);
    p.fuzz.crade = true; p.fuzz.crachat = 0.25f;             render (dir, "05_fuzz_crade", p, guitar);
    p = only (false, false, true); p.shim.dose = 0.6f; p.shim.nappe = 0.7f; render (dir, "06_shimmer_plus12", p, guitar);
    p.shim.plus24 = true;                                    render (dir, "07_shimmer_plus24", p, guitar);

    // CRACHAT avec une guitare à niveau réaliste (micro passif, ~ -18 dBFS crête)
    {
        auto quiet = guitar;
        for (auto& v : quiet) v *= 0.35f;
        for (float c : { 0.2f, 0.5f, 0.71f, 0.85f, 1.0f })
        {
            auto q = only (false, true, false); q.fuzz.crachat = c;
            render (dir, "20_crachat_" + juce::String (juce::roundToInt (c * 100)), q, quiet);
        }
    }

    int k = 10;
    for (auto& pr : lb::factoryPresets())
        render (dir, juce::String (k++) + "_preset_" + juce::String (pr.name).replaceCharacter (' ', '_').replace (".", ""), pr.p, guitar);
    return 0;
}
