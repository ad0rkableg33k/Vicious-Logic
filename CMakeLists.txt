cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(ViciousLogic VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(ViciousLogic
  PRODUCT_NAME "Vicious Logic"
  COMPANY_NAME "ad0rkableg33k"
  PLUGIN_MANUFACTURER_CODE Ad0k
  PLUGIN_CODE Vlgc
  AU_MAIN_TYPE kAudioUnitType_Effect
  FORMATS ${FORMATS})

juce_add_binary_data(ViciousAssets SOURCES assets/logo_plugin.png)
target_sources(ViciousLogic PRIVATE Source/Plugin.cpp)
target_compile_definitions(ViciousLogic PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ViciousLogic PRIVATE ViciousAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
