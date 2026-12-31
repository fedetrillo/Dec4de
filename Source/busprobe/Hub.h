#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

namespace probe
{
enum Role { off, drums, voice, bass, delay, numRoles };

// Mono audio written at its position in the song, so another copy can read "the same moment" of it.
struct Track
{
    static constexpr int size = 1 << 18, mask = size - 1;
    Track() : ring ((size_t) size) {}

    void write (juce::int64 pos, const juce::AudioBuffer<float>& b, int channels) noexcept
    {
        const int n = b.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < channels; ++c) s += b.getReadPointer (c)[i];
            ring[(size_t) ((pos + i) & mask)].store (s, std::memory_order_relaxed);
        }
        end.store (pos + n, std::memory_order_release);
    }
    float at (juce::int64 pos) const noexcept { return ring[(size_t) (pos & mask)].load (std::memory_order_relaxed); }

    std::vector<std::atomic<float>> ring;
    std::atomic<juce::int64> end { -1 };
};

// What every copy loaded by the same program shares. If the DAW runs each plugin in its own process, each sees only itself.
struct Hub
{
    std::array<Track, 2> leads;                      // drums, voice
    std::array<std::atomic<int>, numRoles> count {};
    std::array<std::atomic<juce::uint32>, numRoles> colour {};   // the DAW's colour of each bus; 0 = not told
    static Hub& get() { static Hub h; return h; }
};

// How the audio of one lead arrives, measured on the audio thread.
struct Arrival
{
    std::atomic<juce::int64> blocks { 0 }, late { 0 };
    std::atomic<int> worst { -(1 << 20) };           // samples still missing when the block was needed; 0 or less = all there
    void clear() noexcept { blocks = 0; late = 0; worst = -(1 << 20); }
    void add (int gap) noexcept { ++blocks; if (gap > 0) ++late; if (gap > worst.load()) worst = gap; }
};
}
