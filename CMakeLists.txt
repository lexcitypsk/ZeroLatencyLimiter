cmake_minimum_required(VERSION 3.25.0)
project(ZeroLatencyLimiter VERSION 1.0.0)

# Set up C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: build one self-contained DLL with the static C runtime, so the
# plug-in does not require the VC++ redistributable. This has to be set before
# the VST3 SDK is added, otherwise SDK objects and the plug-in would use two
# different CRTs (LNK4098 + mismatched heap).
if(MSVC)
    # One static C runtime in the DLL: no VC++ redistributable required on the
    # user's machine. The SDK objects have to use the same CRT, otherwise the
    # linker rejects the mix (LNK2038 RuntimeLibrary mismatch).
    set(SMTG_USE_STATIC_CRT ON CACHE BOOL "Use the static C runtime" FORCE)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(ZLIM_MIN_MACOS "10.15" CACHE STRING "Minimum supported macOS (10.15 requires the macOS 26.5 SDK)")
set(CMAKE_OSX_DEPLOYMENT_TARGET "${ZLIM_MIN_MACOS}" CACHE STRING "Minimum macOS version (arm64 is clamped to 11.0 by the toolchain)" FORCE)
set(ZLIM_ARCHS "x86_64;arm64" CACHE STRING "Architectures to build (universal by default)")
set(CMAKE_OSX_ARCHITECTURES "${ZLIM_ARCHS}")

# VST3 SDK location.
# Provide it in one of three ways (in this order of precedence):
#   1. -DVST3SDK_ROOT=/path/to/vst3sdk
#   2. export VST3SDK_ROOT=/path/to/vst3sdk
#   3. clone the SDK next to this project as ../vst3sdk
set(VST3SDK_ROOT "" CACHE PATH "Path to the Steinberg VST3 SDK")
if(VST3SDK_ROOT STREQUAL "")
    if(DEFINED ENV{VST3SDK_ROOT} AND NOT "$ENV{VST3SDK_ROOT}" STREQUAL "")
        set(VST3SDK_ROOT "$ENV{VST3SDK_ROOT}" CACHE PATH "Path to the Steinberg VST3 SDK" FORCE)
    else()
        set(VST3SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vst3sdk" CACHE PATH "Path to the Steinberg VST3 SDK")
    endif()
endif()
if(NOT EXISTS "${VST3SDK_ROOT}/public.sdk")
    message(FATAL_ERROR "VST3 SDK not found at '${VST3SDK_ROOT}'. "
                        "Pass -DVST3SDK_ROOT=/path/to/vst3sdk or set the VST3SDK_ROOT environment variable.")
endif()

# Enable VST3 SDK - process the SDK source to create base/sdk targets
# Disable parts we don't need
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF)
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF)

# Include VST3 SDK as subdirectory to create base/pluginterfaces/sdk targets
add_subdirectory(${VST3SDK_ROOT} ${CMAKE_BINARY_DIR}/vst3sdk-build EXCLUDE_FROM_ALL)

# Plugin sources (the editor itself is per-platform: NSView on macOS,
# owner-drawn HWND on Windows)
set(PLUGIN_SOURCES
    source/ZeroLatencyLimiterProcessor.cpp
    source/ZeroLatencyLimiterProcessor.h
    source/ZeroLatencyLimiterController.cpp
    source/ZeroLatencyLimiterController.h
    source/ZeroLatencyLimiterView.h
    source/ZeroLatencyLimiterTheme.h
    source/ZeroLatencyLimiterIDs.h
    source/PluginFactory.cpp
)

# Platform main entry point: macOS bundle / Windows DLL / Linux shared object.
if(APPLE)
    list(APPEND PLUGIN_SOURCES ${VST3SDK_ROOT}/public.sdk/source/main/macmain.cpp)
elseif(WIN32)
    list(APPEND PLUGIN_SOURCES ${VST3SDK_ROOT}/public.sdk/source/main/dllmain.cpp)
