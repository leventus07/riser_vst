/*******************************************************************************
 The block below describes the properties of this module, and is read by
 the Projucer and CMake to automatically generate project code that uses it.

 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 vibe_core
  vendor:             vibecoding
  version:            0.1.0
  name:               Vibe Core
  description:        Shared core of the clip generator plugins: capture, take, syllable
                      detection, offline DSP, background rendering, preview, WAV export.
  license:            Proprietary
  minimumCppStandard: 17

  dependencies:       juce_core juce_events juce_data_structures juce_audio_basics juce_audio_formats juce_dsp

 END_JUCE_MODULE_DECLARATION

*******************************************************************************/

#pragma once
#define VIBE_CORE_H_INCLUDED

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "capture/Take.h"
#include "capture/CaptureEngine.h"
#include "analysis/SyllableDetector.h"
#include "dsp/OfflineConvolver.h"
#include "dsp/OfflineFilters.h"
#include "dsp/ReverbImpulse.h"
#include "dsp/OfflineChorus.h"
#include "dsp/Shaping.h"
#include "playback/PreviewPlayer.h"
#include "export/ClipExporter.h"
#include "state/TakeSerializer.h"
#include "render/ClipSession.h"
