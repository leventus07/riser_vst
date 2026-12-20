#pragma once

namespace vibe
{

/** Stores a take inside the plugin state (the DAW project file) as lossless FLAC,
    so the recording is still there when the project is opened again.
*/
struct TakeSerializer
{
    static juce::MemoryBlock encode (const Take& take);
    static std::shared_ptr<Take> decode (const juce::MemoryBlock& data);
};

} // namespace vibe
