// choppa_render: renders a RISER - choppa stutter from an audio file without a DAW.
// Used for tuning the sound and for quick checks.
//
//   choppa_render in.wav out.wav [--preset 0..8|name] [--repeats 4] [--grid 2|4|8|16|32|64]
//                 [--timing straight|dotted|triplet] [--full] [--nofit] [--bpm 120]
//                 [--tone 0] [--tonemode pitch|formant|both] [--build 42] [--length 86]
//                 [--on rush,tape,arp,octave,dirt,phone,wide,pan,space] [--off ...]
//                 [--select auto|all|<start>:<end>]   (fractions 0..1 of the input)

#include <vibe_core/vibe_core.h>
#include "ChoppaRenderer.h"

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

static int moduleIndex (const juce::String& name)
{
    static const juce::StringArray names { "rush", "tape", "arp", "octave", "dirt", "phone", "wide", "pan", "space" };
    return names.indexOf (name.trim().toLowerCase());
}

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.size() < 2)
        return fail ("usage: choppa_render in.wav out.wav [--preset 0..8|name] [--repeats 4] [--grid 8] [--bpm 120] ...");

    const juce::File inFile = juce::File::getCurrentWorkingDirectory().getChildFile (args[0]);
    const juce::File outFile = juce::File::getCurrentWorkingDirectory().getChildFile (args[1]);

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

    choppa::Settings s;
    const auto preset = argValue (args, "--preset", "0");
    int presetIndex = preset.containsOnly ("0123456789") ? preset.getIntValue() : -1;
    for (size_t i = 0; i < choppa::factoryPresets().size(); ++i)
        if (preset.equalsIgnoreCase (choppa::factoryPresets()[i].name))
            presetIndex = (int) i;
    choppa::applyFactoryPreset (s, juce::jmax (0, presetIndex));

    if (args.contains ("--repeats")) s.repeats = argValue (args, "--repeats", "2").getIntValue();
    if (args.contains ("--grid"))
    {
        const int den = argValue (args, "--grid", "8").getIntValue();
        for (int g = 0; g < choppa::numGrids; ++g)
            if (choppa::gridDenominators[g] == den)
                s.grid = g;
    }
    const auto timing = argValue (args, "--timing", "straight");
    s.timing = timing == "dotted" ? choppa::Timing::dotted : timing == "triplet" ? choppa::Timing::triplet : choppa::Timing::straight;
    if (args.contains ("--full"))   s.full = true;
    if (args.contains ("--nofit"))  s.fitBeat = false;
    if (args.contains ("--tone"))   s.tone = argValue (args, "--tone", "0").getDoubleValue();
    if (args.contains ("--build"))  s.build = argValue (args, "--build", "42").getDoubleValue() / 100.0;
    if (args.contains ("--length")) s.length = argValue (args, "--length", "86").getDoubleValue() / 100.0;
    const auto mode = argValue (args, "--tonemode", "formant");
    s.toneMode = mode == "pitch" ? choppa::ToneMode::pitch : mode == "both" ? choppa::ToneMode::both : choppa::ToneMode::formant;

    // low level: --set name=value (also several times)
    for (int i = 0; i + 1 < args.size(); ++i)
    {
        if (args[i] != "--set")
            continue;

        const auto name = args[i + 1].upToFirstOccurrenceOf ("=", false, false);
        const auto value = args[i + 1].fromFirstOccurrenceOf ("=", false, false);
        const double d = value.getDoubleValue();
        const int n = value.getIntValue();

        if (name.endsWith ("Amt") && moduleIndex (name.dropLastCharacters (3)) >= 0)
            s.amount[(size_t) moduleIndex (name.dropLastCharacters (3))] = d;
        else if (name == "rushMode")    s.rushMode = (choppa::RushMode) n;
        else if (name == "rushSeed")    s.rushSeed = n;
        else if (name == "tapeStart")   s.tapeStart = n != 0;
        else if (name == "tapeScope")   s.tapeScope = (choppa::TapeScope) n;
        else if (name == "arpNotes")    s.arpNotes = n;
        else if (name == "arpChord")    s.arpChord = (choppa::ArpChord) n;
        else if (name == "arpDir")      s.arpDir = (choppa::ArpDir) n;
        else if (name == "arpSeed")     s.arpSeed = n;
        else if (name == "octUp")       s.octaveUp = n != 0;
        else if (name == "octDry")      s.octaveDry = n != 0;
        else if (name == "dirtMode")    s.dirtMode = (choppa::DirtMode) n;
        else if (name == "dirtRamp")    s.dirtRamp = (choppa::Ramp) n;
        else if (name == "phoneRamp")   s.phoneRamp = (choppa::Ramp) n;
        else if (name == "phoneLow")    s.phoneLowHz = d;
        else if (name == "phoneHigh")   s.phoneHighHz = d;
        else if (name == "wideMode")    s.wideMode = (choppa::WideMode) n;
        else if (name == "wideRamp")    s.wideRamp = (choppa::Ramp) n;
        else if (name == "panPattern")  s.panPattern = (choppa::PanPattern) n;
        else if (name == "panSeed")     s.panSeed = n;
        else if (name == "spaceSize")   s.spaceSize = (choppa::SpaceSize) n;
        else if (name == "spaceMode")   s.spaceMode = (choppa::SpaceMode) n;
        else if (name == "spaceRamp")   s.spaceRamp = (choppa::Ramp) n;
        else if (name == "riserLength") s.riserLength = n;
        else if (name == "riserTarget") s.riserTarget = (choppa::RiserTarget) n;
        else if (name.startsWith ("vol"))  s.volume[(size_t) juce::jlimit (0, 63, name.substring (3).getIntValue())] = (float) d;
        else if (name.startsWith ("mute")) s.mute[(size_t) juce::jlimit (0, 63, name.substring (4).getIntValue())] = n != 0;
        else return fail ("unknown --set " + name);
    }

    for (auto& name : juce::StringArray::fromTokens (argValue (args, "--on", ""), ",", ""))
        if (moduleIndex (name) >= 0) s.on[(size_t) moduleIndex (name)] = true;
    for (auto& name : juce::StringArray::fromTokens (argValue (args, "--off", ""), ",", ""))
        if (moduleIndex (name) >= 0) s.on[(size_t) moduleIndex (name)] = false;

    choppa::Renderer renderer;
    const auto started = juce::Time::getMillisecondCounterHiRes();
    auto out = renderer.render (input, s);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - started;

    if (out == nullptr)
        return fail ("render failed");

    if (! vibe::ClipExporter::writeWav (outFile, out->audio, out->sampleRate, 24))
        return fail ("cannot write " + outFile.getFullPathName());

    const auto range = choppa::Renderer::syllableRange (*take, input.selection);
    const auto layout = choppa::makeLayout (s, input.bpm, range.getLength() / reader->sampleRate);
    std::cout << "syllable " << range.getStart() / reader->sampleRate << " .. " << range.getEnd() / reader->sampleRate
              << " s, " << layout.count << " repeats, step " << layout.step << " s, clip "
              << out->audio.getNumSamples() / out->sampleRate << " s (" << choppa::clipLengthLabel (layout) << "), peak "
              << juce::Decibels::gainToDecibels (out->audio.getMagnitude (0, out->audio.getNumSamples())) << " dBFS, "
              << ms << " ms, " << out->fileDescription << " -> " << outFile.getFullPathName() << std::endl;
    return 0;
}
