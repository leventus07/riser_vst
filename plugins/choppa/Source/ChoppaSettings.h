#pragma once

#include <vibe_core/vibe_core.h>
#include <array>

namespace choppa
{

//==============================================================================
// Choices (the order is the parameter index, never change it)
enum class Timing      { straight = 0, dotted, triplet };
enum class ToneMode    { pitch = 0, formant, both };
enum class RushMode    { faster = 0, slower, scatter };
enum class TapeScope   { first = 0, last, all };
enum class ArpChord    { minor = 0, major, key };
enum class ArpDir      { up = 0, down, random };
enum class DirtMode    { drive = 0, crush };
enum class Ramp        { steady = 0, growing, fading, lastOnly };
enum class WideMode    { wide = 0, chorus, flanger, phaser };
enum class PanPattern  { pingPong = 0, lcrc, llrr, random };
enum class SpaceSize   { room = 0, huge };
enum class SpaceMode   { riser = 0, gate };
enum class RiserTarget { toWord = 0, toFirst };

enum Module { rush = 0, tape, arp, octave, dirt, phone, wide, pan, space, numModules };

inline constexpr int maxRepeats = 64;
inline constexpr int numGrids = 6;
inline constexpr int gridDenominators[numGrids] = { 2, 4, 8, 16, 32, 64 };
inline constexpr int gridMaxRepeats[numGrids]   = { 8, 16, 32, 64, 64, 64 };

/** Every setting that changes the sound. Amounts are 0..1 here (the parameters show %). */
struct Settings
{
    // main
    int repeats = 2;
    int grid = 2;                           ///< index into gridDenominators (2 = 1/8)
    Timing timing = Timing::straight;
    bool full = false;
    bool fitBeat = true;
    double tone = 0.0;                      ///< semitones -12..12
    double build = 0.42;                    ///< -1..1
    double length = 0.86;                   ///< 0.05..2 (100 % = one step, 200 % = whole syllable)
    ToneMode toneMode = ToneMode::formant;

    // modules
    std::array<bool, numModules> on {};
    std::array<double, numModules> amount { 0.6, 0.6, 1.0, 0.5, 0.45, 0.7, 0.6, 0.65, 0.3 };

    RushMode rushMode = RushMode::faster;
    int rushSeed = 1;
    bool tapeStart = false;
    TapeScope tapeScope = TapeScope::last;
    int arpNotes = 4;                       ///< 2, 3 or 4 notes (the ARP knob)
    ArpChord arpChord = ArpChord::minor;
    ArpDir arpDir = ArpDir::up;
    int arpSeed = 1;
    bool octaveUp = false;
    bool octaveDry = true;                  ///< true = +DRY, false = ONLY
    DirtMode dirtMode = DirtMode::drive;
    Ramp dirtRamp = Ramp::fading;
    double phoneLowHz = 450.0;
    double phoneHighHz = 2000.0;
    Ramp phoneRamp = Ramp::fading;
    WideMode wideMode = WideMode::wide;
    Ramp wideRamp = Ramp::steady;
    PanPattern panPattern = PanPattern::llrr;
    int panSeed = 1;
    SpaceSize spaceSize = SpaceSize::huge;
    SpaceMode spaceMode = SpaceMode::riser;
    int riserLength = 3;                    ///< 0..3, see riserLengthLabel()
    RiserTarget riserTarget = RiserTarget::toWord;
    Ramp spaceRamp = Ramp::growing;

    // per repeat (the bars under the display)
    std::array<float, maxRepeats> volume;
    std::array<bool, maxRepeats> mute {};

