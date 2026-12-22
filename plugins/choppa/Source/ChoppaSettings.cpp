#include "ChoppaSettings.h"

namespace choppa
{

//==============================================================================
double stepSeconds (const Settings& s, double bpm) noexcept
{
    bpm = bpm > 1.0 ? bpm : 120.0;
    const double whole = 4.0 * 60.0 / bpm;
    double step = whole / gridDenominators[juce::jlimit (0, numGrids - 1, s.grid)];

    if (s.timing == Timing::dotted)  step *= 1.5;
    if (s.timing == Timing::triplet) step *= 2.0 / 3.0;

    return step;
}

int maxRepeatsFor (const Settings& s) noexcept
{
    return gridMaxRepeats[juce::jlimit (0, numGrids - 1, s.grid)];
}

int repeatCount (const Settings& s) noexcept
{
    return s.full ? 1 : juce::jlimit (1, maxRepeatsFor (s), s.repeats);
}

double riserBeats (const Settings& s) noexcept
{
    static constexpr double huge[] = { 1.0, 2.0, 4.0, 8.0 };
    const double beats = huge[juce::jlimit (0, 3, s.riserLength)];
    return s.spaceSize == SpaceSize::room ? beats / 8.0 : beats;
}

Layout makeLayout (const Settings& s, double bpm, double syllableSeconds)
{
    bpm = bpm > 1.0 ? bpm : 120.0;

    Layout l;
    l.beat = 60.0 / bpm;
    l.step = stepSeconds (s, bpm);
    l.count = repeatCount (s);
    l.syllable = juce::jmax (0.02, syllableSeconds);
    l.stutter = s.full ? l.syllable : l.count * l.step;
    l.lead = (s.on[space] && s.spaceMode == SpaceMode::riser) ? riserBeats (s) * l.beat : 0.0;

    const double raw = l.lead + l.stutter;
    l.total = s.fitBeat ? juce::jmax (l.beat, l.beat * std::ceil (raw / l.beat - 1.0e-6)) : raw;
    l.pad = l.total - raw;

    // --- when each repeat starts ------------------------------------------------
    if (s.full)
    {
        l.hits.push_back ({ 0.0, l.stutter, 0 });
        return l;
    }

    const int count = l.count;
    const double span = count * l.step;
    std::function<double (int)> position = [&] (int i) { return i * l.step; };

    // RUSH FASTER / SLOWER: the repeats speed up or slow down towards the word
    if (s.on[rush] && s.rushMode != RushMode::scatter && count > 1)
    {
        const double a = 1.0 + 1.6 * s.amount[rush];
        const bool faster = s.rushMode == RushMode::faster;
        position = [=] (int i)
        {
            const double x = (double) i / count;
            return span * (faster ? 1.0 - std::pow (1.0 - x, a) : std::pow (x, a));
        };
    }

    std::vector<Hit> hits;
    for (int i = 0; i < count; ++i)
        hits.push_back ({ position (i), position (i + 1) - position (i), i });

    // RUSH SCATTER: some repeats are left out, some are split in two
    if (s.on[rush] && s.rushMode == RushMode::scatter && count > 2)
    {
        SeededRandom random (s.rushSeed + 5);
        std::vector<Hit> scattered;
        const double amount = s.amount[rush];

        for (int i = 0; i < count; ++i)
        {
            const auto& h = hits[(size_t) i];
            const double r = random.next();
            const bool keep = i == 0 || i == count - 1 || ! (r < 0.3 * amount);

            if (! keep)
                continue;

            if (r > 1.0 - 0.4 * amount)
            {
                scattered.push_back ({ h.time, h.interval * 0.5, h.index });
                scattered.push_back ({ h.time + h.interval * 0.5, h.interval * 0.5, h.index });
            }
            else
            {
                scattered.push_back (h);
            }
        }

        hits = std::move (scattered);
    }

    l.hits = std::move (hits);
    return l;
}

//==============================================================================
double rampValue (double amount, Ramp ramp, int i, int n) noexcept
{
    const double r = n > 1 ? (double) i / (n - 1) : 1.0;

    switch (ramp)
    {
        case Ramp::steady:   return amount;
        case Ramp::growing:  return amount * (0.12 + 0.88 * r);
        case Ramp::fading:   return amount * (1.0 - 0.88 * r);
        case Ramp::lastOnly: return i == n - 1 ? amount : 0.0;
    }

    return amount;
}

double buildGain (const Settings& s, int i, int n) noexcept
{
    const double r = n > 1 ? (double) i / (n - 1) : 1.0;
    return s.build >= 0.0 ? 1.0 - 0.85 * s.build * (1.0 - r)
                          : 1.0 + 0.85 * s.build * r;
}

double noteSeconds (const Settings& s, double interval, double syllableSeconds) noexcept
{
    const double syllable = juce::jmax (0.02, syllableSeconds);

    if (s.full)
        return syllable;

    // 5..100 %: part of the step (rhythmic chops). 100..200 %: from one step up to the whole
    // syllable, so a syllable longer than the step rings into the next repeat (OVERLAP).
    const double length = juce::jlimit (0.05, 2.0, s.length);
    const double note = length <= 1.0 ? interval * length
                                      : interval + (syllable - interval) * (length - 1.0);
    return juce::jlimit (0.012, syllable, note);
}

std::vector<RepeatValues> makeRepeatValues (const Settings& s, int count)
{
    static constexpr int minorChord[] = { 0, 3, 7, 12 };
    static constexpr int majorChord[] = { 0, 4, 7, 12 };
    static constexpr int patterns[3][4] = { { -1, 1, -1, 1 }, { -1, 0, 1, 0 }, { -1, -1, 1, 1 } };
    static constexpr int patternLengths[3] = { 2, 4, 4 };

    SeededRandom arpRandom (s.arpSeed + 11);
    SeededRandom panRandom (s.panSeed + 23);

    const int notes = juce::jlimit (2, 4, s.arpNotes);
    const int* chord = s.arpChord == ArpChord::major ? majorChord : minorChord;
    const double narrowSpan = juce::jmax (count, 8) - 1;

    std::vector<RepeatValues> values ((size_t) juce::jmax (0, count));

    for (int i = 0; i < count; ++i)
    {
        auto& v = values[(size_t) i];

        // TONE glides back to the natural pitch, so the last repeat leads into the word
        v.tone = count > 1 ? s.tone * (1.0 - (double) i / (count - 1)) : s.tone;

        if (s.on[arp])
        {
            const int step = i % notes;
            int pick = step;
            if (s.arpDir == ArpDir::down)   pick = notes - 1 - step;
            if (s.arpDir == ArpDir::random) pick = juce::jlimit (0, notes - 1, (int) std::floor (arpRandom.next() * notes));

            v.tone = 0.0;
            v.arpNote = chord[pick];
        }

        if (s.on[pan])
        {
            double direction;
            const int p = (int) s.panPattern;

            if (s.panPattern == PanPattern::random)
                direction = 2.0 * panRandom.next() - 1.0;
            else
                direction = patterns[p][i % patternLengths[p]];

            // gets narrower towards the word
            v.pan = juce::jlimit (-1.0, 1.0, direction * s.amount[pan] * (1.0 - 0.6 * i / narrowSpan));
        }

        if (s.on[octave])
        {
            v.octave = s.octaveUp ? 12.0 : -12.0;
            v.octaveMix = s.amount[octave];
        }

        v.dirt  = s.on[dirt]  ? rampValue (s.amount[dirt],  s.dirtRamp,  i, count) : 0.0;
        v.phone = s.on[phone] ? rampValue (s.amount[phone], s.phoneRamp, i, count) : 0.0;
        v.wide  = s.on[wide]  ? rampValue (s.amount[wide],  s.wideRamp,  i, count) : 0.0;
        v.space = s.on[space] ? rampValue (s.amount[space], s.spaceRamp, i, count) : 0.0;
    }

    return values;
}

//==============================================================================
juce::String riserLengthLabel (const Settings& s)
{
    static const char* room[] = { "1/8 BEAT", "1/4 BEAT", "1/2 BEAT", "1 BEAT" };
    static const char* huge[] = { "1 BEAT", "2 BEATS", "1 BAR", "2 BARS" };
    const int i = juce::jlimit (0, 3, s.riserLength);
    return s.spaceSize == SpaceSize::room ? room[i] : huge[i];
}

juce::String lengthLabel (const Settings& s, double bpm, double syllableSeconds)
{
    if (s.full)
        return "WHOLE";

    const double step = stepSeconds (s, bpm);
    const double syllable = juce::jmax (0.02, syllableSeconds);
    const double note = noteSeconds (s, step, syllable);

    if (note >= syllable - 1.0e-6)  return "WHOLE";
    if (note > 1.03 * step)         return "OVERLAP";
    if (note > 0.97 * step)         return "ONE STEP";
    return "GAPS";
}

juce::String buildLabel (double build)
{
    if (std::abs (build) < 0.005) return "EVEN";
    return build > 0.0 ? "LOUDER" : "QUIETER";
}

juce::String toneLabel (const Settings& s)
{
    if (s.on[arp])             return "SET BY ARP";
    if (std::abs (s.tone) < 0.5) return "NATURAL";
    return s.tone < 0.0 ? "DEMON" : "ANGEL";
}

static juce::String shortNumber (double v)
{
    const double r = std::round (v * 100.0) / 100.0;
    auto text = juce::String (r, 2);
    while (text.containsChar ('.') && (text.endsWithChar ('0') || text.endsWithChar ('.')))
        text = text.dropLastCharacters (1);
    return text;
}

juce::String clipLengthLabel (const Layout& l)
{
    const double bars = l.total / (4.0 * l.beat);

    if (bars >= 0.995)
        return shortNumber (bars) + (std::abs (bars - 1.0) < 0.005 ? " BAR" : " BARS");

    const double beats = l.beats();
    return shortNumber (beats) + (std::abs (beats - 1.0) < 0.005 ? " BEAT" : " BEATS");
}

juce::String rushSpeedLabel (double amount)
{
    if (amount < 0.3)  return "LATE";
    if (amount < 0.85) return "HALF";
    return "DOUBLE";
}

//==============================================================================
static FactoryPreset makePreset (const char* name, const char* description,
                                 std::initializer_list<Module> modules,
                                 std::initializer_list<std::pair<Module, double>> amounts,
                                 int repeats, int grid,
                                 const std::function<void (Settings&)>& tweak = {})
{
    FactoryPreset p { name, description, {} };
    auto& s = p.settings;

    for (auto m : modules)
        s.on[(size_t) m] = true;

    for (auto [m, a] : amounts)
        s.amount[(size_t) m] = a;

    s.repeats = repeats;
    s.grid = grid;

    if (tweak)
        tweak (s);

    return p;
}

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;

