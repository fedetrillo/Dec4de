// suite_checks.h - what the five suites share: A / B, ADVANCED at rest after a change of model, and the same loudness after it.
// MATCH=1 in the environment runs only this, with DI=mono48k.wav (and FROM=seconds, 3 s of it go round and round).
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/dsp/Filters.h"
#include <cstdio>
#include <functional>
#include <set>

template <typename Processor> struct SuiteChecks
{
    std::function<void (Processor&, int)> choose;          // as the picker does
    std::function<int (Processor&)> model;
    std::function<juce::String (Processor&)> volume;       // the parameter that is moved to match
    std::vector<int> models;                               // the ones to go through
    juce::String knob;                                     // some parameter to tell A from B
    juce::StringArray acts;                                // parameters A / B must leave alone
    bool advanced = true;

    static float get (Processor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
    static void put (Processor& p, const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    static std::vector<float> all (Processor& p) { std::vector<float> v; for (auto* q : p.getParameters()) v.push_back (q->getValue()); return v; }
    static float apart (const std::vector<float>& a, const std::vector<float>& b) { float e = 0; for (size_t i = 0; i < a.size(); ++i) e = std::max (e, std::abs (a[i] - b[i])); return e; }

    int run() const
    {
        int bad = 0; auto check = [&bad] (bool ok, const char* what) { std::printf ("%-6s %s\n", ok ? "ok" : "FAIL", what); if (! ok) ++bad; };
        {   // ---- A / B
            Processor p; put (p, knob, 3.0f); const auto a = all (p);
            p.compare.go (1); check (p.compare.side() == 1 && apart (a, all (p)) < 1.0e-6f, "B starts as a copy of A");
            choose (p, models[1]); put (p, knob, 7.0f); const auto b = all (p); const int prog = p.getCurrentProgram();
            p.compare.go (0); check (apart (a, all (p)) < 1.0e-4f, "back to A: everything as it was");
            for (auto& id : acts) put (p, id, get (p, id) > 0.5f ? 0.0f : 1.0f);
            const auto acted = [&] { std::vector<float> v; for (auto& id : acts) v.push_back (get (p, id)); return v; }; const auto before = acted();
            juce::MemoryBlock mb; p.getStateInformation (mb); Processor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            p.compare.go (1); check (acted() == before, "what acts when it changes is left alone");
            for (auto& id : acts) put (p, id, get (p, id) > 0.5f ? 0.0f : 1.0f);
            check (apart (b, all (p)) < 1.0e-4f && p.getCurrentProgram() == prog && model (p) == models[1], "and to B: everything as it was, model and preset too");
            q.compare.go (1); for (auto& id : acts) put (q, id, get (q, id) > 0.5f ? 0.0f : 1.0f);
            check (apart (b, all (q)) < 1.0e-4f, "both sides go with the session");
            p.compare.copy(); p.compare.go (0); for (auto& id : acts) put (p, id, get (p, id)); check (apart (b, all (p)) < 1.0e-4f, "COPY makes the other side the same");
        }
        if (advanced)
        {
            const std::vector<std::pair<const char*, float>> moved { { "eqon", 1 }, { "eq2gain", 6 }, { "limgain", 9 }, { "limceil", -6 }, { "limmode", 1 }, { "limrel", 300 }, { "lowcut", 120 }, { "highcut", 5000 }, { "limiton", 0 } };
            Processor p; choose (p, models[0]); for (auto& [id, v] : moved) put (p, id, v);
            choose (p, models[0]); check (get (p, "limgain") == 9.0f, "choosing the same model touches nothing");
            const float out = get (p, "input"); choose (p, models[1]); bool rest = true;
            for (auto& [id, v] : moved) { auto* q = p.apvts.getParameter (id); rest = rest && std::abs (q->getValue() - q->getDefaultValue()) < 1.0e-6f; }
            check (rest && get (p, "input") == out, "another model finds the EQ, the limiter and the cuts at rest");
        }
        // ---- loudness: the same three seconds round and round, one model after another
        const double fs = 48000; const int block = 256, loop = 3 * (int) fs;
        juce::AudioBuffer<float> di (1, loop); di.clear();
        if (const char* path = std::getenv ("DI"))
        {
            juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::FileInputStream (juce::File (path)), true));
            r->read (&di, 0, loop, (juce::int64) ((std::getenv ("FROM") ? std::atof (std::getenv ("FROM")) : 0.0) * fs), true, false);
        }
        else return bad;
        Processor p; p.setPlayConfigDetails (2, 2, fs, block); p.prepareToPlay (fs, block); juce::MidiBuffer midi; long at = 0; float top = 0;
        auto play = [&] (double seconds, bool polled)       // K-weighted level of the last three seconds
        {
            decade::Biquad f[2][2]; for (auto& c : f) { c[0].setHighShelf (fs, 1700.0, 4.0); c[1].setHighPass (fs, 38.0, 0.5); }
            const long total = (long) (seconds * fs) / block; double e = 0; long n = 0; top = 0;
            for (long k = 0; k < total; ++k)
            {
                juce::AudioBuffer<float> io (2, block);
                for (int i = 0; i < block; ++i) for (int c = 0; c < 2; ++c) io.setSample (c, i, di.getSample (0, (int) ((at + i) % loop)));
                at += block; p.processBlock (io, midi); top = std::max (top, io.getMagnitude (0, block));
                if (polled && k % 19 == 0) p.match.poll();
                for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) { const double y = f[c][1].process (f[c][0].process (io.getSample (c, i))); if (k >= total - loop / block) e += y * y; }
                if (k >= total - loop / block) n += 2 * block;
            }
            return 10.0 * std::log10 (e / (double) n + 1.0e-12);
        };
        choose (p, models[0]); double was = play (5.0, true); const double first = was; double worst = 0; int limited = 0;
        for (size_t i = 1; i < models.size(); ++i)
        {
            choose (p, models[i]); const float start = get (p, volume (p)); play (0.6, true); const double soon = play (3.0, true); const double now = play (5.0, true); const bool done = ! p.match.isWorking();
            const bool atEnd = std::abs (get (p, volume (p))) > 23.9f || top > 0.87f; if (atEnd) ++limited;      // no more to give without clipping
            std::printf ("  model %2d: %6.2f dB, %+.2f from the one before (%+.2f in the first 3.6 s), volume %+.1f -> %+.1f dB, peak %.2f%s%s\n", models[i], now, now - was, soon - was, start, get (p, volume (p)), top, atEnd ? "  AT ITS LIMIT" : "", done ? "" : "  NOT DONE");
            if (! atEnd) worst = std::max (worst, std::abs (now - first));
            check (done, "matched"); was = atEnd ? was : now;
        }
        std::printf ("furthest from the first: %.2f dB, %d at their limit\n", worst, limited);
        check (worst < 1.5, "every model as loud as the first, but those that would clip");
        {   // a hand on the volume ends it, and MATCH LEVEL off leaves it alone
            choose (p, models[0]); play (0.5, true); const float mine = get (p, volume (p)) > -6.0f ? -9.0f : -3.0f; put (p, volume (p), mine); play (4.0, true); bool ok = std::abs (get (p, volume (p)) - mine) < 0.01f && ! p.match.isWorking();
            p.match.setOn (false); choose (p, models[1]); const float w = get (p, volume (p)); play (4.0, true); ok = ok && std::abs (get (p, volume (p)) - w) < 0.01f;
            check (ok, "the volume moved by hand stays, and MATCH LEVEL off touches nothing");
        }
        return bad;
    }
};