    Settings() { volume.fill (1.0f); }
};

//==============================================================================
/** One hit of the stutter: when it starts (seconds after the first hit), how long its step
    is and which repeat it belongs to (SCATTER can split one repeat into two hits). */
struct Hit
{
    double time = 0.0;
    double interval = 0.0;
    int index = 0;
};

/** Where everything sits inside the clip. All times in seconds. */
struct Layout
{
    double beat = 0.5;          ///< one beat (quarter note) at the tempo
    double step = 0.25;         ///< note value of one repeat
    int count = 2;              ///< number of repeats
    double syllable = 0.2;      ///< length of the chosen syllable
    double lead = 0.0;          ///< SPACE riser in front of the first repeat
    double stutter = 0.5;       ///< from the first hit to the word
    double pad = 0.0;           ///< silence in front so the clip is a whole number of beats (FIT BEAT)
    double total = 0.5;         ///< clip length
    std::vector<Hit> hits;

    double firstHitTime() const noexcept   { return pad + lead; }
    double beats() const noexcept          { return total / beat; }
};

/** What each repeat gets from the modules (the PATTERN matrix shows these). */
struct RepeatValues
{
    double tone = 0.0;          ///< semitones from TONE (gliding back to 0)
    double arpNote = 0.0;       ///< semitones from ARP
    double octave = 0.0;        ///< +12, -12 or 0
    double octaveMix = 0.0;
    double pan = 0.0;           ///< -1 .. 1
    double dirt = 0.0, phone = 0.0, wide = 0.0, space = 0.0;
};

/** Small deterministic random generator. Same seed = same pattern in every render. */
class SeededRandom
{
public:
    explicit SeededRandom (int seed) noexcept : state ((juce::uint32) (0x9e3779b1ull * (juce::uint64) (juce::uint32) seed)) {}

    double next() noexcept
    {
        juce::uint32 t = (state += 0x6d2b79f5u);
        t = (t ^ (t >> 15)) * (t | 1u);
        t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }

private:
    juce::uint32 state;
};

//==============================================================================
double stepSeconds (const Settings&, double bpm) noexcept;
int    maxRepeatsFor (const Settings&) noexcept;
int    repeatCount (const Settings&) noexcept;

/** Riser length in beats for the current size (ROOM: 1/8 .. 1 beat, HUGE: 1 beat .. 2 bars). */
double riserBeats (const Settings&) noexcept;

Layout makeLayout (const Settings&, double bpm, double syllableSeconds);

/** Per repeat module values for `count` repeats. */
std::vector<RepeatValues> makeRepeatValues (const Settings&, int count);

/** Module amount on repeat i of n for a STEADY / GROWING / FADING / LAST ONLY shape. */
double rampValue (double amount, Ramp ramp, int i, int n) noexcept;

/** BUILD: volume of repeat i of n (before the bars). */
double buildGain (const Settings&, int i, int n) noexcept;

/** LENGTH: how long a repeat with this step sounds. */
double noteSeconds (const Settings&, double interval, double syllableSeconds) noexcept;

//==============================================================================
// Texts shown in the window
juce::String riserLengthLabel (const Settings&);
juce::String lengthLabel (const Settings&, double bpm, double syllableSeconds);   ///< GAPS / ONE STEP / OVERLAP / WHOLE
juce::String buildLabel (double build);                                            ///< LOUDER / EVEN / QUIETER
juce::String toneLabel (const Settings&);                                          ///< NATURAL / DEMON / ANGEL / SET BY ARP
juce::String clipLengthLabel (const Layout&);                                      ///< "2.25 BARS" / "3 BEATS"
juce::String rushSpeedLabel (double amount);                                       ///< LATE / HALF / DOUBLE

//==============================================================================
/** The 9 factory presets. */
struct FactoryPreset
{
    const char* name;
    const char* description;
    Settings settings;
};

const std::vector<FactoryPreset>& factoryPresets();

/** Index of the factory preset that matches the settings, or -1 ("Custom"). */
int matchFactoryPreset (const Settings&);

/** Loads a factory preset onto the settings: sound, repeats and grid, straight timing,
    FULL off. FIT BEAT, TONE MODE and the bars are kept. */
void applyFactoryPreset (Settings&, int index);

/** The dice: random modules, amounts and options. Repeats, grid, build and length are kept. */
void randomise (Settings&, juce::Random&);

} // namespace choppa