        v.push_back (makePreset ("Default", "Phone band, hard left and right, riser into the word",
                                 { phone, pan, space }, { { phone, 0.7 }, { pan, 0.65 }, { space, 0.3 } }, 2, 2,
                                 [] (Settings& s) { s.length = 0.73; s.panPattern = PanPattern::pingPong; }));

        v.push_back (makePreset ("Phone Riser", "Through the phone, big riser into the word",
                                 { phone, space }, { { phone, 0.83 }, { space, 0.5 } }, 2, 2,
                                 [] (Settings& s) { s.length = 0.9; }));

        v.push_back (makePreset ("Phaser Flick", "Phaser on the repeats, short room",
                                 { wide, phone, space }, { { wide, 0.55 }, { phone, 0.9 }, { space, 0.68 } }, 2, 2,
                                 [] (Settings& s) { s.build = 0.76; s.wideMode = WideMode::phaser; s.spaceSize = SpaceSize::room; }));

        v.push_back (makePreset ("Crush Run", "Bitcrushed, scattered wide across the stereo field",
                                 { dirt, wide, phone, space }, { { dirt, 0.83 }, { wide, 0.28 }, { phone, 0.9 }, { space, 0.5 } }, 7, 2,
                                 [] (Settings& s) { s.build = 1.0; s.dirtMode = DirtMode::crush; s.wideRamp = Ramp::fading; s.panPattern = PanPattern::random; }));

