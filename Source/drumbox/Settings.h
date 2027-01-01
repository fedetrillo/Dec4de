#pragma once
// Settings.h - what every TR31NT4 of this computer shares: its folders, its favourites. A file in the user's own folder
#include <juce_data_structures/juce_data_structures.h>

namespace drum
{
inline juce::PropertiesFile::Options settings() { juce::PropertiesFile::Options o; o.applicationName = "TR31NT4"; o.filenameSuffix = ".settings"; o.folderName = "Zurra"; o.osxLibrarySubFolder = "Application Support"; return o; }
inline juce::String kept (const char* id, const juce::String& otherwise = {}) { return juce::PropertiesFile (settings()).getValue (id, otherwise); }      // read each time: another instance may have changed it
inline void keep (const char* id, const juce::String& v) { juce::PropertiesFile p (settings()); p.setValue (id, v); p.saveIfNeeded(); }
inline juce::StringArray keptList (const char* id) { auto t = juce::StringArray::fromLines (kept (id)); t.removeEmptyStrings(); return t; }
inline void keepList (const char* id, const juce::StringArray& t) { keep (id, t.joinIntoString ("\n")); }
inline std::vector<juce::File> keptFolders (const char* id) { std::vector<juce::File> v; for (auto& t : keptList (id)) if (juce::File::isAbsolutePath (t)) v.emplace_back (t); return v; }
inline void keepFolders (const char* id, const std::vector<juce::File>& v) { juce::StringArray t; for (auto& f : v) t.add (f.getFullPathName()); keepList (id, t); }
}
