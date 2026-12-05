#include "../Source/dsp/Rat.h"
#include "../Source/dsp/CityAmp.h"
#include <cstdio>
using namespace decade;
// a 196 Hz note that starts, holds, stops and restarts: anything below 60 Hz is an artifact (bias wander / thumps)
int main()
{
    const double fs = 96000;
    for (double d : { -1.0, 0.4, 0.6, 0.8, 1.0 })
    {
        Rat r; r.setParams ({ std::max (0.0, d), 0.4, 0.5 }); r.prepare (fs);
        CityPreamp pre; pre.prepare (fs); CityPowerAmp pa; pa.prepare (fs); pa.setPresence (0.5); pa.setSag (0.3); GuitarCab12 cab; cab.prepare (fs); cab.setSize (3);
        Biquad a1, a2, b1, b2; a1.setLowPass (fs, 60, 0.707); a2.setLowPass (fs, 60, 0.707); b1.setLowPass (fs, 60, 0.707); b2.setLowPass (fs, 60, 0.707);
        const int N = (int) (fs * 3); double sub = 0, tot = 0, rs = 0, rt = 0, ss = 0, st = 0;
        for (int i = 0; i < N; ++i)
        {
            const double t = i / fs;
            const double env = (t < 1.0 ? 1.0 : (t < 1.5 ? 0.0 : 1.0)) ;
            const double x = 0.25 * env * std::sin (2 * 3.14159265 * 196 * t);
            const double y1 = d < 0 ? x : r.process (x);
            const double y = cab.process (pa.process (pre.process (y1)));
            const double l = a2.process (a1.process (y)), l2 = b2.process (b1.process (y1));
            if (i > fs / 4) { sub += l * l; tot += y * y; rs += l2 * l2; rt += y1 * y1; }
            if (t > 0.5 && t < 0.98) { ss += l2 * l2; st += y1 * y1; }
        }
        std::printf ("%s %.1f: amp sub<60 %6.1f dB   rat sub<60 %6.1f dB   rat steady sub %6.1f dB\n", d < 0 ? "no rat" : "dist  ", std::max (0.0, d), 10 * std::log10 (sub / tot + 1e-30), 10 * std::log10 (rs / rt + 1e-30), 10 * std::log10 (ss / st + 1e-30));
    }
}
