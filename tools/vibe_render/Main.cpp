// vibe_render: renders a clip from an audio file without a DAW.
// Used for tuning the sound against reference recordings and for quick checks.
//
//   vibe_render preverse in.wav out.wav [--length 50] [--character classic|phone|chorus]
//               [--tremolo 8|16|32|64] [--bpm 120] [--curve 0]
//               [--select auto|all|<start>:<end>]   (fractions 0..1 of the input)
//   vibe_render echo in.wav out.wav ...  (see EchoRender.cpp)

#include <vibe_core/vibe_core.h>
#include "PreVerseRenderer.h"

#include <iostream>

static int fail (const juce::String& message)
{
    std::cerr << message << std::endl;
    return 1;
}

static juce::String argValue (const juce::StringArray& args, const juce::String& name, const juce::String& fallback)
{
    const int i = args.indexOf (name);
    return i >= 0 && i + 1 < args.size() ? args[i + 1] : fallback;
}

int renderEcho (const juce::StringArray& args);   // EchoRender.cpp

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.size() > 0 && args[0] == "echo")
        return renderEcho (args);

    if (args.size() < 3 || args[0] != "preverse")
        return fail ("usage: vibe_render preverse in.wav out.wav [--length 50] [--character classic|phone|chorus]\n"
                     "                   [--tremolo 8|16|32|64] [--bpm 120] [--curve 0] [--select auto|all|a:b]");

    const juce::File inFile = juce::File::getCurrentWorkingDirectory().getChildFile (args[1]);
    const juce::File outFile = juce::File::getCurrentWorkingDirectory().getChildFile (args[2]);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr)
        return fail ("cannot read " + inFile.getFullPathName());

    const int length = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> buffer ((int) juce::jlimit (1u, 2u, reader->numChannels), length);
    reader->read (&buffer, 0, length, 0, true, true);

    vibe::RenderInput input;
    auto take = vibe::Take::fromBuffer (buffer, length, reader->sampleRate);
    input.take = take;
    input.bpm = argValue (args, "--bpm", "120").getDoubleValue();

    const auto select = argValue (args, "--select", "auto");
    if (select == "auto")
        input.selection = vibe::SyllableDetector::defaultSelection (*take);
    else if (select == "all")
        input.selection = {};
    else
        input.selection = { select.upToFirstOccurrenceOf (":", false, false).getDoubleValue(),
                            select.fromFirstOccurrenceOf (":", false, false).getDoubleValue() };

    preverse::Params p;
    p.lengthPercent = argValue (args, "--length", "50").getDoubleValue();
    const auto character = argValue (args, "--character", "classic").toLowerCase();
    p.character = character == "phone" ? preverse::Character::phone
                : character == "chorus" ? preverse::Character::chorus
                                        : preverse::Character::classic;
    const auto tremolo = argValue (args, "--tremolo", "off");
    p.tremolo = tremolo != "off";
    p.tremoloDenominator = p.tremolo ? tremolo.getIntValue() : 8;
    p.curve = argValue (args, "--curve", "0").getDoubleValue();

    preverse::Renderer renderer;
    const auto started = juce::Time::getMillisecondCounterHiRes();
    auto out = renderer.render (input, p);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - started;

    if (out == nullptr)
        return fail ("render failed");

    if (! vibe::ClipExporter::writeWav (outFile, out->audio, out->sampleRate, 24))
        return fail ("cannot write " + outFile.getFullPathName());

    const auto range = input.selection.toSamples (length);
    std::cout << "selection " << range.getStart() / reader->sampleRate << " .. " << range.getEnd() / reader->sampleRate
              << " s, reverse length " << preverse::lengthSecondsForPercent (p.lengthPercent) << " s, clip "
              << out->audio.getNumSamples() / out->sampleRate << " s, peak "
              << juce::Decibels::gainToDecibels (out->audio.getMagnitude (0, out->audio.getNumSamples())) << " dBFS, "
              << ms << " ms -> " << outFile.getFullPathName() << std::endl;
    return 0;
}