elseif(UNIX)
    list(APPEND PLUGIN_SOURCES ${VST3SDK_ROOT}/public.sdk/source/main/linuxmain.cpp)
endif()

if(APPLE)
    list(APPEND PLUGIN_SOURCES source/ZeroLatencyLimiterView.mm)
endif()

if(WIN32)
    list(APPEND PLUGIN_SOURCES source/ZeroLatencyLimiterViewWin.cpp)
endif()

# Create VST3 plugin target
add_library(ZeroLatencyLimiter MODULE ${PLUGIN_SOURCES})

# Include directories - SDK_ROOT for headers
target_include_directories(ZeroLatencyLimiter PRIVATE ${VST3SDK_ROOT})

# Link against SDK targets
target_link_libraries(ZeroLatencyLimiter PRIVATE sdk sdk_common pluginterfaces base)

# macOS settings
if(APPLE)
    target_link_libraries(ZeroLatencyLimiter PRIVATE "-framework Cocoa")
    set_source_files_properties(source/ZeroLatencyLimiterView.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    set_target_properties(ZeroLatencyLimiter PROPERTIES
        BUNDLE TRUE
        SUFFIX ".vst3"
        BUNDLE_EXTENSION "vst3"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VST3"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.cdxxxvi.zerolatencylimiter"
        XCODE_ATTRIBUTE_WRAPPER_EXTENSION "vst3"
    )

    # The Xcode-generated Info.plist has empty identity fields and the wrong
    # package type; fix them and re-sign ad-hoc so hosts accept the bundle.
    add_custom_command(TARGET ZeroLatencyLimiter POST_BUILD
        COMMAND /usr/bin/python3 "${CMAKE_SOURCE_DIR}/source/fix_vst3_plist.py" "$<TARGET_BUNDLE_DIR:ZeroLatencyLimiter>" "${ZLIM_MIN_MACOS}"
        COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:ZeroLatencyLimiter>"
        COMMENT "Fixing VST3 Info.plist and signing"
    )
endif()

# Windows settings: VST3 package on Windows is a plain DLL named "<Plugin>.vst3".
if(WIN32)
    # GDI+ draws the editor's antialiased shapes (tracks, knobs, meter);
    # user32/gdi32 provide the window and text APIs.
    target_link_libraries(ZeroLatencyLimiter PRIVATE gdiplus user32 gdi32)
    set_target_properties(ZeroLatencyLimiter PROPERTIES
        SUFFIX ".vst3"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VST3"
    )
    if(MINGW)
        set_target_properties(ZeroLatencyLimiter PROPERTIES
            PREFIX ""
        )
        # Statically link libgcc/libstdc++ so the plugin does not depend on
        # MinGW runtime DLLs shipped outside of the VST3 folder.
        target_link_options(ZeroLatencyLimiter PRIVATE
            "-static"
        )
    endif()
endif()

# Install to user plugins folder
if(APPLE)
    install(TARGETS ZeroLatencyLimiter DESTINATION "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
elseif(WIN32)
    # Windows VST3 system folder is "<Common Files>\VST3"
    # (C:\Program Files\Common Files\VST3), NOT "<ProgramFiles>\VST3".
    install(TARGETS ZeroLatencyLimiter DESTINATION "$ENV{CommonProgramFiles}/VST3")
endif()

# Standalone DSP regression test (does not need a DAW)
add_executable(zlim_dsp_test
    tests/dsp_test.cpp
    source/ZeroLatencyLimiterProcessor.cpp
)
target_include_directories(zlim_dsp_test PRIVATE ${VST3SDK_ROOT} ${CMAKE_SOURCE_DIR}/source)
target_link_libraries(zlim_dsp_test PRIVATE sdk sdk_common pluginterfaces base)
if(APPLE)
    target_link_libraries(zlim_dsp_test PRIVATE "-framework Cocoa")
endif()


# Audio Unit v2 support (Xcode generator only)
set(SMTG_CODE_SIGN_IDENTITY_MAC "-" CACHE STRING "Ad-hoc code signing identity" FORCE)
# Audio Unit v2 wrapper.
#
# Built directly with the active compiler instead of going through the SDK's
# Xcode-only helper: that helper shells out to `xcodebuild`, which refuses
# deployment targets below its own minimum (Xcode 27 accepts >= 12.0 only).
# A plain CMake target lets us build for macOS 10.15 with the macOS 26.5 SDK.
if(APPLE AND SMTG_ENABLE_AUV2_BUILDS)
    set(AUSDK_DIR "${VST3SDK_ROOT}/external.apple.audiounitsdk")
    file(GLOB AUSDK_SOURCES "${AUSDK_DIR}/src/AudioUnitSDK/*.cpp")

    add_library(zlim_audiounitsdk STATIC ${AUSDK_SOURCES})
    target_include_directories(zlim_audiounitsdk PUBLIC "${AUSDK_DIR}/include")
    # AudioUnitSDK 1.4 uses std::expected, so it needs C++23.
    set_target_properties(zlim_audiounitsdk PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
    )
    target_link_libraries(zlim_audiounitsdk PUBLIC
        "-framework AudioToolbox"
        "-framework CoreAudio"
        "-framework CoreMIDI"
        "-framework Carbon"
        "-framework Cocoa"
    )

    add_library(ZeroLatencyLimiter_AU MODULE
        "${VST3SDK_ROOT}/public.sdk/source/vst/auwrapper/aucocoaview.mm"
        "${VST3SDK_ROOT}/public.sdk/source/vst/auwrapper/auwrapper.mm"
        "${VST3SDK_ROOT}/public.sdk/source/vst/auwrapper/NSDataIBStream.mm"
    )
    set_target_properties(ZeroLatencyLimiter_AU PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION "component"
        OUTPUT_NAME "ZeroLatencyLimiter"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VST3"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/source/au-info.plist"
        XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
        # Apple AudioUnitSDK (1.4+) needs C++23 (<expected>, concepts)
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS ON
    )
    target_compile_definitions(ZeroLatencyLimiter_AU PRIVATE
        SMTG_AUCocoaUIBase_CLASS_NAME=ZLimAUCocoaUIBase
        SMTG_AUWRAPPER_USES_AUSDK
        CA_USE_AUDIO_PLUGIN_ONLY=0
    )
    target_link_libraries(ZeroLatencyLimiter_AU PRIVATE
        sdk_hosting
        zlim_audiounitsdk
        "-framework AudioUnit"
        "-framework CoreMIDI"
        "-framework AudioToolbox"
        "-framework CoreFoundation"
        "-framework Carbon"
        "-framework Cocoa"
        "-framework CoreAudio"
    )
    add_dependencies(ZeroLatencyLimiter_AU ZeroLatencyLimiter)

    set(AU_BUNDLE "$<TARGET_BUNDLE_DIR:ZeroLatencyLimiter_AU>")
    add_custom_command(TARGET ZeroLatencyLimiter_AU POST_BUILD
        COMMAND /bin/mkdir -p "${AU_BUNDLE}/Contents/Resources"
        COMMAND /bin/rm -rf "${AU_BUNDLE}/Contents/Resources/plugin.vst3"
        COMMAND /usr/bin/ditto "$<TARGET_BUNDLE_DIR:ZeroLatencyLimiter>"
                "${AU_BUNDLE}/Contents/Resources/plugin.vst3"
        COMMAND /usr/bin/codesign --force --deep --sign - "${AU_BUNDLE}"
        COMMAND /bin/mkdir -p "$ENV{HOME}/Library/Audio/Plug-Ins/Components"
        COMMAND /bin/rm -rf
                "$ENV{HOME}/Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component"
        COMMAND /bin/cp -Rpf "${AU_BUNDLE}"
                "$ENV{HOME}/Library/Audio/Plug-Ins/Components/"
        COMMENT "Bundling VST3 into AU and signing"
    )
endif()
