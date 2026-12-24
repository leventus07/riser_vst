# Kommandozeilen-Werkzeug: rechnet einen Riser aus einer WAV-Datei, ganz ohne DAW.
# Wird zum Abstimmen des Klangs und fuer Tests benutzt.
#   vibe_render preverse eingang.wav ausgang.wav --length 50 --character phone
#   vibe_render echo eingang.wav ausgang.wav --repeats 8 --grid 8 --bpm 120
juce_add_console_app(vibe_render PRODUCT_NAME "vibe_render")

target_sources(vibe_render
    PRIVATE
        vibe_render/Main.cpp
        vibe_render/EchoRender.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PreVerseRenderer.cpp
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source/EchoRenderer.cpp)

target_include_directories(vibe_render
    PRIVATE
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source)

target_compile_definitions(vibe_render PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

target_link_libraries(vibe_render
    PRIVATE
        vibe_core
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Screenshot-Werkzeug: oeffnet das preVerse-Fenster ohne DAW und speichert Bilder.
juce_add_gui_app(ui_snapshot PRODUCT_NAME "ui_snapshot")

target_sources(ui_snapshot
    PRIVATE
        ui_snapshot/Main.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PluginProcessor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PluginEditor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PreVerseRenderer.cpp)

target_include_directories(ui_snapshot PRIVATE ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source)

target_compile_definitions(ui_snapshot
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_Name="RISER - preVerse")

target_link_libraries(ui_snapshot
    PRIVATE
        vibe_core
        vibe_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Dasselbe Screenshot-Werkzeug fuer das echo-Fenster.
juce_add_gui_app(ui_snapshot_echo PRODUCT_NAME "ui_snapshot_echo")

target_sources(ui_snapshot_echo
    PRIVATE
        ui_snapshot/Main.cpp
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source/PluginProcessor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source/PluginEditor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source/EchoRenderer.cpp)

target_include_directories(ui_snapshot_echo PRIVATE ${PROJECT_SOURCE_DIR}/plugins/echo/Source)

target_compile_definitions(ui_snapshot_echo
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_Name="RISER - echo"
        SNAPSHOT_PROCESSOR=echo::EchoProcessor
        SNAPSHOT_NAME="echo")

target_link_libraries(ui_snapshot_echo
    PRIVATE
        vibe_core
        vibe_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# RISER - choppa auf der Kommandozeile: rechnet den Stutter aus einer WAV-Datei.
#   choppa_render wort.wav stutter.wav --preset "Crush Run" --bpm 140
juce_add_console_app(choppa_render PRODUCT_NAME "choppa_render")

target_sources(choppa_render
    PRIVATE
        choppa_render/Main.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaSettings.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaRenderer.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/PitchShifter.cpp)

target_include_directories(choppa_render PRIVATE ${PROJECT_SOURCE_DIR}/plugins/choppa/Source)

target_compile_definitions(choppa_render PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

target_link_libraries(choppa_render
    PRIVATE
        vibe_core
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Screenshot-Werkzeug fuer RISER - choppa (wie ui_snapshot).
#   choppa_snapshot wort.wav bilder/ 2
juce_add_gui_app(choppa_snapshot PRODUCT_NAME "choppa_snapshot")

target_sources(choppa_snapshot
    PRIVATE
        choppa_snapshot/Main.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/PluginProcessor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/PluginEditor.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaComponents.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaParameters.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaSettings.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaRenderer.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/PitchShifter.cpp)

target_include_directories(choppa_snapshot PRIVATE ${PROJECT_SOURCE_DIR}/plugins/choppa/Source)

target_compile_definitions(choppa_snapshot
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_Name="RISER - choppa")

target_link_libraries(choppa_snapshot
    PRIVATE
        vibe_core
        vibe_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
