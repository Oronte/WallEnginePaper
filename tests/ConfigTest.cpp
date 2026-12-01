// Configuration tests: JSON round trip of the newer settings and compatibility with an older
// config.json (missing settings -> defaults, out-of-range values -> clamped).
#include <cstdio>
#include <string>

#include "TestUtil.h"
#include "config/AppConfig.h"

using lwe::test::Check;

void RunConfigTests() {
    lwe::test::Section("Configuration");

    {
        lwe::AppConfig config;
        config.transition = {lwe::TransitionType::Wipe, 2.5f};
        config.playlist.customTransition = true;
        config.playlist.transition = {lwe::TransitionType::Random, 0.0f};
        config.audio.beatSensitivity = 1.5f;
        config.audio.attackMs = 25.0f;
        config.audio.releaseMs = 400.0f;
        config.audio.autoGain = false;

        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(lwe::SerializeConfig(config), loaded, error);
        Check(ok && loaded.transition == config.transition && loaded.playlist.customTransition &&
                  loaded.playlist.transition == config.playlist.transition,
              "JSON round trip: global and playlist transitions");
        Check(loaded.audio.beatSensitivity == 1.5f && loaded.audio.attackMs == 25.0f && loaded.audio.releaseMs == 400.0f &&
                  !loaded.audio.autoGain,
              "JSON round trip: audio settings (beat, smoothing, auto gain)");
    }

    {
        lwe::AppConfig config;
        config.lockScreen.mode = lwe::LockScreenMode::Follow;
        config.lockScreen.image = L"C:/Images/Mountain é.png";
        config.lockScreen.originalBackup = L"C:/Data/lockscreen/original.jpg";
        config.ui.animations = false;
        config.ui.sounds = false;
        config.ui.particles = false;
        config.ui.soundVolume = 0.25f;
        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(lwe::SerializeConfig(config), loaded, error);
        Check(ok && loaded.lockScreen == config.lockScreen, "JSON round trip: lock screen (mode, image, original backup)");
        Check(ok && loaded.ui == config.ui, "JSON round trip: interface (animations, particles, sounds, volume)");
        const lwe::AppConfig defaults;
        Check(defaults.lockScreen.mode == lwe::LockScreenMode::Off && defaults.ui.animations && defaults.ui.sounds,
              "defaults: lock screen unchanged, animations and sounds on");
        lwe::AppConfig odd;
        lwe::DeserializeConfig(R"({"lockScreen": {"mode": "???"}, "interface": {"soundVolume": 7}})", odd, error);
        Check(odd.lockScreen.mode == lwe::LockScreenMode::Off && odd.ui.soundVolume == 1.0f,
              "unknown mode -> nothing changes; volume clamped");
    }

    {
        lwe::AppConfig config;
        config.taskbar.enabled = true;
        config.taskbar.states[2] = {true, lwe::TaskbarAccent::Blur, {0.5f, 0.25f, 1.0f, 0.75f}};
        config.taskbar.states[3] = {true, lwe::TaskbarAccent::Opaque, {1.0f, 0.0f, 0.0f, 1.0f}};
        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(lwe::SerializeConfig(config), loaded, error);
        Check(ok && loaded.taskbar == config.taskbar, "JSON round trip: taskbar appearances");
        lwe::AppConfig odd;
        lwe::DeserializeConfig(
            R"({"taskbar": {"desktop": {"enabled": false, "accent": "???", "color": [2, -1, 0.5, 9]}}})", odd, error);
        Check(!odd.taskbar.enabled && odd.taskbar.states[0].enabled && odd.taskbar.states[0].accent == lwe::TaskbarAccent::Clear &&
                  odd.taskbar.states[0].color == lwe::Color{1.0f, 0.0f, 0.5f, 1.0f},
              "taskbar: off by default, desktop always on, unknown accent ignored, color clamped");
    }

    {
        // 2.1: bundled wallpapers renamed in English; references and per-wallpaper keys follow.
        const char* old = R"({"version": 2, "defaultWallpaper": {"type": "shader", "source": "assets/shaders/ondes_de_choc.hlsl"},
                              "wallpaperSettings": {"assets/shaders/encre.hlsl": {"flow": 2.0}},
                              "spanWallpaper": {"type": "scene", "source": "assets/images/vallee/vallee.png"}})";
        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(old, loaded, error);
        Check(ok && loaded.defaultWallpaper.source == L"assets/shaders/shockwaves.hlsl" &&
                  loaded.spanWallpaper.source == L"assets/images/valley/valley.png" &&
                  loaded.wallpaperSettings.contains("assets/shaders/ink.hlsl"),
              "renamed bundled wallpapers: old paths and settings keys migrated");
        std::printf("    %s / %ls / %ls / %zu\n", error.c_str(), loaded.defaultWallpaper.source.c_str(),
                    loaded.spanWallpaper.source.c_str(), loaded.wallpaperSettings.size());
    }

    {
        // config.json from v0.3: none of the newer settings.
        const char* legacy = R"({"version": 2, "fpsLimit": 30, "audio": {"volume": 0.4, "muted": false},
                                 "playlist": {"enabled": true, "intervalMinutes": 5}})";
        lwe::AppConfig loaded;
        std::string error;
        const bool ok = lwe::DeserializeConfig(legacy, loaded, error);
        const lwe::AppConfig defaults;
        Check(ok && loaded.fpsLimit == 30 && loaded.playlist.enabled && loaded.transition == defaults.transition &&
                  !loaded.playlist.customTransition && loaded.audio.autoGain &&
                  loaded.audio.beatSensitivity == defaults.audio.beatSensitivity,
              "old config.json: newer settings at their default value");
    }

    {
        const char* broken = R"({"transition": {"type": "unknown", "seconds": 99},
                                 "audio": {"beatSensitivity": -3, "releaseMs": 1e9}})";
        lwe::AppConfig loaded;
        std::string error;
        lwe::DeserializeConfig(broken, loaded, error);
        Check(loaded.transition.type == lwe::TransitionType::Fade && loaded.transition.seconds == 3.0f &&
                  loaded.audio.beatSensitivity == 0.25f && loaded.audio.releaseMs == 3000.0f,
              "out-of-range values clamped, unknown type ignored");
    }

    {
        bool allConcrete = true;
        bool seen[4] = {};
        for (int i = 0; i < 100; ++i) {
            const auto type = lwe::ResolveTransitionType(lwe::TransitionType::Random, static_cast<float>(i) / 100.0f);
            allConcrete = allConcrete && type != lwe::TransitionType::Random;
            seen[static_cast<int>(type) % 4] = true;
        }
        Check(allConcrete && seen[0] && seen[1] && seen[2] && seen[3] &&
                  lwe::ResolveTransitionType(lwe::TransitionType::Wipe, 0.9f) == lwe::TransitionType::Wipe,
              "random transition: always a concrete type, all four possible");
    }
}
