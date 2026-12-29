# JUCE targets. Included from the top-level list when RH_BUILD_PLUGIN is ON.
if(RH_JUCE_PATH)
  add_subdirectory("${RH_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(RH_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND RH_FORMATS AU)
endif()

juce_add_plugin(ResonanceHunter
  PRODUCT_NAME "Resonance Hunter"
  COMPANY_NAME "ResonanceHunter Audio"
  BUNDLE_ID com.resonancehunter.plugin
  PLUGIN_MANUFACTURER_CODE Rhnt
  PLUGIN_CODE Rhn1
  FORMATS ${RH_FORMATS}
  VST3_CATEGORIES Fx EQ Restoration
  AU_MAIN_TYPE kAudioUnitType_Effect
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "The standalone application analyses the selected audio input."
  COPY_PLUGIN_AFTER_BUILD ${RH_COPY_PLUGIN})

target_sources(ResonanceHunter PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/Core/ParameterManager/ParameterManager.cpp
  Source/Core/StateManager/StateManager.cpp
  Source/Core/PresetManager/PresetManager.cpp
  Source/GUI/Components/LookAndFeel.cpp
  Source/GUI/MainWindow/MainPage.cpp
  Source/GUI/MainWindow/SettingsPage.cpp
  Source/GUI/Spectrum/SpectrumView.cpp
  Source/GUI/ResonanceMap/ResonanceList.cpp
  Source/GUI/ResonanceMap/AnalysisPage.cpp
  Source/GUI/FilterEditor/FilterEditor.cpp
  Source/GUI/FilterMatrix/FilterMatrix.cpp
  Source/GUI/MemoryPanel/MemoryPanel.cpp
  Source/GUI/Metering/MeterPanel.cpp)
target_compile_features(ResonanceHunter PUBLIC cxx_std_20)
target_compile_definitions(ResonanceHunter PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_MODAL_LOOPS_PERMITTED=0 JUCE_REPORT_APP_USAGE=0
  RH_VERSION="${PROJECT_VERSION}")
target_link_libraries(ResonanceHunter
  PRIVATE rh_dsp juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(RH_BUILD_TESTS)
  # Runs the real processor, presets and state code, and renders the real editor.
  juce_add_console_app(rh_plugin_tests PRODUCT_NAME "rh_plugin_tests")
  target_sources(rh_plugin_tests PRIVATE Tests/PluginTests.cpp)
  target_compile_definitions(rh_plugin_tests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(rh_plugin_tests PRIVATE rh_dsp juce::juce_audio_utils juce::juce_audio_processors
    juce::juce_recommended_config_flags)
  get_target_property(RH_VST3_PATH ResonanceHunter_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  add_dependencies(rh_plugin_tests ResonanceHunter_VST3)
  add_test(NAME plugin_vst3 COMMAND rh_plugin_tests "${RH_VST3_PATH}")
endif()

if(RH_BUILD_TESTS)
  # Programs that link the plugin code directly instead of loading the VST3.
  foreach(tool rh_model_tests rh_screenshots rh_render)
    if(tool STREQUAL "rh_model_tests")
      add_executable(${tool} Tests/ModelTests.cpp)
      add_test(NAME model COMMAND ${tool})
    elseif(tool STREQUAL "rh_render")
      add_executable(${tool} EXCLUDE_FROM_ALL Tools/Render.cpp)
    else()
      add_executable(${tool} EXCLUDE_FROM_ALL Tools/Screenshots.cpp)
    endif()
    target_link_libraries(${tool} PRIVATE ResonanceHunter rh_dsp juce::juce_audio_utils)
    target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:ResonanceHunter,COMPILE_DEFINITIONS>)
  endforeach()
endif()
