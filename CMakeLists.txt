cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(TeipMcRae VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: usa una copia local con -DJUCE_LOCAL=/ruta, o la baja sola
if(JUCE_LOCAL)
  add_subdirectory(${JUCE_LOCAL} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(juce)
endif()

set(FORMATOS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATOS AU)
endif()

juce_add_plugin(TeipMcRae
  PRODUCT_NAME "Teip McRae"
  COMPANY_NAME "DLT Records"
  BUNDLE_ID com.dltrecords.teipmcrae
  PLUGIN_MANUFACTURER_CODE Dltr
  PLUGIN_CODE Teip
  FORMATS ${FORMATOS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  NEEDS_WEB_BROWSER TRUE
  VST3_CATEGORIES Instrument Sampler
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/Support/icono.png
  COPY_PLUGIN_AFTER_BUILD FALSE)

file(GLOB WEB CONFIGURE_DEPENDS web/*.html web/*.js web/*.webp web/*.woff2)
juce_add_binary_data(TeipWeb SOURCES ${WEB})

target_sources(TeipMcRae PRIVATE Source/Procesador.cpp Source/Editor.cpp)
target_include_directories(TeipMcRae PRIVATE libs)
target_compile_definitions(TeipMcRae PUBLIC
  JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1
  JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(TeipMcRae
  PRIVATE TeipWeb juce::juce_audio_utils juce::juce_audio_formats juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
  set_source_files_properties(Source/Procesador.cpp PROPERTIES COMPILE_OPTIONS "-O3")
endif()

add_executable(motor_prueba EXCLUDE_FROM_ALL tests/motor.cpp)
target_include_directories(motor_prueba PRIVATE libs)
if(NOT MSVC)
  target_compile_options(motor_prueba PRIVATE -O3)
endif()

juce_add_console_app(daw_prueba)
set_target_properties(daw_prueba PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(daw_prueba PRIVATE tests/daw.cpp)
target_include_directories(daw_prueba PRIVATE libs $<TARGET_PROPERTY:TeipMcRae,INCLUDE_DIRECTORIES>)
target_compile_definitions(daw_prueba PRIVATE $<TARGET_PROPERTY:TeipMcRae,COMPILE_DEFINITIONS>)
target_link_libraries(daw_prueba PRIVATE TeipMcRae)
