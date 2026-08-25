cmake_minimum_required(VERSION 3.20)
project(WinMidiSetup VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# MSVC specific compiler flags and warnings
if(MSVC)
    add_compile_options(
        /W4
        /wd4324
        /permissive-
        /utf-8
        /EHsc
    )
    add_definitions(
        -DNOMINMAX
        -DWIN32_LEAN_AND_MEAN
        -DUNICODE
        -D_UNICODE
    )
endif()

# Core Windows Libraries needed for WASAPI, Direct2D, COM, etc.
set(WINDOWS_AUDIO_LIBS
    ole32.lib
    oleaut32.lib
    propsys.lib
    avrt.lib
    ksuser.lib
    mmdevapi.lib
    d2d1.lib
    dwrite.lib
    windowscodecs.lib
    comctl32.lib
    shlwapi.lib
    user32.lib
    gdi32.lib
    advapi32.lib
    shell32.lib
)

# Source files for Core Engine
set(CORE_SOURCES
    src/Logging/Logger.cpp
    src/Devices/DeviceNotificationClient.cpp
    src/Devices/DeviceEnumerator.cpp
    src/Audio/FormatConverter.cpp
    src/Audio/TestToneSource.cpp
    src/Audio/WASAPILoopbackSource.cpp
    src/Audio/WASAPIRenderer.cpp
    src/Audio/AudioRouter.cpp
    src/Synchronization/DelayBuffer.cpp
    src/Synchronization/AudioResampler.cpp
    src/Synchronization/ClockDriftEstimator.cpp
    src/Profiles/ProfileManager.cpp
    src/UI/TrayIcon.cpp
    src/UI/CustomControls.cpp
    src/UI/MainWindow.cpp
)

# WinMidiSetup Core Engine Static Library
add_library(WinMidiSetupCore STATIC ${CORE_SOURCES})
target_link_libraries(WinMidiSetupCore PUBLIC ${WINDOWS_AUDIO_LIBS})

# Phase 1: Device Explorer CLI Tool
add_executable(DeviceExplorer tools/device_explorer.cpp)
target_link_libraries(DeviceExplorer PRIVATE WinMidiSetupCore)

# Phase 2, 3, 4, 5: Audio Test Runner CLI Tool
add_executable(AudioTestRunner tools/audio_test_runner.cpp)
target_link_libraries(AudioTestRunner PRIVATE WinMidiSetupCore)

# Phase 6 & 7: Main GUI Desktop Application
add_executable(WinMidiSetup WIN32 src/main.cpp)
target_link_libraries(WinMidiSetup PRIVATE WinMidiSetupCore)

# Phase 8: Automated Unit Test Runner
add_executable(WinMidiSetupTests 
    tests/test_main.cpp
    tests/test_resampler.cpp
    tests/test_ring_buffer.cpp
    tests/test_format_converter.cpp
    tests/test_delay_buffer.cpp
    tests/test_profiles.cpp
)
target_link_libraries(WinMidiSetupTests PRIVATE WinMidiSetupCore)

# MultiDevice Test CLI Tool
add_executable(MultiDeviceTest tools/test_airpods.cpp)
target_link_libraries(MultiDeviceTest PRIVATE WinMidiSetupCore)

enable_testing()
add_test(NAME AllUnitTests COMMAND WinMidiSetupTests)
