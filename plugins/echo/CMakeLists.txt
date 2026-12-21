# =============================================================================
#  RISER - echo: Reverse-Delay-Riser als Clip-Generator.
#
#  WICHTIG: PLUGIN_CODE und PLUGIN_MANUFACTURER_CODE spaeter nicht mehr aendern,
#  sonst erkennen FL Studio und Logic gespeicherte Projekte nicht mehr.
#  PRODUCT_NAME (der sichtbare Name) darf jederzeit geaendert werden.
# =============================================================================
juce_add_plugin(Echo
    COMPANY_NAME             "RISER"
    BUNDLE_ID                "com.riser.echo"
    PLUGIN_MANUFACTURER_CODE Risr
    PLUGIN_CODE              Rech
    PRODUCT_NAME             "RISER - echo"
    DESCRIPTION              "Reverse delay riser: record a word, drag the run-up into your DAW"
    FORMATS                  VST3 AU Standalone
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE
    VST3_CATEGORIES          Fx Delay
    AU_MAIN_TYPE             kAudioUnitType_Effect)

target_sources(Echo
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/EchoRenderer.cpp)

target_include_directories(Echo PRIVATE Source)

target_compile_definitions(Echo
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Echo
    PRIVATE
        vibe_core
        vibe_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
