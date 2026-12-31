cmake_minimum_required(VERSION 3.22)
project(PukePitch VERSION 0.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/juce" CACHE PATH "Local JUCE source")
if(EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" juce)
else()
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(formats VST3)
if(APPLE)
    list(APPEND formats AU)
endif()
juce_add_plugin(PukePitch
    PRODUCT_NAME "Puke Pitch"
    COMPANY_NAME "Puke Studio"
    BUNDLE_ID com.pukestudio.pitch
    PLUGIN_MANUFACTURER_CODE Puke
    PLUGIN_CODE Ptch
    FORMATS ${formats}
    VST3_CATEGORIES Fx "Pitch Shift"
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

if(APPLE)
    foreach(format IN LISTS formats)
        add_custom_command(TARGET PukePitch_${format} POST_BUILD
            COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:PukePitch_${format}>"
            VERBATIM)
    endforeach()
endif()

juce_add_binary_data(PitchAssets SOURCES assets/puke.svg assets/gear.svg assets/rat.svg)
target_sources(PukePitch PRIVATE src/Plugin.cpp src/PitchShift.cpp)
target_include_directories(PukePitch PUBLIC src)
target_compile_definitions(PukePitch PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PukePitch PRIVATE
    PitchAssets juce::juce_audio_processors juce::juce_dsp
    juce::juce_recommended_config_flags)

option(PUKE_PITCH_TESTS "Build pitch tests" OFF)
if(PUKE_PITCH_TESTS)
    enable_testing()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/googletest/CMakeLists.txt")
        add_subdirectory(libs/googletest EXCLUDE_FROM_ALL)
    else()
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.15.2 GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(PitchTests tests/PitchShiftTests.cpp tests/PluginTests.cpp)
    target_include_directories(PitchTests PRIVATE "${JUCE_MODULES_DIR}")
    target_link_libraries(PitchTests PRIVATE PukePitch GTest::gtest_main)
    add_test(NAME PitchTests COMMAND PitchTests)
endif()
