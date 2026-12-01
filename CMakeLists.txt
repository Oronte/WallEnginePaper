cmake_minimum_required(VERSION 3.26)

project(WallEnginePaper
    VERSION 2.2.0
    DESCRIPTION "100% local animated wallpaper engine for Windows 10/11"
    LANGUAGES C CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "WallEnginePaper only targets Windows 10/11.")
endif()
if(NOT MSVC)
    message(FATAL_ERROR "Build with MSVC (Visual Studio 2022 17.8+ or newer).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Static CRT: a single .exe, no dependency on the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

option(LWE_ENABLE_WEBVIEW2 "Fonds web (Microsoft WebView2)" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)

configure_file(cmake/lwe_version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/lwe_version.h" @ONLY)

set(LWE_SOURCES
    src/main.cpp

    src/app/AppServices.h
    src/app/Application.h
    src/app/Application.cpp

    src/audio/AudioCapture.h
    src/audio/AudioCapture.cpp
    src/audio/SpectrumAnalyzer.h
    src/audio/SpectrumAnalyzer.cpp
    src/audio/BeatDetector.h
    src/audio/BeatDetector.cpp

    src/core/Log.h
    src/core/Log.cpp
    src/core/Paths.h
    src/core/Paths.cpp
    src/core/StringUtil.h
    src/core/StringUtil.cpp
    src/core/Win32Util.h
    src/core/Win32Util.cpp
    src/core/FileWatcher.h
    src/core/FileWatcher.cpp

    src/i18n/I18n.h
    src/i18n/I18n.cpp
    src/i18n/French.inc

    src/config/AppConfig.h
    src/config/AppConfig.cpp
    src/config/ConfigManager.h
    src/config/ConfigManager.cpp

    src/desktop/DesktopHost.h
    src/desktop/DesktopHost.cpp
    src/desktop/MonitorEnumerator.h
    src/desktop/MonitorEnumerator.cpp
    src/desktop/MonitorContext.h
    src/desktop/MonitorContext.cpp

    src/input/InputForwarder.h
    src/input/InputForwarder.cpp

    src/library/Library.h
    src/library/Library.cpp
    src/library/Package.h
    src/library/Package.cpp

    src/render/RenderDevice.h
    src/render/RenderDevice.cpp
    src/render/FrameLimiter.h
    src/render/FrameLimiter.cpp
    src/render/RenderTexture.h
    src/render/RenderTexture.cpp
    src/render/TransitionRenderer.h
    src/render/TransitionRenderer.cpp
    src/render/TextureWriter.h
    src/render/TextureWriter.cpp
    src/render/EffectsRenderer.h
    src/render/EffectsRenderer.cpp
    src/render/HdrOutput.h
    src/render/HdrOutput.cpp

    src/effects/Interaction.h
    src/effects/Interaction.cpp
    src/render/TextureLoader.h
    src/render/TextureLoader.cpp

    src/control/SunTimes.h
    src/control/SunTimes.cpp
    src/control/Scheduler.h
    src/control/Scheduler.cpp
    src/control/Profiles.h
    src/control/Profiles.cpp
    src/control/HotkeyManager.h
    src/control/HotkeyManager.cpp

    src/system/Autostart.h
    src/system/SystemInfo.h
    src/system/SystemInfo.cpp
    src/system/MediaSession.h
    src/system/MediaSession.cpp
    src/system/LockScreen.h
    src/system/LockScreen.cpp
    src/system/Taskbar.h
    src/system/Taskbar.cpp
    src/system/TaskbarHookIds.h
    src/system/SystemStats.h
    src/system/SystemStats.cpp
    src/system/GpuUsage.h
    src/system/GpuUsage.cpp
    src/system/FileAssociation.h
    src/system/FileAssociation.cpp
    src/system/Autostart.cpp

    src/watchdog/PerformanceWatchdog.h
    src/watchdog/PerformanceWatchdog.cpp

    src/wallpaper/IWallpaperBackend.h
    src/wallpaper/SystemData.h
    src/wallpaper/WallpaperFactory.h
    src/wallpaper/WallpaperFactory.cpp
    src/wallpaper/shader/ShaderBackend.h
    src/wallpaper/shader/ShaderBackend.cpp
    src/wallpaper/shader/ShaderSource.h
    src/wallpaper/shader/ShaderSource.cpp
    src/wallpaper/media/MediaCompositor.h
    src/wallpaper/media/MediaCompositor.cpp
    src/wallpaper/scene/GifAnimation.h
    src/wallpaper/scene/GifAnimation.cpp
    src/wallpaper/scene/SceneBackend.h
    src/wallpaper/scene/SceneBackend.cpp
    src/wallpaper/scene/DepthMap.h
    src/wallpaper/scene/DepthMap.cpp
    src/wallpaper/video/VideoPlayer.h
    src/wallpaper/video/VideoPlayer.cpp
    src/wallpaper/video/VideoBackend.h
    src/wallpaper/video/VideoBackend.cpp
    src/wallpaper/video/VideoThumbnail.h
    src/wallpaper/video/VideoThumbnail.cpp

    src/ui/TrayIcon.h
    src/ui/TrayIcon.cpp
    src/ui/FileDialogs.h
    src/ui/FileDialogs.cpp
    src/ui/UiStyle.h
    src/ui/UiStyle.cpp
    src/ui/Juice.h
    src/ui/Juice.cpp
    src/ui/ControlPanel.h
    src/ui/ControlPanel.cpp
    src/ui/ControlPanelViews.h
    src/ui/ControlPanelViews.cpp
    src/ui/ShaderEditor.h
    src/ui/ShaderEditor.cpp
)

add_executable(WallEnginePaper WIN32
    ${LWE_SOURCES}
    res/app.rc
    res/app.manifest
)

target_include_directories(WallEnginePaper PRIVATE
    src
    res
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_compile_definitions(WallEnginePaper PRIVATE
    UNICODE _UNICODE
    WIN32_LEAN_AND_MEAN NOMINMAX
    _WIN32_WINNT=0x0A00 WINVER=0x0A00
)

target_compile_options(WallEnginePaper PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc /MP /sdl>
    # Symbols even in Release (separate PDB, identical binary): makes crash reports readable.
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/Zi>
)
target_link_options(WallEnginePaper PRIVATE
    $<$<CONFIG:Release>:/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO>
)

target_link_libraries(WallEnginePaper PRIVATE
    lwe::json
    lwe::imgui
    lwe::miniz
    d3d11 dxgi d3dcompiler dxguid dwmapi windowscodecs winmm
    mfplat mfuuid mfreadwrite
    user32 gdi32 shell32 ole32 uuid advapi32 shcore wtsapi32 ksuser pdh windowsapp
)
target_compile_definitions(WallEnginePaper PRIVATE LWE_HAS_IMGUI=1)

if(LWE_ENABLE_WEBVIEW2)
    target_sources(WallEnginePaper PRIVATE src/wallpaper/web/WebBackend.h src/wallpaper/web/WebBackend.cpp)
    target_link_libraries(WallEnginePaper PRIVATE lwe::webview2)
    target_compile_definitions(WallEnginePaper PRIVATE LWE_HAS_WEBVIEW2=1)
endif()

# Taskbar hook: loaded into explorer.exe (XAML diagnostics) to hide the Windows 11 taskbar background.
add_library(WallEnginePaperTaskbar SHARED src/hook/TaskbarHook.cpp src/hook/TaskbarHook.def)
target_include_directories(WallEnginePaperTaskbar PRIVATE src)
target_compile_definitions(WallEnginePaperTaskbar PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_compile_options(WallEnginePaperTaskbar PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc /sdl)
target_link_libraries(WallEnginePaperTaskbar PRIVATE windowsapp)
add_dependencies(WallEnginePaper WallEnginePaperTaskbar)

# The sample wallpapers are copied next to the executable (relative paths in config.json).
add_custom_command(TARGET WallEnginePaper POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:WallEnginePaper>/assets"
    COMMENT "Copying assets next to the executable")

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT WallEnginePaper)
set_target_properties(WallEnginePaper PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:WallEnginePaper>")

# --- Tests (ctest) -------------------------------------------------------------------------
enable_testing()
add_executable(WallEnginePaperTests
    tests/TestMain.cpp
    tests/TestUtil.h
    tests/SpectrumAnalyzerTest.cpp
    tests/BeatDetectorTest.cpp
    tests/ConfigTest.cpp
    tests/ControlTest.cpp
    tests/EffectsTest.cpp
    tests/ShaderSourceTest.cpp
    tests/PackageTest.cpp
    tests/I18nTest.cpp
    tests/DepthMapTest.cpp
    src/library/Package.cpp
    src/wallpaper/shader/ShaderSource.cpp
    src/effects/Interaction.cpp
    src/control/SunTimes.cpp
    src/control/Scheduler.cpp
    src/control/Profiles.cpp
    src/config/AppConfig.cpp
    src/core/StringUtil.cpp
    src/i18n/I18n.cpp
    src/wallpaper/scene/DepthMap.cpp
    src/audio/SpectrumAnalyzer.cpp
    src/audio/BeatDetector.cpp)
target_include_directories(WallEnginePaperTests PRIVATE src tests)
target_compile_definitions(WallEnginePaperTests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
target_compile_options(WallEnginePaperTests PRIVATE /W4 /permissive- /utf-8 /EHsc)
target_link_libraries(WallEnginePaperTests PRIVATE lwe::json lwe::miniz)
add_test(NAME WallEnginePaperTests COMMAND WallEnginePaperTests)

install(TARGETS WallEnginePaper RUNTIME DESTINATION .)
install(DIRECTORY assets DESTINATION .)
