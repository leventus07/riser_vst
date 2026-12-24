# Automatische Tests (laufen auch bei jedem GitHub-Build).
juce_add_console_app(VibeTests PRODUCT_NAME "VibeTests")

target_sources(VibeTests
    PRIVATE
        TestMain.cpp
        CoreTests.cpp
        PreVerseTests.cpp
        EchoTests.cpp
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source/PreVerseRenderer.cpp
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source/EchoRenderer.cpp)

target_include_directories(VibeTests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/plugins/preVerse/Source
        ${PROJECT_SOURCE_DIR}/plugins/echo/Source)

# RISER - choppa
target_sources(VibeTests
    PRIVATE
        ChoppaTests.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaSettings.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaParameters.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/ChoppaRenderer.cpp
        ${PROJECT_SOURCE_DIR}/plugins/choppa/Source/PitchShifter.cpp)

target_include_directories(VibeTests PRIVATE ${PROJECT_SOURCE_DIR}/plugins/choppa/Source)

target_compile_definitions(VibeTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

target_link_libraries(VibeTests
    PRIVATE
        vibe_core
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_test(NAME VibeTests COMMAND VibeTests)
