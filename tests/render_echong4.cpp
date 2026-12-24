// Demos of the Echolette NG 4 engine alone: render_echong4 <in: raw float mono 96 kHz> <out dir> [scene], writes raw float stereo 96 kHz
#include "../Source/dsp/EchoNg4.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
using namespace decade;
int main (int argc, char** argv)
{
    std::vector<float> in; { FILE* f = fopen (argv[1], "rb"); float b[4096]; size_t n; while ((n = fread (b, 4, 4096, f)) > 0) in.insert (in.end(), b, b + n); fclose (f); }
    using P = EchoNg4::Params; const double fs = 96000; const int only = argc > 3 ? atoi (argv[3]) : -1;
    struct Scene { const char* name; P p; double volts; std::function<void (P&, double)> move; };
    auto mk = [] (double a, double b, double c, bool fast, double str, double dur, double tone) { P p; p.head[0] = a; p.head[1] = b; p.head[2] = c; p.fast = fast; p.strength = str; p.duration = dur; p.echoTone = tone; p.wow = .2; p.wear = .1; p.hiss = .15; return p; };
    std::vector<Scene> sc {
        { "01_head2_fast_slapback", mk (0, .8, 0, true, .55, .2, 1), .12, {} },
        { "02_head3_slow", mk (0, 0, .8, false, .5, .9, .9), .12, {} },
        { "03_heads_1_2_3_slow", mk (.5, .6, .8, false, .5, .7, .9), .12, {} },
        { "04_heads_1_2_3_fast_reverb", mk (.6, .7, .9, true, .55, .95, .8), .12, {} },
        { "05_dark_long", mk (0, .5, .8, false, .6, 1, .35), .12, {} },
        { "06_preamp_only", mk (0, 0, 0, true, 0, 0, 1), .5, {} },
        { "07_hot_ef86", mk (0, .8, 0, false, .4, .5, .9), .5, {} },
        { "08_head_pots_move", mk (1, 0, 0, false, .55, .7, .9), .12, [] (P& p, double t) { const double x = std::fmod (t, 6.0) / 2.0; for (int k = 0; k < 3; ++k) p.head[k] = std::max (0.0, 1.0 - std::abs (x - k - .5)); } } };
    for (int i = 0; i < (int) sc.size(); ++i)
    {
        if (only >= 0 && i != only) continue;
        auto& s = sc[(size_t) i]; EchoNg4 e; e.set (s.p); e.prepare (fs); std::vector<float> out; double pk = 0, rec = 0; bool ok = true; const size_t N = in.size() + (size_t) (4 * fs);
        for (size_t n = 0; n < N; ++n)
        {
            if (n % 32 == 0) { if (s.move) s.move (s.p, (double) n / fs); e.set (s.p); }
            const double x = n < in.size() ? s.volts * in[n] : 0.0; double a[2] { x, x }, o[2]; e.process (a, o);
            for (double v : o) { ok = ok && std::isfinite (v); pk = std::max (pk, std::abs (v)); out.push_back ((float) v); }
            rec = std::max (rec, e.recordLevel());
        }
        printf ("%-28s peak %.2f V, record level %.2f, finite %d\n", s.name, pk, rec, ok);
        FILE* f = fopen ((std::string (argv[2]) + "/" + s.name + ".raw").c_str(), "wb"); fwrite (out.data(), 4, out.size(), f); fclose (f);
    }
}
