#pragma once
// CabIr: the user's own cabinet impulse in a saved session: where it is and, up to 1 MB, what it holds, so that the session
// opens on another computer, or with the file moved, sounding the same.
#include <juce_data_structures/juce_data_structures.h>

namespace zurra
{

inline void keepIr (juce::ValueTree& state, const juce::File& ir)
{
    state.setProperty ("irPath", ir.getFullPathName(), nullptr); state.removeProperty ("irData", nullptr);
    if (juce::MemoryBlock data; ir.existsAsFile() && ir.getSize() <= 1 << 20 && ir.loadFileAsData (data)) state.setProperty ("irData", data, nullptr);
}

// the file to load: the one it was, or else the copy that came with the session, put among the user's settings
inline juce::File irFrom (const juce::ValueTree& state)
{
    const auto path = state.getProperty ("irPath").toString(); if (path.isEmpty()) return {};
    if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile()) return juce::File (path);
    const auto* data = state.getProperty ("irData").getBinaryData(); if (data == nullptr || data->isEmpty()) return {};
    const auto name = juce::File::createLegalFileName (path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false));
    const auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Zurra").getChildFile ("IR").getChildFile (juce::String::toHexString ((juce::int64) data->toBase64Encoding().hashCode64()));
    const auto copy = folder.getChildFile (name.isEmpty() ? "ir.wav" : name);
    if (copy.existsAsFile() && copy.getSize() == (juce::int64) data->getSize()) return copy;
    return folder.createDirectory() && copy.replaceWithData (data->getData(), data->getSize()) ? copy : juce::File();
}

} // namespace zurra
