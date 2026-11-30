cmake_minimum_required(VERSION 3.22)

# Runtime de Visual C++ enlazado de forma estática: el .exe funciona en cualquier PC con Windows
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(SynthGuitar VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Copiar el VST3 a C:\Program Files\Common Files\VST3 requiere permisos de administrador,
# así que por defecto está desactivado (copia el .vst3 a mano).
option(COPY_AFTER_BUILD "Copiar el plugin a la carpeta del sistema tras compilar" OFF)

juce_add_plugin(SynthGuitar
    COMPANY_NAME "MiEstudio"
    PLUGIN_MANUFACTURER_CODE Mest
    PLUGIN_CODE Sgtr
    FORMATS VST3 Standalone
    PRODUCT_NAME "SynthGuitar"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD}
    VST3_CATEGORIES Fx)

target_sources(SynthGuitar PRIVATE
    PluginProcessor.cpp
    PluginProcessor.h
    PluginEditor.cpp
    PluginEditor.h
    PolyPitch.h)

# --- Soporte ASIO (solo Windows) -------------------------------------------------
# JUCE necesita las cabeceras del ASIO SDK de Steinberg (no se pueden incluir aquí).
# Si en el repositorio existe la carpeta "common" del SDK (o una carpeta "asiosdk"
# con el SDK completo), se activa ASIO automáticamente en el Standalone.
if(WIN32)
    set(ASIO_INCLUDE_DIR "")
    file(GLOB_RECURSE _asio_candidates
         "${CMAKE_SOURCE_DIR}/asiosdk/*.h"
         "${CMAKE_SOURCE_DIR}/common/*.h")
    foreach(_f IN LISTS _asio_candidates)
        get_filename_component(_name "${_f}" NAME)
        get_filename_component(_dir "${_f}" DIRECTORY)
        if(_name STREQUAL "asio.h" AND EXISTS "${_dir}/iasiodrv.h" AND ASIO_INCLUDE_DIR STREQUAL "")
            set(ASIO_INCLUDE_DIR "${_dir}")
        endif()
    endforeach()

    if(ASIO_INCLUDE_DIR)
        message(STATUS "ASIO SDK encontrado en: ${ASIO_INCLUDE_DIR} -> ASIO ACTIVADO")
        target_include_directories(SynthGuitar PUBLIC "${ASIO_INCLUDE_DIR}")
        target_compile_definitions(SynthGuitar PUBLIC JUCE_ASIO=1)
    else()
        message(WARNING "ASIO SDK NO encontrado: se compila SIN ASIO (usa WASAPI). "
                        "Sube la carpeta 'common' del ASIO SDK al repositorio para activarlo.")
    endif()
endif()

target_compile_definitions(SynthGuitar PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SynthGuitar
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)
