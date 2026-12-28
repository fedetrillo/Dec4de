// IrLoader.h - load a cabinet impulse response for the amp plugins.
//
// JUCE's own loader (Normalise::yes) scales every IR to a fixed energy of 0.125, about -18 dB, so a
// loaded IR always came out much quieter than the built-in cabs, and with Stereo::no it kept only the
// left channel of a stereo IR (a two-mic IR lost one mic). Here the IR is
//   - read whole, every channel summed to mono,
//   - trimmed of leading silence only (the tail is kept, however quiet),
//   - level-matched: the average gain over 200 Hz - 5 kHz (where a guitar/bass cab speaks) is set to
//     0 dB, the same reference the built-in cab voicings use,
// and handed to the convolution with JUCE's normalisation and trimming switched off.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>

namespace decade
{
inline bool loadCabIR (juce::dsp::Convolution& conv, const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0) return false;

    const double sr = reader->sampleRate;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (sr * 10.0));
    const int nch = std::max (1, (int) reader->numChannels);
    juce::AudioBuffer<float> raw (nch, len);
    reader->read (&raw, 0, len, 0, true, true);

    // mono sum
    juce::AudioBuffer<float> ir (1, len);
    ir.clear();
    for (int c = 0; c < nch; ++c) ir.addFrom (0, 0, raw, c, 0, len, 1.0f / (float) nch);

    // leading silence (below -60 dB of the peak)
    const float peak = ir.getMagnitude (0, 0, len);
    if (peak <= 0.0f) return false;
    int start = 0;
    while (start < len - 1 && std::abs (ir.getSample (0, start)) < peak * 1.0e-3f) ++start;
    start = juce::jmax (0, start - 8);
    const int n = len - start;
    juce::AudioBuffer<float> trimmed (1, n);
    trimmed.copyFrom (0, 0, ir, 0, start, n);

    // average magnitude (in dB) over 200 Hz - 5 kHz -> 0 dB
    const float* h = trimmed.getReadPointer (0);
    const int nDft = juce::jmin (n, (int) (sr * 2.0));
    double sumDb = 0.0;
    static constexpr int kPoints = 32;
    for (int k = 0; k < kPoints; ++k)
    {
        const double f = 200.0 * std::pow (5000.0 / 200.0, k / (double) (kPoints - 1));
        const double w = 2.0 * juce::MathConstants<double>::pi * f / sr;
        double re = 0.0, im = 0.0, cr = 1.0, ci = 0.0;
        const double sw = std::sin (w), cw = std::cos (w);
        for (int i = 0; i < nDft; ++i)
        {
            re += h[i] * cr; im -= h[i] * ci;
            const double t = cr * cw - ci * sw; ci = ci * cw + cr * sw; cr = t;
        }
        sumDb += 20.0 * std::log10 (std::hypot (re, im) + 1.0e-12);
    }
    const double gain = std::pow (10.0, -(sumDb / kPoints) / 20.0);
    trimmed.applyGain ((float) juce::jlimit (1.0e-4, 1.0e4, gain));

    conv.loadImpulseResponse (std::move (trimmed), sr, juce::dsp::Convolution::Stereo::no,
                              juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    return true;
}
} // namespace decade
