// ZURRA Denoise - motor de reduccion de ruido espectral (sin dependencias de JUCE)
//
// Idea:
//  1. "Aprender": se promedia el espectro del ruido (guitarra conectada, sin tocar).
//  2. Se detectan los tonos fijos del ruido (p. ej. 8 kHz) -> se tratan con más profundidad.
//  3. En cada banda (bin FFT) se compara la señal con la huella del ruido:
//     si la guitarra domina, no se toca; si la banda está al nivel del ruido, se atenúa.
//
// STFT: FFT 2048, salto 512 (75 % de solapamiento), ventana Hann análisis+síntesis.
// Latencia: 2048 muestras (se informa al host para compensarla).
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

namespace casa
{

class SimpleFFT
{
public:
    void init (int n)
    {
        N = n;
        int levels = 0;
        while ((1 << levels) < n) ++levels;
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < levels; ++b)
                if (i & (1 << b)) r |= 1 << (levels - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            tw[(size_t) i] = std::polar (1.0f, (float) (-2.0 * M_PI * i / n));
    }

    // Transformada compleja in situ. La inversa NO está normalizada.
    void run (std::complex<float>* a, bool inverse) const
    {
        for (int i = 0; i < N; ++i)
        {
            const int j = rev[(size_t) i];
            if (i < j) std::swap (a[i], a[j]);
        }
        for (int size = 2; size <= N; size <<= 1)
        {
            const int half = size / 2, step = N / size;
            for (int i = 0; i < N; i += size)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    const auto t = a[i + j + half] * w;
                    a[i + j + half] = a[i + j] - t;
                    a[i + j] += t;
                }
        }
    }

private:
    int N = 0;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
};

struct Params
{
    float reductionDb = 18.0f;  // 0..40  profundidad máxima de atenuación del ruido de fondo
    float thresholdDb = 6.0f;   // -6..18 margen por encima de la huella antes de dejar pasar
    float smoothing   = 0.5f;   // 0..1   suavizado (evita el sonido "metálico/agua")
    float toneExtraDb = 12.0f;  // 0..30  atenuación extra sobre los tonos detectados
    bool  delta       = false;  // escuchar solo lo que se quita
    bool  learning    = false;  // aprendiendo la huella del ruido
};

class SpectralDenoiser
{
public:
    static constexpr int kFFT  = 2048;
    static constexpr int kHop  = kFFT / 4;
    static constexpr int kBins = kFFT / 2 + 1;
    static constexpr int latency() { return kFFT; }

    SpectralDenoiser()
    {
        fft.init (kFFT);
        window.resize (kFFT);
        for (int n = 0; n < kFFT; ++n)
            window[(size_t) n] = 0.5f - 0.5f * std::cos (2.0f * (float) M_PI * (float) n / (float) kFFT);
        // Hann^2 con 75 % de solapamiento suma 1.5; la IFFT sin normalizar multiplica por N
        olaScale = 1.0f / (1.5f * (float) kFFT);
        noiseMag.assign (kBins, 0.0f);
        tonal.assign (kBins, 0);
        accum.assign (kBins, 0.0);
        frame.resize (kFFT);
        gainTmp.resize (kBins);
        toneDb.assign (kBins, 0.0f);        // detectTones runs on the audio thread: it must not ask for memory
        for (auto& a : dispInputDb) a.store (-120.0f);
        for (auto& a : dispGain)    a.store (1.0f);
        for (auto& a : dispNoiseDb) a.store (-120.0f);
    }

    void prepare (int numChannels)
    {
        chans.assign ((size_t) std::max (1, numChannels), Chan{});
        for (auto& c : chans)
        {
            c.inBuf.assign (kFFT, 0.0f);
            c.outBuf.assign (kFFT, 0.0f);
            c.gain.assign (kBins, 1.0f);
            c.count = 0;
        }
    }

    void reset() { prepare ((int) chans.size()); }

