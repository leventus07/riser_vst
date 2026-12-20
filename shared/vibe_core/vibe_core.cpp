#ifdef VIBE_CORE_H_INCLUDED
 /* When you add this cpp file to your project, you mustn't include it in a file where you've
    already included any other headers - just put it inside a file on its own, possibly with your config
    flags preceding it, but don't include anything else. That also includes avoiding any automatic prefix
    header files that the compiler may be using.
 */
 #error "Incorrect use of JUCE cpp file"
#endif

#include "vibe_core.h"

#include "capture/CaptureEngine.cpp"
#include "analysis/SyllableDetector.cpp"
#include "dsp/OfflineConvolver.cpp"
#include "dsp/OfflineFilters.cpp"
#include "dsp/ReverbImpulse.cpp"
#include "dsp/OfflineChorus.cpp"
#include "dsp/Shaping.cpp"
#include "playback/PreviewPlayer.cpp"
#include "export/ClipExporter.cpp"
#include "state/TakeSerializer.cpp"
#include "render/ClipSession.cpp"
