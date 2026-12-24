# =============================================================================
#  RISER Plugins
#  Ein Repository fuer alle Plugins: gemeinsamer Kern + ein Ordner pro Plugin.
#    plugins/preVerse  -> "RISER - preVerse" (Reverse-Reverb-Riser)
#    plugins/echo      -> "RISER - echo"     (Reverse-Delay-Riser)
#    plugins/choppa    -> "RISER - choppa"   (Silben-Stutter-Riser)
#
#  Bauen (Windows, Mac, Linux):
#     cmake -B build -DCMAKE_BUILD_TYPE=Release
#     cmake --build build --config Release
#
#  JUCE wird beim ersten "cmake -B build" automatisch heruntergeladen.
# =============================================================================
cmake_minimum_required(VERSION 3.22)

# Mac: ein Build fuer Apple Silicon und Intel, ab macOS 11 (muss vor project() stehen).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures" FORCE)
endif()

project(VibePlugins VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: Laufzeitbibliothek fest einbauen, damit das Plugin ohne
# "Visual C++ Redistributable" auf jedem PC laeuft.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(VIBE_BUILD_TOOLS "Build the command line render tool and the unit tests" ON)

# --- JUCE --------------------------------------------------------------------
# Feste Version, damit jeder Build gleich ist. Wer JUCE schon lokal hat, kann
# -DFETCHCONTENT_SOURCE_DIR_JUCE=/pfad/zu/JUCE angeben.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

# --- Gemeinsamer Kern (wird von allen Plugins benutzt) -----------------------
juce_add_module(${CMAKE_CURRENT_SOURCE_DIR}/shared/vibe_core)
juce_add_module(${CMAKE_CURRENT_SOURCE_DIR}/shared/vibe_ui)

# --- Plugins -----------------------------------------------------------------
add_subdirectory(plugins/preVerse)
add_subdirectory(plugins/echo)
add_subdirectory(plugins/choppa)

# Ein Target, das alle Plugins in allen Formaten baut (benutzt GitHub Actions):
#     cmake --build build --config Release --target RISER_Plugins
add_custom_target(RISER_Plugins)
add_dependencies(RISER_Plugins PreVerse_All Echo_All Choppa_All)

# --- Werkzeuge und Tests -----------------------------------------------------
if(VIBE_BUILD_TOOLS)
    enable_testing()
    add_subdirectory(tools)
    add_subdirectory(tests)
endif()
