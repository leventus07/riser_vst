# Kommandozeilen-Werkzeug: rechnet einen Riser aus einer WAV-Datei, ganz ohne DAW.
# Wird zum Abstimmen des Klangs und fuer Tests benutzt.
#   vibe_render preverse eingang.wav ausgang.wav --length 50 --character phone
juce_add_console_app(vibe_render PRODUCT_NAME "vibe_render")

target_sources(vibe_render
    PRIVATE
        vibe_render/Main.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PreVerseRenderer.cpp)

target_include_directories(vibe_render PRIVATE ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source)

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
