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
