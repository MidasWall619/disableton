# Disableton's own code, built into MAGDA's app as an extension (cmake/MagdaExtensions.cmake).
# The top-level CMakeLists names this folder in MAGDA_EXTENSION_DIRS by default.
add_library(disableton_extension STATIC src/DisabletonExtension.cpp)
target_compile_features(disableton_extension PRIVATE cxx_std_23)
target_link_libraries(disableton_extension PRIVATE magda_daw)
target_include_directories(disableton_extension PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# DISABLETON=1 turns on the few small, marked changes inside MAGDA's files (see README.md),
# for MAGDA's app code and everything built on it.
foreach(target magda_engine magda_daw)
    target_compile_definitions(${target} PUBLIC DISABLETON=1)
    target_include_directories(${target} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
endforeach()

magda_add_extension(disableton_extension)
magda_add_extension_tests(tests/test_disableton.cpp)

# The Android game controller as a MIDI input (mobile/README.md). Built into the app itself:
# Java finds its JNI functions by name, and a static library would let the linker drop them.
if(ANDROID)
    target_sources(magda_daw_app PRIVATE src/AndroidGamepad.cpp src/AndroidSecondScreen.cpp
                                         src/GamepadMapperWindow.cpp)
    target_include_directories(magda_daw_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

# Phones can't load plug-in files, so the user's own plug-ins are compiled into the app
# (include/disableton/BuiltInPlugins.hpp). 3003-y comes from its source at the commit the desktop
# builds use, its processor patched to be a plug-in instance.
if(MAGDA_MOBILE)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/packaging/stock_plugins.sh _stock_script)
    string(REGEX MATCH "Y3003_COMMIT=\"([0-9a-f]+)\"" _ "${_stock_script}")
    include(FetchContent)
    FetchContent_Declare(y3003 GIT_REPOSITORY https://github.com/MidasWall619/3003-y.git
                               GIT_TAG ${CMAKE_MATCH_1})
    FetchContent_GetProperties(y3003)
    if(NOT y3003_POPULATED)
        FetchContent_Populate(y3003)
    endif()

    set(_y3003 ${CMAKE_CURRENT_BINARY_DIR}/y3003)
    file(COPY ${y3003_SOURCE_DIR}/Source/ DESTINATION ${_y3003})
    function(disableton_patch file from to)
        file(READ ${_y3003}/${file} text)
        string(FIND "${text}" "${from}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "3003-y changed: '${from}' is no longer in ${file}")
        endif()
        string(REPLACE "${from}" "${to}" text "${text}")
        file(WRITE ${_y3003}/${file} "${text}")
    endfunction()
    disableton_patch(PluginProcessor.h "public juce::AudioProcessor\n" "public juce::AudioPluginInstance\n")
    disableton_patch(PluginProcessor.cpp ": AudioProcessor (BusesProperties()" ": AudioPluginInstance (BusesProperties()")
    disableton_patch(PluginProcessor.cpp "createPluginFilter() { return new Y3003Processor(); }"
                     "createY3003Unused() { return nullptr; }")

    set(_y3003_sources ${_y3003}/PluginProcessor.cpp ${_y3003}/PluginEditor.cpp
                       ${_y3003}/dsp/AcidVoice.cpp ${_y3003}/ui/AgedChrome.cpp)
    target_sources(magda_daw PRIVATE src/BuiltInPlugins.cpp ${_y3003_sources})
    target_include_directories(magda_daw PRIVATE ${_y3003})
    target_compile_definitions(magda_daw PUBLIC DISABLETON_BUILTIN_PLUGINS=1)
    set_source_files_properties(${_y3003_sources} ${CMAKE_CURRENT_SOURCE_DIR}/src/BuiltInPlugins.cpp
        TARGET_DIRECTORY magda_daw PROPERTIES COMPILE_DEFINITIONS "JucePlugin_Name=\"3003-y\"")
endif()
