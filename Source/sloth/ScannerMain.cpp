// SL0THScanner: looks inside ONE plugin file and writes what it finds to an XML file.
// SL0TH runs it as a separate process for every plugin it scans, so a plugin that crashes
// or hangs while it is being scanned takes down this little program, never the DAW.
//
//   SL0THScanner <format name> <file or identifier> <output.xml>
//
// The output file is written only when the scan finished; no file means the plugin crashed.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdlib>

using namespace juce;

int main (int argc, char* argv[])
{
    if (argc < 4) return 2;
    ScopedJuceInitialiser_GUI init;

    const String formatName = String::fromUTF8 (argv[1]);
    const String fileOrId   = String::fromUTF8 (argv[2]);
    const File outFile (String::fromUTF8 (argv[3]));

    AudioPluginFormatManager formats;
    formats.addDefaultFormats();

    XmlElement result ("SCAN");
    for (auto* f : formats.getFormats())
    {
        if (f->getName() != formatName) continue;
        OwnedArray<PluginDescription> found;
        if (f->getName() == "AudioUnit")
        {
            // AUv3 (and some AUv2) are created asynchronously and need a free message thread:
            // scan on a worker while this, the message thread, keeps the event loop running
            Thread::launch ([&found, f, fileOrId]
            {
                f->findAllTypesForFile (found, fileOrId);
                MessageManager::getInstance()->stopDispatchLoop();
            });
            MessageManager::getInstance()->runDispatchLoop();
        }
        else
        {
            f->findAllTypesForFile (found, fileOrId);   // VST3 plugins expect to be created on the message thread
        }
        for (auto* d : found)
            if (d != nullptr)
                result.addChildElement (d->createXml().release());
    }
    result.setAttribute ("done", 1);

    const File tmp = outFile.getSiblingFile (outFile.getFileName() + ".part");
    if (! result.writeTo (tmp) || ! tmp.moveFileTo (outFile)) return 3;

    // leave at once: some plugins crash in their own clean-up, and the answer is already written
    std::_Exit (0);
}
