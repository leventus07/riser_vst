#pragma once

namespace vibe
{

/** Offline (non-realtime) FFT convolution.

    One mono input is convolved with one impulse response per output channel.
    Output length = input length + IR length - 1. The IR spectra can be prepared once and
    reused for many inputs, which makes re-rendering fast when only the input changes.
*/
class OfflineConvolver
{
public:
    /** Prepares the impulse response (all channels). maxInputLength decides the FFT size. */
    void prepare (const juce::AudioBuffer<float>& impulse, int maxInputLength);

    bool isPreparedFor (int inputLength) const noexcept
    {
        return fft != nullptr && inputLength + irLength - 1 <= fftSize;
    }

    int getIRLength() const noexcept { return irLength; }

    /** Convolves input (mono) with every IR channel. Returns false if cancelled. */
    bool process (const float* input, int inputLength, juce::AudioBuffer<float>& output,
                  const std::function<bool()>& shouldAbort = {}) const;

    /** Plain direct convolution, only used by the unit tests as a reference. */
    static void convolveDirect (const float* x, int n, const float* h, int m, float* out);

private:
    std::unique_ptr<juce::dsp::FFT> fft;
    int fftSize = 0;
    int irLength = 0;
    std::vector<std::vector<float>> irSpectra;   // interleaved complex, size 2 * fftSize
};

} // namespace vibe
