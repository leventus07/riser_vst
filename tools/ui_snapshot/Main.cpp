// ui_snapshot: opens the preVerse window without a DAW, loads an audio file and saves
// screenshots (FX view, RAW view, quick guide) as PNG. Used to check the layout.
//   ui_snapshot input.wav output_folder

#include "PluginProcessor.h"
#include "PluginEditor.h"

class SnapshotApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "ui_snapshot"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        auto args = juce::StringArray::fromTokens (commandLine, true);
        args.trim();
        args.removeEmptyStrings();

        if (args.size() < 2)
        {
            std::cerr << "usage: ui_snapshot input.wav output_folder" << std::endl;
            setApplicationReturnValue (1);
            quit();
            return;
        }

        outDir = juce::File::getCurrentWorkingDirectory().getChildFile (args[1].unquoted());
        outDir.createDirectory();

        processor = std::make_unique<preverse::PreVerseProcessor>();
        processor->prepareToPlay (48000.0, 512);

        juce::String message;
        processor->getSession().loadAudioFile (juce::File::getCurrentWorkingDirectory().getChildFile (args[0].unquoted()), message);
        juce::Thread::sleep (50);
        processor->getSession().waitForRender (20000);

        editor.reset (processor->createEditor());
        editor->setVisible (true);

        juce::Timer::callAfterDelay (600, [this]
        {
            save ("preverse_fx.png");
            click ("raw");

            juce::Timer::callAfterDelay (400, [this]
            {
                save ("preverse_raw.png");
                click ("help");

                juce::Timer::callAfterDelay (400, [this]
                {
                    save ("preverse_help.png");
                    quit();
                });
            });
        });
    }

    void shutdown() override
    {
        editor.reset();
        processor.reset();
    }

private:
    void click (const juce::String& id)
    {
        std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component*
        {
            if (c.getComponentID() == id) return &c;
            for (auto* child : c.getChildren())
                if (auto* r = find (*child)) return r;
            return nullptr;
        };

        if (auto* b = dynamic_cast<juce::Button*> (find (*editor)))
            b->triggerClick();
    }

    void save (const juce::String& name)
    {
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        const auto file = outDir.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "saved " << file.getFullPathName() << std::endl;
    }

    juce::File outDir;
    std::unique_ptr<preverse::PreVerseProcessor> processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

START_JUCE_APPLICATION (SnapshotApp)
