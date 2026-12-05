#include "../Source/dsp/Rat.h"
#include "../Source/dsp/CityAmp.h"
#include <cstdio>
#include <vector>
using namespace decade;
// plucked notes (decaying harmonics), RAT -> amp; report sub-40 Hz energy and "smear" (envelope recovery)
int main()
{
    const double fs = 96000;
    for (double d : { -1.0, 0.4, 0.6, 0.8, 1.0 })
    {
        Rat r; r.setParams ({ d, 0.4, 0.5 }); r.prepare (fs);
        CityPreamp pre; pre.prepare (fs); CityPowerAmp pa; pa.prepare (fs); pa.setPresence (0.5); pa.setSag (0.3);
        Biquad lp; lp.setLowPass (fs, 40.0, 0.707);
        const int N = (int) (fs * 4); double sub = 0, tot = 0, ratSub = 0, ratTot = 0, aMax = 0;
        Biquad lp2; lp2.setLowPass (fs, 40.0, 0.707);
        const double notes[] = { 82.4, 110.0, 146.8, 196.0 };
        for (int i = 0; i < N; ++i)
        {
            const int k = i / (int) fs; const double t = (i % (int) fs) / fs, f = notes[k];
            double x = 0; for (int h = 1; h <= 6; ++h) x += std::sin (2 * 3.14159265 * f * h * t) / h * std::exp (-t * (2.0 + h));
            x *= 0.3;
            const double y1 = d < 0 ? x : r.process (x);
            const double y = pa.process (pre.process (y1));
            const double l = lp.process (y), l2 = lp2.process (y1);
            if (i > fs / 2) { sub += l * l; tot += y * y; ratSub += l2 * l2; ratTot += y1 * y1; }
            aMax = std::max (aMax, std::abs (r.stage().nodeVoltage (r.stage().node ("a"))));
        }
        std::printf ("dist %.1f: amp out sub<40Hz %5.1f dB rel   rat out sub<40Hz %5.1f dB rel   max |a| %.0f V\n",
                     d, 10 * std::log10 (sub / tot), 10 * std::log10 (ratSub / ratTot), aMax);
    }
}
