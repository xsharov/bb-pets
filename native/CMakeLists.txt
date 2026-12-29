cmake_minimum_required(VERSION 3.24)

set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")

project(BBPets LANGUAGES CXX)

if(WIN32)
    enable_language(RC)
elseif(APPLE)
    enable_language(OBJCXX)
endif()

option(BB_PETS_STANDALONE "Build the standalone Codex Pets application" OFF)
if(BB_PETS_STANDALONE)
    set(PETS_NAME "Codex Pets")
    set(PETS_EXE "Codex Pets")
    set(PETS_MAC_EXE "Codex Pets")
    set(PETS_BUNDLE_ID "io.github.xsharov.codex-pets")
else()
    set(PETS_NAME "BB Pets")
    set(PETS_EXE "bb-pets")
    set(PETS_MAC_EXE "BBPets")
    set(PETS_BUNDLE_ID "io.github.xsharov.bb-pets")
endif()

set(BB_PETS_VERSION "" CACHE STRING "Version embedded into the app as major.minor.patch; empty takes the latest v* git tag")
set(PETS_VERSION "${BB_PETS_VERSION}")
if(PETS_VERSION STREQUAL "")
    find_package(Git QUIET)
    if(Git_FOUND)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" describe --tags --abbrev=0 --match "v[0-9]*"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE PETS_VERSION
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        string(REGEX REPLACE "^v" "" PETS_VERSION "${PETS_VERSION}")
    endif()
