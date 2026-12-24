// Demos of the Echocord Super 62 engine alone (no plugin yet): render_echosuper <in: raw float mono 96 kHz> <out dir>, writes raw float stereo 96 kHz
#include "../Source/dsp/EchoSuper.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
using namespace decade;
int main (int argc, char** argv)
{
    std::vector<float> in; { FILE* f = fopen (argv[1], "rb"); float b[4096]; size_t n; while ((n = fread (b, 4, 4096, f)) > 0) in.insert (in.end(), b, b + n); fclose (f); }
    using P = EchoSuper::Params; const double fs = 96000; const int only = argc > 3 ? atoi (argv[3]) : -1;
    struct Scene { const char* name; P p; std::function<void (P&, double)> move; };
    auto mk = [] (int heads, bool rev, bool presto, double str, double dur, double tone) { P p; p.volume = .5; p.tone = .55; for (int k = 0; k < 3; ++k) p.head[k] = heads >> k & 1; p.reverb = rev; p.presto = presto; p.strength = str; p.duration = dur; p.echoTone = tone; p.wow = .2; p.wear = .1; p.hiss = .15; return p; };
    std::vector<Scene> sc {
        { "01_echo1_presto", mk (1, false, true, .7, .2, .9), {} },
        { "02_echo3_presto_repeats", mk (4, false, true, .65, .75, .8), {} },
        { "03_echo3_adagio", mk (4, false, false, .6, .6, .8), {} },
        { "04_echo2_and_3", mk (6, false, false, .65, .55, .8), {} },
        { "05_reverb_presto", mk (0, true, true, .75, .6, .8), {} },
        { "06_reverb_adagio", mk (0, true, false, .75, .8, .6), {} },
        { "07_hot_valves", mk (2, false, true, .5, .4, .8), {} },
        { "08_adagio_presto_keys", mk (4, false, true, .8, .8, .8), [] (P& p, double t) { p.presto = std::fmod (t, 3.0) < 1.5; } } };
    sc[6].p.volume = .85;
    for (int i = 0; i < (int) sc.size(); ++i)
    {
        if (only >= 0 && i != only) continue;
        auto& s = sc[(size_t) i]; EchoSuper e; e.set (s.p); e.prepare (fs); std::vector<float> out; double pk = 0, rec = 0; bool ok = true;
        const size_t N = in.size() + (size_t) (4 * fs);
        for (size_t n = 0; n < N; ++n)
        {
            if (n % 32 == 0) { if (s.move) s.move (s.p, (double) n / fs); e.set (s.p); }
            const double x = n < in.size() ? .12 * in[n] : 0.0; double a[2] { x, x }, o[2]; e.process (a, o);
            for (double v : o) { ok = ok && std::isfinite (v); pk = std::max (pk, std::abs (v)); out.push_back ((float) v); }
            rec = std::max (rec, e.recordLevel());
        }
        printf ("%-26s peak %.2f V, record level %.2f, finite %d\n", s.name, pk, rec, ok);
        FILE* f = fopen ((std::string (argv[2]) + "/" + s.name + ".raw").c_str(), "wb"); fwrite (out.data(), 4, out.size(), f); fclose (f);
    }
}
