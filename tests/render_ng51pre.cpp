// Demos of the NG 51 preamp alone: render_ng51pre <in: raw float mono 96 kHz> <out dir> [scene], writes raw float stereo 96 kHz
#include "../Source/dsp/Ng51Pre.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
using namespace decade;
int main (int argc, char** argv)
{
    std::vector<float> in; { FILE* f = fopen (argv[1], "rb"); float b[4096]; size_t n; while ((n = fread (b, 4, 4096, f)) > 0) in.insert (in.end(), b, b + n); fclose (f); }
    using P = Ng51Pre::Params; const double fs = 96000; const int only = argc > 3 ? atoi (argv[3]) : -1;
    struct Scene { const char* name; P p; std::function<void (P&, double)> move; };
    std::vector<Scene> sc {
        { "01_clean", { .25, .5, 1, false }, {} },
        { "02_edge", { .7, .55, 1, false }, {} },
        { "03_full", { 1, .6, 1, false }, {} },
        { "04_low_volts", { .8, .55, 1, true }, {} },
        { "05_low_volts_full", { 1, .5, 1, true }, {} },
        { "06_cold_bias", { 1, .5, .1, true }, {} },
        { "07_tone_sweep", { .7, 0, 1, false }, [] (P& p, double t) { p.tone = std::min (1.0, t / 6.0); } },
        { "08_bias_sweep", { .95, .5, 1, true }, [] (P& p, double t) { p.bias = std::max (0.0, 1.0 - t / 6.0); } } };
    for (int i = 0; i < (int) sc.size(); ++i)
    {
        if (only >= 0 && i != only) continue;
        auto& s = sc[(size_t) i]; Ng51Pre e; e.set (s.p); e.prepare (fs); std::vector<float> out; double pk = 0; bool ok = true; const size_t N = in.size() + (size_t) (1 * fs);
        for (size_t n = 0; n < N; ++n)
        {
            if (n % 32 == 0) { if (s.move) s.move (s.p, (double) n / fs); e.set (s.p); }
            const double v = e.process (n < in.size() ? 0.5 * in[n] : 0.0);
            ok = ok && std::isfinite (v); pk = std::max (pk, std::abs (v)); out.push_back ((float) v); out.push_back ((float) v);
        }
        printf ("%-28s peak %.2f V, finite %d\n", s.name, pk, ok);
        FILE* f = fopen ((std::string (argv[2]) + "/" + s.name + ".raw").c_str(), "wb"); fwrite (out.data(), 4, out.size(), f); fclose (f);
    }
}