        v.push_back (makePreset ("Wide Scatter", "Random left and right, wide and airy",
                                 { wide, phone, pan, space }, { { wide, 0.52 }, { phone, 0.9 }, { pan, 0.72 }, { space, 0.7 } }, 4, 2,
                                 [] (Settings& s) { s.build = 1.0; s.panPattern = PanPattern::random; }));

        v.push_back (makePreset ("Dry Drive", "Driven and dry, moves left, centre, right",
                                 { dirt, wide, phone, pan }, { { dirt, 0.83 }, { wide, 0.6 }, { phone, 0.9 }, { pan, 0.67 } }, 4, 2,
                                 [] (Settings& s) { s.build = 1.0; s.wideRamp = Ramp::growing; s.panPattern = PanPattern::lcrc; }));

        v.push_back (makePreset ("Drive Riser", "Like Dry Drive, with a riser into the word",
                                 { dirt, wide, phone, pan, space }, { { dirt, 0.85 }, { wide, 0.6 }, { phone, 0.9 }, { pan, 0.7 }, { space, 0.33 } }, 4, 2,
                                 [] (Settings& s) { s.build = 1.0; s.wideRamp = Ramp::growing; s.panPattern = PanPattern::lcrc; }));

        v.push_back (makePreset ("Clean Lead-In", "Almost clean, the riser runs into the first repeat",
                                 { wide, space }, { { wide, 0.28 }, { space, 0.83 } }, 2, 2,
                                 [] (Settings& s) { s.wideRamp = Ramp::fading; s.panPattern = PanPattern::random; s.riserTarget = RiserTarget::toFirst; }));

        v.push_back (makePreset ("Tape Stop Riser", "The first repeat brakes like a tape, then a riser",
                                 { tape, phone, space }, { { tape, 0.4 }, { phone, 0.72 }, { space, 0.33 } }, 2, 3,
                                 [] (Settings& s)
                                 {
                                     s.length = 1.0;
                                     s.tapeStart = false;
                                     s.tapeScope = TapeScope::first;
                                     s.dirtMode = DirtMode::crush;
                                     s.phoneRamp = Ramp::steady;
                                     s.panPattern = PanPattern::random;
                                     s.riserLength = 2;
                                     s.riserTarget = RiserTarget::toFirst;
                                 }));
        return v;
    }();

    return presets;
}