    void process (float* const* ch, int numChannels, int numSamples, const Params& p)
    {
        if ((int) chans.size() < numChannels) prepare (numChannels);

        // Transiciones del modo aprender
        if (p.learning && ! wasLearning)
        {
            std::fill (accum.begin(), accum.end(), 0.0);
            accumFrames = 0;
        }
        else if (! p.learning && wasLearning)
        {
            finalizeLearning();
        }
        wasLearning = p.learning;

        for (int c = 0; c < numChannels; ++c)
        {
            auto& s = chans[(size_t) c];
            float* x = ch[c];
            for (int i = 0; i < numSamples; ++i)
            {
                s.inBuf[(size_t) (kFFT - kHop + s.count)] = x[i];
                x[i] = s.outBuf[(size_t) s.count];
                if (++s.count == kHop)
                {
                    s.count = 0;
                    processFrame (s, p, c == 0);
                }
            }
        }
    }

    // ---- Perfil (para guardar/cargar en la sesión) ----
    bool hasProfile() const { return profileValid; }
    const std::vector<float>& getProfile() const { return noiseMag; }

    // Llamar SOLO desde el hilo de audio o con el audio parado.
    void setProfile (const std::vector<float>& mags)
    {
        if ((int) mags.size() != kBins) return;
        noiseMag = mags;
        profileValid = true;
        detectTones();
    }
    void clearProfile()
    {
        std::fill (noiseMag.begin(), noiseMag.end(), 0.0f);
        profileValid = false;
        numTonesFound = 0;
        std::fill (tonal.begin(), tonal.end(), 0);
    }

    int  numTones() const       { return numTonesFound; }
    long learnedFrames() const  { return accumFrames; }
    bool isTonal (int k) const  { return tonal[(size_t) k] != 0; }

    // ---- Datos para la interfaz (lectura sin bloqueo) ----
    std::array<std::atomic<float>, kBins> dispInputDb;
    std::array<std::atomic<float>, kBins> dispGain;
    std::array<std::atomic<float>, kBins> dispNoiseDb;

private:
    struct Chan
    {
        std::vector<float> inBuf, outBuf, gain;
        int count = 0;
    };

    static float dbToLin (float db) { return std::pow (10.0f, db / 20.0f); }