endif()
if(NOT PETS_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    set(PETS_VERSION "0.0.0")
endif()
string(REGEX MATCH "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$" PETS_VERSION_MATCH "${PETS_VERSION}")
set(PETS_VERSION_MAJOR "${CMAKE_MATCH_1}")
set(PETS_VERSION_MINOR "${CMAKE_MATCH_2}")
set(PETS_VERSION_PATCH "${CMAKE_MATCH_3}")
configure_file(res/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h" @ONLY)
message(STATUS "${PETS_NAME} version ${PETS_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(bb-pets-animation-test ../tests/animation.cpp src/animation.cpp)
    target_include_directories(bb-pets-animation-test PRIVATE src)
    add_test(NAME animation COMMAND bb-pets-animation-test)

    add_executable(bb-pets-startup-test ../tests/startup.cpp src/util.cpp)
    target_include_directories(bb-pets-startup-test PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated")
    if(WIN32)
        target_sources(bb-pets-startup-test PRIVATE src/win/startup_win.cpp src/win/util_win.cpp)
        target_compile_definitions(bb-pets-startup-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
        target_link_libraries(bb-pets-startup-test PRIVATE shell32 ole32)
    elseif(APPLE)
        target_sources(bb-pets-startup-test PRIVATE src/mac/startup_mac.mm src/mac/util_mac.mm)
        target_compile_options(bb-pets-startup-test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
        target_link_libraries(bb-pets-startup-test PRIVATE "-framework AppKit" "-framework CoreGraphics")
    endif()
    add_test(NAME startup COMMAND bb-pets-startup-test)
endif()

set(PETS_SHARED_SOURCES
    src/animation.cpp
    src/app.cpp
    src/i18n.cpp
    src/json.cpp
    src/log.cpp
    src/monitor.cpp
    src/notices.cpp
    src/overlay.cpp
    src/overlay_input.cpp
    src/overlay_layout.cpp
    src/overlay_motion.cpp
    src/pets.cpp
    src/settings.cpp
    src/util.cpp
)

if(WIN32)
    add_executable(bb-pets WIN32
        ${PETS_SHARED_SOURCES}
        src/win/channel_win.cpp
        src/win/dots_dictation_win.cpp
        src/win/frame_clock.cpp
        src/win/main_win.cpp
        src/win/overlay_window_win.cpp
        src/win/platform_win.cpp
        src/win/settings_panel_win.cpp
        src/win/startup_win.cpp
        src/win/renderer_d2d.cpp
        src/win/util_win.cpp
        res/app.rc
    )

    target_include_directories(bb-pets PRIVATE src res "${CMAKE_CURRENT_BINARY_DIR}/generated")

    target_compile_definitions(bb-pets PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WIN32_WINNT=0x0A00
        WINVER=0x0A00
        NTDDI_VERSION=0x0A00000B
    )

    if(MSVC)
        target_compile_options(bb-pets PRIVATE /W4 /permissive- /utf-8 /EHsc /Zc:__cplusplus /Zc:inline /GS /guard:cf
            $<$<CONFIG:Release>:/O2 /Gy /Gw>)
        target_link_options(bb-pets PRIVATE /MANIFEST:NO /GUARD:CF /DYNAMICBASE /NXCOMPAT
            /DELAYLOAD:d2d1.dll /DELAYLOAD:dwrite.dll /DELAYLOAD:windowscodecs.dll /DELAYLOAD:shcore.dll /DELAYLOAD:dxgi.dll
            /DELAYLOAD:shell32.dll /DELAYLOAD:ole32.dll
            $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
        target_link_libraries(bb-pets PRIVATE delayimp)
    endif()

    target_link_libraries(bb-pets PRIVATE dwmapi d2d1 dwrite dxgi windowscodecs shcore shell32 ole32 oleaut32 user32 gdi32 advapi32)

    set_target_properties(bb-pets PROPERTIES OUTPUT_NAME "${PETS_EXE}")
elseif(APPLE)
    set(BB_PETS_BUNDLE_ID "${PETS_BUNDLE_ID}" CACHE STRING "Bundle identifier of the macOS app")
    set(BB_PETS_CODESIGN_IDENTITY "-" CACHE STRING "codesign identity for the app bundle; - signs ad hoc, empty skips signing")

    if(NOT BB_PETS_STANDALONE)
        set(PETS_URL_TYPES [=[
    <key>CFBundleURLTypes</key>
    <array>
        <dict>
            <key>CFBundleURLName</key>
            <string>io.github.xsharov.bb-pets.start-local</string>
            <key>CFBundleTypeRole</key>
            <string>Viewer</string>
            <key>CFBundleURLSchemes</key>
            <array><string>bb-pets</string></array>
        </dict>
    </array>]=])
    endif()

    add_executable(bb-pets MACOSX_BUNDLE
        ${PETS_SHARED_SOURCES}
        src/mac/channel_mac.mm
        src/mac/dots_dictation_mac.mm
        src/mac/main_mac.mm
        $<$<NOT:$<BOOL:${BB_PETS_STANDALONE}>>:src/mac/local_server_mac.mm>
        src/mac/overlay_window_mac.mm
        src/mac/platform_mac.mm
        src/mac/settings_panel_mac.mm
        src/mac/startup_mac.mm
        src/mac/renderer_mac.mm
        src/mac/util_mac.mm
        res/app.icns
    )

    set_source_files_properties(res/app.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    target_include_directories(bb-pets PRIVATE src res "${CMAKE_CURRENT_BINARY_DIR}/generated")

    target_compile_options(bb-pets PRIVATE -Wall -Wextra -Wno-unused-parameter
        $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)

    target_link_libraries(bb-pets PRIVATE
        "-framework AppKit"
        "-framework ApplicationServices"
        "-framework Carbon"
        "-framework CoreFoundation"
        "-framework CoreGraphics"
        "-framework CoreServices"
        "-framework CoreText"
        "-framework ImageIO"
        "-framework QuartzCore"
    )

    set_target_properties(bb-pets PROPERTIES
        OUTPUT_NAME "${PETS_MAC_EXE}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/res/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "${PETS_NAME}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${BB_PETS_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PETS_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PETS_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "app.icns"
        MACOSX_BUNDLE_COPYRIGHT "MIT License"
    )

    if(NOT BB_PETS_CODESIGN_IDENTITY STREQUAL "")
        set_property(TARGET bb-pets APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/res/Info.plist.in"
            "${CMAKE_CURRENT_SOURCE_DIR}/res/app.icns")
        add_custom_command(TARGET bb-pets POST_BUILD
            COMMAND codesign --force --sign "${BB_PETS_CODESIGN_IDENTITY}" "$<TARGET_BUNDLE_DIR:bb-pets>"
            VERBATIM)
    endif()
endif()
