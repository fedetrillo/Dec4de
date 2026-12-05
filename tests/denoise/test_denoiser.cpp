// Prueba offline del motor: ruido parecido al de la captura (tono 8 kHz + bandas laterales
// + tonos sueltos + ruido blanco) y una "guitarra" sintética.
#include "../../Source/denoise/SpectralDenoiser.h"
#include <cstdio>
#include <random>

static const double SR = 48000.0;

static double goertzelDb (const std::vector<float>& x, size_t a, size_t b, double f)
{
    double w = 2 * M_PI * f / SR, c = 2 * cos (w), s1 = 0, s2 = 0;
    for (size_t i = a; i < b; ++i) { double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
    double p = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 10 * log10 (p / ((b - a) * (b - a)) + 1e-30);
}
static double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i];
    return 10 * log10 (e / (b - a) + 1e-30);
}

int main()
{
    using casa::SpectralDenoiser;
    const int L = SpectralDenoiser::latency();
    int fails = 0;

    // 1) Sin perfil: debe ser transparente (salida = entrada retrasada L muestras)
    {
        SpectralDenoiser d; d.prepare (1);
        std::mt19937 rng (1); std::normal_distribution<float> nd (0, 0.1f);
        const int N = 48000; std::vector<float> in (N), out (N);
        for (auto& v : in) v = nd (rng);
        out = in;
        casa::Params p;
        for (int i = 0; i < N; i += 333) { float* ch[1] = { out.data() + i }; d.process (ch, 1, std::min (333, N - i), p); }
        double maxErr = 0;
        for (int i = L + 4096; i < N; ++i) maxErr = std::max (maxErr, (double) fabs (out[i] - in[i - L]));
        printf ("[1] transparencia sin perfil: error max = %.2e  %s\n", maxErr, maxErr < 1e-4 ? "OK" : "FALLO");
        fails += maxErr >= 1e-4;
    }

    // 2) Ruido + guitarra
    const int secNoise = 3, secMusic = 8;
    const size_t Nn = (size_t) (SR * secNoise), Nm = (size_t) (SR * secMusic), N = Nn + Nm;
    std::vector<float> noise (N), guitar (N, 0.0f);
    std::mt19937 rng (7); std::normal_distribution<float> nd (0, 1);
    for (size_t i = 0; i < N; ++i)
    {
        double t = i / SR;
        double v = 0.0025 * sin (2 * M_PI * 8000 * t)
                 + 0.0010 * sin (2 * M_PI * 7880 * t) + 0.0010 * sin (2 * M_PI * 8120 * t)
                 + 0.0008 * sin (2 * M_PI * 5000 * t) + 0.0006 * sin (2 * M_PI * 16500 * t)
                 + 0.0003 * nd (rng);
        noise[i] = (float) v;
    }
    // Notas: púa cada 1 s en la parte musical, dejando silencios (de 6.5 s a 8 s del tramo musical, nada)
    const double notes[] = { 196.0, 246.9, 293.7, 392.0, 329.6, 220.0 };
    for (int n = 0; n < 6; ++n)
    {
        size_t start = Nn + (size_t) (n * SR);
        for (size_t i = start; i < std::min (N, start + (size_t) (0.9 * SR)); ++i)
        {
            double t = (i - start) / SR, env = exp (-t * 3.0), v = 0;
            for (int h = 1; h <= 30; ++h) v += sin (2 * M_PI * notes[n] * h * t) / (h * 1.2);
            guitar[i] = (float) (0.15 * env * v);
        }
    }
    std::vector<float> in (N), out (N);
    for (size_t i = 0; i < N; ++i) in[i] = noise[i] + guitar[i];
    out = in;

    SpectralDenoiser d; d.prepare (1);
    casa::Params p;
    const int B = 256;
    for (size_t i = 0; i < N; i += B)
    {
        p.learning = i < Nn;      // aprende durante los 3 s de solo ruido
        float* ch[1] = { out.data() + i };
        d.process (ch, 1, (int) std::min<size_t> (B, N - i), p);
    }
    printf ("[2] perfil valido=%d, tonos detectados=%d, frames aprendidos=%ld\n", d.hasProfile(), d.numTones(), d.learnedFrames());

    // Tramo de silencio al final (6.5 s .. 8 s del tramo musical), compensando latencia
    size_t a = Nn + (size_t) (6.6 * SR), b = Nn + (size_t) (7.9 * SR);
    double r8in = goertzelDb (in, a, b, 8000), r8out = goertzelDb (out, a + L, b + L, 8000);
    double rIn = rmsDb (in, a, b), rOut = rmsDb (out, a + L, b + L);
    printf ("[2] silencio: tono 8 kHz %.1f -> %.1f dB (%.1f dB menos)\n", r8in, r8out, r8in - r8out);
    printf ("[2] silencio: ruido total %.1f -> %.1f dB (%.1f dB menos)\n", rIn, rOut, rIn - rOut);
    fails += (r8in - r8out) < 20; fails += (rIn - rOut) < 12;

    // Conservación de la guitarra durante las notas: error relativo frente a la guitarra limpia
    double eG = 0, eErr = 0, eNoiseOrig = 0;
    for (int n = 0; n < 6; ++n)
    {
        size_t s0 = Nn + (size_t) (n * SR) + 2000, s1 = s0 + (size_t) (0.4 * SR);
        for (size_t i = s0; i < s1; ++i)
        {
            double g = guitar[i], o = out[i + L];
            eG += g * g; eErr += (o - g) * (o - g); eNoiseOrig += noise[i] * noise[i];
        }
    }
    double snrIn = 10 * log10 (eG / eNoiseOrig), snrOut = 10 * log10 (eG / eErr);
    printf ("[2] durante notas: SNR %.1f dB -> %.1f dB (la guitarra se conserva si no baja)\n", snrIn, snrOut);
    fails += snrOut < snrIn - 1.0;

    printf (fails ? "\nRESULTADO: %d FALLOS\n" : "\nRESULTADO: todo OK\n", fails);
    return fails;
}