    void processFrame (Chan& s, const Params& p, bool firstChannel)
    {
        for (int n = 0; n < kFFT; ++n)
            frame[(size_t) n] = { s.inBuf[(size_t) n] * window[(size_t) n], 0.0f };
        fft.run (frame.data(), false);

        const bool active = profileValid && ! p.learning;
        const float floorLin     = dbToLin (-p.reductionDb);
        const float toneFloorLin = dbToLin (-(p.reductionDb + p.toneExtraDb));
        const float over         = dbToLin (p.thresholdDb);
        const float over2        = over * over;
        const float toneOver2    = over2 * 4.0f; // +6 dB de margen en los tonos

        for (int k = 0; k < kBins; ++k)
        {
            const float P = std::norm (frame[(size_t) k]);

            if (p.learning)
                accum[(size_t) k] += P;

            float g = 1.0f;
            if (active)
            {
                const float n2 = noiseMag[(size_t) k] * noiseMag[(size_t) k];
                const bool  t  = tonal[(size_t) k] != 0;
                const float fl = t ? toneFloorLin : floorLin;
                const float o2 = t ? toneOver2 : over2;
                g = (P > 1e-20f) ? 1.0f - (o2 * n2) / P : 0.0f; // sustracción espectral
                g = std::clamp (g, fl, 1.0f);
            }
            gainTmp[(size_t) k] = g;

            if (firstChannel)
            {
                const float db = 10.0f * std::log10 (P + 1e-20f);
                const float old = dispInputDb[(size_t) k].load (std::memory_order_relaxed);
                dispInputDb[(size_t) k].store (old + 0.3f * (db - old), std::memory_order_relaxed);
            }
        }
        if (p.learning) ++accumFrames;

        // Suavizado en frecuencia (no en los tonos, para que el notch siga siendo estrecho)
        if (active && p.smoothing > 0.0f)
        {
            const float side = 0.25f * p.smoothing, centre = 1.0f - 2.0f * side;
            float prev = gainTmp[0];
            for (int k = 1; k < kBins - 1; ++k)
            {
                const float cur = gainTmp[(size_t) k];
                if (! tonal[(size_t) k])
                    gainTmp[(size_t) k] = centre * cur + side * (prev + gainTmp[(size_t) k + 1]);
                prev = cur;
            }
        }

        // Suavizado temporal: sube rápido (respeta el ataque de la púa), baja despacio
        const float rel = 0.92f * p.smoothing;
        for (int k = 0; k < kBins; ++k)
        {
            float& gs = s.gain[(size_t) k];
            const float g = gainTmp[(size_t) k];
            gs = (g > gs) ? gs + 0.7f * (g - gs) : rel * gs + (1.0f - rel) * g;
            if (firstChannel) dispGain[(size_t) k].store (gs, std::memory_order_relaxed);
        }

        // Aplicar (espectro simétrico)
        for (int k = 0; k < kFFT; ++k)
        {
            const int kk = (k <= kFFT / 2) ? k : kFFT - k;
            const float g = s.gain[(size_t) kk];
            frame[(size_t) k] *= p.delta ? (1.0f - g) : g;
        }
        fft.run (frame.data(), true);

        // Solapar-sumar
        std::copy (s.outBuf.begin() + kHop, s.outBuf.end(), s.outBuf.begin());
        std::fill (s.outBuf.end() - kHop, s.outBuf.end(), 0.0f);
        for (int n = 0; n < kFFT; ++n)
            s.outBuf[(size_t) n] += frame[(size_t) n].real() * window[(size_t) n] * olaScale;

        std::copy (s.inBuf.begin() + kHop, s.inBuf.end(), s.inBuf.begin());
    }

    void finalizeLearning()
    {
        if (accumFrames < 4) return; // demasiado corto, se conserva el perfil anterior
        for (int k = 0; k < kBins; ++k)
            noiseMag[(size_t) k] = (float) std::sqrt (accum[(size_t) k] / (double) accumFrames);
        profileValid = true;
        detectTones();
    }

    void detectTones()
    {
        auto& db = toneDb;
        for (int k = 0; k < kBins; ++k)
        {
            db[(size_t) k] = 20.0f * std::log10 (noiseMag[(size_t) k] + 1e-12f);
            dispNoiseDb[(size_t) k].store (db[(size_t) k], std::memory_order_relaxed);
        }

        std::fill (tonal.begin(), tonal.end(), 0);
        numTonesFound = 0;
        const int W = 24, gap = 3;
        for (int k = 4; k < kBins - 4; ++k)
        {
            // máximo local
            bool isMax = true;
            for (int j = -2; j <= 2 && isMax; ++j)
                if (j != 0 && db[(size_t) (k + j)] > db[(size_t) k]) isMax = false;
            if (! isMax) continue;

            double sum = 0; int cnt = 0;
            for (int j = std::max (0, k - W); j <= std::min (kBins - 1, k + W); ++j)
                if (std::abs (j - k) > gap) { sum += db[(size_t) j]; ++cnt; }
            if (cnt == 0) continue;

            if (db[(size_t) k] - (float) (sum / cnt) > 9.0f)
            {
                ++numTonesFound;
                for (int j = k - 2; j <= k + 2; ++j) tonal[(size_t) j] = 1; // lóbulo de la ventana Hann
            }
        }
    }

    SimpleFFT fft;
    std::vector<float> window;
    float olaScale = 1.0f;
    std::vector<Chan> chans;
    std::vector<std::complex<float>> frame;
    std::vector<float> gainTmp, toneDb;

    std::vector<float> noiseMag;
    std::vector<char>  tonal;
    std::vector<double> accum;
    long accumFrames = 0;
    bool profileValid = false;
    bool wasLearning  = false;
    int  numTonesFound = 0;
};

} // namespace casa
