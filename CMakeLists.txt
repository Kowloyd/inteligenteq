cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
# Windows binaries carry the C++ runtime, so users need no separate redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "MSVC runtime")
project(ResonanceHunter VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(RH_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU/Standalone)" ON)
option(RH_BUILD_TESTS  "Build the test suites" ON)
option(RH_COPY_PLUGIN  "Install the plugin into the user plug-in folder after building" OFF)
set(RH_JUCE_PATH "" CACHE PATH "Existing JUCE 8 checkout; empty = download with FetchContent")

find_package(Threads REQUIRED)

# ---- DSP core: no JUCE, usable and testable on its own --------------------------------------
add_library(rh_dsp STATIC
  Source/DSP/SpectralAnalyzer/SpectralAnalyzer.cpp
  Source/DSP/ResonanceDetection/PeakExtractor.cpp
  Source/DSP/ResonanceClassification/ResonanceClassifier.cpp
  Source/DSP/PitchDetection/PitchEstimator.cpp
  Source/DSP/ResonanceTracking/ResonanceTracker.cpp
  Source/DSP/ResonanceMemory/ResonanceMemory.cpp
  Source/DSP/AdaptiveFilters/AdaptiveFilterBank.cpp
  Source/DSP/Engine/AnalysisEngine.cpp
  Source/DSP/Engine/Engine.cpp)
target_include_directories(rh_dsp PUBLIC Source)
target_link_libraries(rh_dsp PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(rh_dsp PRIVATE /W4 /permissive- $<$<CONFIG:Release>:/O2>)
else()
  target_compile_options(rh_dsp PRIVATE -Wall -Wextra -Wshadow $<$<CONFIG:Release>:-O3>)
endif()

if(RH_BUILD_TESTS)
  enable_testing()
  add_subdirectory(Tests)
endif()
if(RH_BUILD_PLUGIN)
  include(cmake/Plugin.cmake)
endif()
