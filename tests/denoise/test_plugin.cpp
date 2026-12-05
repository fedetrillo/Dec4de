// Prueba del procesador completo: aprender -> guardar sesión -> recargar -> mismo resultado.
#include "../../Source/denoise/PluginProcessor.h"
#include <random>

static void fillNoise (juce::AudioBuffer<float>& b, std::mt19937& rng, double& phase, double sr)
{
    std::normal_distribution<float> nd (0, 0.0003f);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = 0.0025f * (float) std::sin (phase) + nd (rng);
        phase += 2 * juce::MathConstants<double>::pi * 8000.0 / sr;
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, v);
    }
}

static void setParam (DenoiseProcessor& p, const char* id, float norm)
{
    p.apvts.getParameter (id)->setValueNotifyingHost (norm);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 44100.0; const int bs = 512;
    int fails = 0;

    DenoiseProcessor a;
    a.setPlayConfigDetails (2, 2, sr, bs);
    a.prepareToPlay (sr, bs);
    printf ("latencia = %d muestras\n", a.getLatencySamples());

    std::mt19937 rng (3); double ph = 0; juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, bs);

    setParam (a, "learn", 1.0f);
    for (int n = 0; n < (int) (3 * sr / bs); ++n) { fillNoise (buf, rng, ph, sr); a.processBlock (buf, midi); }
    printf ("aprendido %.2f s\n", a.uiLearnedSeconds.load());
    setParam (a, "learn", 0.0f);
    fillNoise (buf, rng, ph, sr); a.processBlock (buf, midi);
    printf ("perfil=%d tonos=%d\n", (int) a.uiHasProfile.load(), a.uiNumTones.load());
    fails += ! a.uiHasProfile.load();

    // reducción tras estabilizar
    double eIn = 0, eOut = 0;
    for (int n = 0; n < 60; ++n)
    {
        fillNoise (buf, rng, ph, sr);
        juce::AudioBuffer<float> copy (buf);
        a.processBlock (buf, midi);
        if (n > 20) { eIn += copy.getRMSLevel (0, 0, bs); eOut += buf.getRMSLevel (0, 0, bs); }
    }
    const double red = 20 * std::log10 (eIn / eOut);
    printf ("reduccion del ruido = %.1f dB\n", red);
    fails += red < 15;

    // Guardar y recargar en otra instancia
    juce::MemoryBlock state; a.getStateInformation (state);
    printf ("estado guardado: %d bytes\n", (int) state.getSize());
    DenoiseProcessor b;
    b.setPlayConfigDetails (2, 2, sr, bs);
    b.prepareToPlay (sr, bs);
    b.setStateInformation (state.getData(), (int) state.getSize());
    std::mt19937 rngB (9); double phB = 0;
    eIn = eOut = 0;
    for (int n = 0; n < 60; ++n)
    {
        fillNoise (buf, rngB, phB, sr);
        juce::AudioBuffer<float> copy (buf);
        b.processBlock (buf, midi);
        if (n > 20) { eIn += copy.getRMSLevel (0, 0, bs); eOut += buf.getRMSLevel (0, 0, bs); }
    }
    const double redB = 20 * std::log10 (eIn / eOut);
    printf ("tras recargar sesion: perfil=%d, reduccion = %.1f dB, learn=%0.f\n",
            (int) b.uiHasProfile.load(), redB, b.apvts.getRawParameterValue ("learn")->load());
    fails += ! b.uiHasProfile.load(); fails += std::abs (redB - red) > 3;

    // Mono y cambio de frecuencia
    DenoiseProcessor m;
    m.setPlayConfigDetails (1, 1, 96000.0, 64);
    m.prepareToPlay (96000.0, 64);
    m.setStateInformation (state.getData(), (int) state.getSize());
    juce::AudioBuffer<float> mb (1, 64);
    for (int n = 0; n < 3000; ++n) { fillNoise (mb, rng, ph, 96000.0); m.processBlock (mb, midi); }
    bool finite = true;
    for (int i = 0; i < 64; ++i) finite &= std::isfinite (mb.getSample (0, i));
    printf ("mono 96 kHz / bloques de 64: salida finita=%d\n", (int) finite);
    fails += ! finite;

    // Señal tipo guitarra para la captura de la interfaz
    {
        double t = 0;
        for (int n = 0; n < 40; ++n)
        {
            fillNoise (buf, rng, ph, sr);
            for (int i = 0; i < bs; ++i, t += 1.0 / sr)
            {
                double v = 0, env = std::exp (-t * 2.5);
                for (int hh = 1; hh <= 25; ++hh) v += std::sin (2 * juce::MathConstants<double>::pi * 146.8 * hh * t) / (hh * hh * 0.6);
                for (int c = 0; c < 2; ++c) buf.setSample (c, i, buf.getSample (c, i) + (float) (0.08 * env * v));
            }
            a.processBlock (buf, midi);
        }
    }
    // El editor se puede crear y destruir
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
        ed->setSize (1280, 680);
        juce::Image img (juce::Image::ARGB, 1280, 680, true);
        juce::Graphics g (img);
        ed->paintEntireComponent (g, true);
        printf ("editor creado y pintado OK\n");
        img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::File f ("/tmp/denoise_ui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        a.editorBeingDeleted (ed.get());
    }

    printf (fails ? "\nRESULTADO: %d FALLOS\n" : "\nRESULTADO: todo OK\n", fails);
    return fails;
}
