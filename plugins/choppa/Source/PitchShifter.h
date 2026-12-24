#pragma once

#include <vibe_core/vibe_core.h>

namespace choppa
{

/** Changes the pitch and/or the formants (the "colour" of the voice) of one short syllable
    without changing its length. TD-PSOLA:

    1. analyse(): find the pitch period over time and place one mark per period
       (on the main peak of each vocal cord pulse).
    2. process(): cut a small grain (two periods, Hann window) around each mark and lay the
       grains down again at a new spacing. Closer spacing = higher pitch, the grains
       themselves (= the formants) stay the same.

    Formants are shifted by resampling first (moves pitch and formants), then the pitch is put
    back with PSOLA. Unvoiced parts (s, t, breath) are copied at their own spacing.
*/
class PitchShifter
{
public:
    /** Finds the pitch marks. `signal` is the mono sum; the marks are then used for every
        channel, so a stereo recording keeps its stereo image. */
    void analyse (const std::vector<float>& signal, double sampleRate,
                  const std::function<bool()>& shouldAbort = {});

    bool isAnalysed() const noexcept   { return analysed; }
    void reset()                       { analysed = false; length = 0; marks.clear(); periods.clear(); voiced.clear(); }

    /** Shifts one channel (same length as the analysed signal).
        pitchRatio 2 = one octave up. formantRatio > 1 = smaller, brighter voice (ANGEL),
        < 1 = bigger, darker voice (DEMON). Output has the same length as the input. */
    std::vector<float> process (const std::vector<float>& channel, double pitchRatio, double formantRatio) const;

    /** Pitch of a short piece of audio in Hz, or 0 if it has no clear pitch. */
    static double detectPitch (const float* x, int n, double sampleRate);

    const std::vector<int>& getMarks() const noexcept   { return marks; }

private:
    static std::vector<float> synthesise (const std::vector<float>& x, const std::vector<double>& marks,
                                          const std::vector<double>& periods, const std::vector<bool>& voiced,
                                          double pitchRatio, double timeRatio, int outLength);

    int length = 0;
    double sampleRate = 44100.0;
    std::vector<int> marks;          // sample positions
    std::vector<double> periods;     // samples, per mark
    std::vector<bool> voiced;        // per mark
    bool analysed = false;
};

} // namespace choppa
