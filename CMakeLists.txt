cmake_minimum_required(VERSION 3.22)

project(StudioLyric VERSION 2.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target macOS architecture")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment target")
    set(STUDIO_LYRIC_COPY_PLUGIN TRUE)
    set(STUDIO_LYRIC_VST3_COPY_DIR "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
else()
    set(STUDIO_LYRIC_COPY_PLUGIN FALSE)
    set(STUDIO_LYRIC_VST3_COPY_DIR "${CMAKE_BINARY_DIR}/vst3_install")
endif()

if(MSVC)
    add_compile_options(/utf-8)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

include(FetchContent)

# 拉取官方 JUCE 8 最新稳定版本（兼容 macOS 26 / Apple Clang 21）
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.17-security
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(StudioLyric
    COMPANY_NAME "Weihao-music"
    COMPANY_WEBSITE "https://github.com/WWEIHAOMUSIC/StudioLyric"
    BUNDLE_ID "com.weihaomusic.studiolyric"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${STUDIO_LYRIC_COPY_PLUGIN}
    VST3_COPY_DIR "${STUDIO_LYRIC_VST3_COPY_DIR}"
    PLUGIN_MANUFACTURER_CODE AgAu
    PLUGIN_CODE StLy
    FORMATS VST3 Standalone
    PRODUCT_NAME "StudioLyric"
    VST3_CATEGORIES Fx Tools
    MICROPHONE_PERMISSION_ENABLED FALSE
)

juce_add_binary_data(StudioLyricBinaryData
    HEADER_NAME "StudioLyricBinaryData.h"
    NAMESPACE StudioLyricBinaryData
    SOURCES
        Resources/wechat_mp_qr.jpeg
)

set_target_properties(StudioLyricBinaryData PROPERTIES
    POSITION_INDEPENDENT_CODE TRUE
)

target_sources(StudioLyric
    PRIVATE
        Source/AppConfig.h
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/Model/LrcParser.h
        Source/Model/LrcParser.cpp
        Source/Model/Localization.h
        Source/Model/AppearanceSettings.h
        Source/Network/QrCodeGenerator.h
        Source/Network/QrCodeGenerator.cpp
        Source/Network/RemoteSyncServer.h
        Source/Network/RemoteSyncServer.cpp
        Source/UI/LookAndFeel.h
        Source/UI/KaraokeView.h
        Source/UI/KaraokeView.cpp
        Source/UI/LyricEditorView.h
        Source/UI/LyricEditorView.cpp
        Source/UI/AppearancePanel.h
        Source/UI/AppearancePanel.cpp
        Source/UI/SidebarPanel.h
        Source/UI/SidebarPanel.cpp
        Source/UI/BoothWindow.h
        Source/UI/BoothWindow.cpp
        Source/UI/RemoteCastPopup.h
        Source/UI/RemoteCastPopup.cpp
        Source/UI/AboutSupportPopup.h
        Source/UI/AboutSupportPopup.cpp
        Source/UI/PasteLyricsOverlay.h
        Source/UI/PasteLyricsOverlay.cpp
        Source/UI/TapSyncView.h
        Source/UI/TapSyncView.cpp
)

target_include_directories(StudioLyric
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(StudioLyric
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(StudioLyric
    PRIVATE
        StudioLyricBinaryData
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# 单元测试（LRC 解析、序列化、扫色与间奏状态解算）
include(CTest)
if(BUILD_TESTING)
    add_executable(LrcParserTests
        Tests/LrcParserTests.cpp
        Source/Model/LrcParser.cpp
        Source/Network/QrCodeGenerator.cpp
    )

    target_include_directories(LrcParserTests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    )

    target_compile_definitions(LrcParserTests
        PRIVATE
            JUCE_STANDALONE_APPLICATION=1
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(LrcParserTests
        PRIVATE
            juce::juce_core
            juce::juce_recommended_config_flags
    )

    add_test(NAME LrcParserTests COMMAND LrcParserTests)
endif()
