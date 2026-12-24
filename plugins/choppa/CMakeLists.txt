# =============================================================================
#  RISER - choppa: Silben-Stutter-Riser als Clip-Generator (wie DUPLIC8).
#
#  WICHTIG: PLUGIN_CODE und PLUGIN_MANUFACTURER_CODE spaeter nicht mehr aendern,
#  sonst erkennen FL Studio und Logic gespeicherte Projekte nicht mehr.
#  PRODUCT_NAME (der sichtbare Name) darf jederzeit geaendert werden.
# =============================================================================
juce_add_plugin(Choppa
    COMPANY_NAME             "RISER"
    BUNDLE_ID                "com.riser.choppa"
    PLUGIN_MANUFACTURER_CODE Risr
    PLUGIN_CODE              Rchp
    PRODUCT_NAME             "RISER - choppa"
    DESCRIPTION              "Syllable stutter riser: record a word, drag the stutter into your DAW"
    FORMATS                  VST3 AU Standalone
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD  FALSE
    VST3_CATEGORIES          Fx
    AU_MAIN_TYPE             kAudioUnitType_Effect)

target_sources(Choppa
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ChoppaComponents.cpp
        Source/ChoppaParameters.cpp
        Source/ChoppaSettings.cpp
        Source/ChoppaRenderer.cpp
        Source/PitchShifter.cpp)

target_include_directories(Choppa PRIVATE Source)

target_compile_definitions(Choppa
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Choppa
    PRIVATE
        vibe_core
        vibe_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
