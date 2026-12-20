/*******************************************************************************
 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 vibe_ui
  vendor:             vibecoding
  version:            0.1.0
  name:               Vibe UI
  description:        Shared user interface parts of the clip generator plugins: look and feel,
                      waveform view with RAW handles and build-up curve, knob, buttons, drag strip.
  license:            Proprietary
  minimumCppStandard: 17

  dependencies:       vibe_core juce_gui_basics juce_audio_processors

 END_JUCE_MODULE_DECLARATION
*******************************************************************************/

#pragma once
#define VIBE_UI_H_INCLUDED

#include <vibe_core/vibe_core.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "Theme.h"
#include "VibeLookAndFeel.h"
#include "WaveformView.h"
#include "BigKnob.h"
#include "ChoiceButtons.h"
#include "DragOutStrip.h"
#include "StatusBar.h"
#include "HelpOverlay.h"
