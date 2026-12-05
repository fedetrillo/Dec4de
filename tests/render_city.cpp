#include "../Source/city/CityProcessor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    CityProcessor proc;
    proc.setCurrentProgram (0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File f (argc > 1 ? argv[1] : "/tmp/city.png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