int matchFactoryPreset (const Settings& s)
{
    const auto& presets = factoryPresets();

    for (size_t i = 0; i < presets.size(); ++i)
    {
        const auto& p = presets[i].settings;

        if (s.repeats != p.repeats || s.grid != p.grid || s.timing != Timing::straight || s.full
            || std::abs (s.tone - p.tone) > 0.06 || std::abs (s.build - p.build) > 0.011
            || std::abs (s.length - p.length) > 0.011 || s.riserLength != p.riserLength)
            continue;

        bool same = true;
        for (int m = 0; m < numModules && same; ++m)
        {
            if (s.on[(size_t) m] != p.on[(size_t) m])
                same = false;
            else if (s.on[(size_t) m] && m != arp && std::abs (s.amount[(size_t) m] - p.amount[(size_t) m]) > 0.021)
                same = false;
            else if (s.on[(size_t) m] && m == arp && s.arpNotes != p.arpNotes)
                same = false;
        }

        same = same
            && s.rushMode == p.rushMode && s.tapeStart == p.tapeStart && s.tapeScope == p.tapeScope
            && s.arpChord == p.arpChord && s.arpDir == p.arpDir && s.octaveUp == p.octaveUp
            && s.octaveDry == p.octaveDry && s.dirtMode == p.dirtMode && s.dirtRamp == p.dirtRamp
            && s.phoneRamp == p.phoneRamp && s.wideMode == p.wideMode && s.wideRamp == p.wideRamp
            && s.panPattern == p.panPattern && s.spaceSize == p.spaceSize && s.spaceMode == p.spaceMode
            && s.spaceRamp == p.spaceRamp && s.riserTarget == p.riserTarget;

        if (same)
            return (int) i;
    }

    return -1;
}

void applyFactoryPreset (Settings& s, int index)
{
    const auto& presets = factoryPresets();
    if (presets.empty())
        return;

    const int n = (int) presets.size();
    const auto& p = presets[(size_t) (((index % n) + n) % n)].settings;

    // keep what is not part of a preset
    const bool fit = s.fitBeat;
    const auto mode = s.toneMode;
    const auto volume = s.volume;
    const auto mute = s.mute;
    const double phoneLow = s.phoneLowHz, phoneHigh = s.phoneHighHz;

    s = p;
    s.timing = Timing::straight;
    s.full = false;
    s.fitBeat = fit;
    s.toneMode = mode;
    s.volume = volume;
    s.mute = mute;
    s.phoneLowHz = phoneLow;
    s.phoneHighHz = phoneHigh;
}

void randomise (Settings& s, juce::Random& r)
{
    auto pick = [&] (int n) { return r.nextInt (n); };
    auto chance = [&] (double p) { return r.nextDouble() < p; };

    for (int m = 0; m < numModules; ++m)
    {
        s.on[(size_t) m] = chance (0.42);
        s.amount[(size_t) m] = 0.3 + 0.6 * r.nextDouble();
    }

    s.arpNotes = 2 + juce::roundToInt (2.0 * s.amount[arp]);
    s.tone = chance (0.5) ? 0.0 : (double) juce::roundToInt (14.0 * r.nextDouble() - 7.0);
    s.rushMode = (RushMode) pick (2);
    s.rushSeed = pick (999);
    s.tapeStart = chance (0.3);
    s.tapeScope = (TapeScope) pick (2);
    s.arpChord = (ArpChord) pick (2);
    s.arpDir = (ArpDir) pick (3);
    s.arpSeed = pick (999);
    s.octaveUp = chance (0.4);
    s.octaveDry = chance (0.8);
    s.dirtMode = (DirtMode) pick (2);
    s.dirtRamp = (Ramp) pick (3);
    s.phoneRamp = (Ramp) pick (3);
    s.wideMode = (WideMode) pick (4);
    s.wideRamp = (Ramp) pick (3);
    s.panPattern = (PanPattern) pick (4);
    s.panSeed = pick (999);
    s.spaceSize = (SpaceSize) pick (2);
    s.spaceMode = (SpaceMode) pick (2);
    s.spaceRamp = (Ramp) pick (4);
    s.riserLength = pick (4);
    s.riserTarget = (RiserTarget) pick (2);

    // A riser into the first repeat only gets the first repeat's reverb: LAST ONLY would
    // leave it silent, so the dice never deals that combination.
    if (s.spaceMode == SpaceMode::riser && s.riserTarget == RiserTarget::toFirst && s.spaceRamp == Ramp::lastOnly)
        s.spaceRamp = Ramp::steady;
}

} // namespace choppa
