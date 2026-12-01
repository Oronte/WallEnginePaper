# WallEnginePaper

A **native, 100% local** animated wallpaper engine for Windows 10/11: C++20, Win32, Direct3D 11, Dear ImGui
interface. No network, no account, no telemetry. A single `.exe` (static CRT) + `assets/`.
The interface is available in English and French (Windows display language by default).

[![CI](https://github.com/Oronte/WallEnginePaper/actions/workflows/ci.yml/badge.svg)](https://github.com/Oronte/WallEnginePaper/actions/workflows/ci.yml)

| | | |
|---|---|---|
| ![Synthwave sunset](docs/images/synthwave.png) | ![Pulsing nebula](docs/images/nebula.png) | ![Reaction-diffusion](docs/images/reaction_diffusion.png) |
| *Synthwave sunset* (audio-reactive) | *Pulsing nebula* (audio-reactive) | *Reaction-diffusion* (multipass) |
| ![Ocean at dusk](docs/images/ocean.png) | ![Geode](docs/images/geode.png) | ![Audio sphere](docs/images/sphere.png) |
| *Ocean at dusk* | *Geode* | *Audio sphere* (web, WebGL2) |

![Library](docs/images/ui-library.png)

| ![Shader editor](docs/images/ui-editor.png) | ![Lock screen](docs/images/ui-lockscreen.png) |
|---|---|
| *Shader editor with live preview* | *Lock screen* |
| ![Settings](docs/images/ui-settings.png) | ![Automation](docs/images/ui-automation.png) |
| *Settings sorted by category* | *Scheduling and profiles* |

Screenshots taken by the application itself (`--capture`, `--capture-ui`).

## Features

| Area | What you get |
|---|---|
| Wallpaper types | HLSL shaders (Shadertoy style, multipass), videos (GPU decoding), images and animated GIFs, local web pages (WebView2) |
| Sound | capture of what the PC plays (never the microphone), 64 bands, bass / mid / treble, beats and tempo, auto gain |
| Relief | 2.5D parallax of an image from its depth map (clean edges, automatic motion) |
| Multi-monitor | one wallpaper per screen or one spanned wallpaper, per-monitor DPI, per-screen pauses |
| Changes | playlist, transitions (fade, dissolve, wipe, zoom), history (previous wallpaper) |
| Automation | global hotkeys, time slots, sunrise / sunset (computed locally), light / dark theme, profiles (gaming, work, battery, per application) |
| Effects | chromatic aberration, blur, bloom, vignette, grain, scanlines; rain, snow, fireflies, dust; ripples and a trail behind the cursor |
| Integration | track now playing (Windows media controls), CPU / memory / GPU / battery, accent color — for web wallpapers |
| Creation | built-in shader editor (highlighting, errors on the line, live preview), hot reload, commented template |
| Sharing | `.wep` packages: export, safe import, drag and drop, double-click |
| Lock screen | a chosen image, or a capture of the desktop wallpaper on every change; original image can be restored |
| Taskbar | TranslucentTB-style look: opaque, transparent, blur or acrylic with a tint, per situation (desktop, visible or maximized window, Start open) and per screen |
| Interface | sidebar, live preview, one-click apply, precise sliders (numeric field + arrow keys), animations, confetti and small sounds (can be turned off) |
| Comfort | English / French, HDR (16-bit scRGB, optional), reduced motion, notification area |
| Frugality | pause in fullscreen / maximized / on battery / locked session, idle loop for still wallpapers, 0% CPU while paused |

## Installation

From the [Releases](https://github.com/Oronte/WallEnginePaper/releases):

- **`WallEnginePaper-x.y.z-setup.exe`**: installs for the current user, no administrator rights
  (`%LOCALAPPDATA%\Programs\WallEnginePaper`), Start menu shortcut, optional desktop icon and start with Windows.
  Uninstalling closes the application and removes the `Run` key and the `.wep` association; the configuration and
  the imported wallpapers (`%APPDATA%\WallEnginePaper`) are kept.
- **`WallEnginePaper-x.y.z-portable.zip`**: unzip anywhere and run `WallEnginePaper.exe`.
- `WallEnginePaper-x.y.z-symbols.zip`: `WallEnginePaper.pdb`, to read a crash report.

Requirements: 64-bit Windows 10 or 11, a Direct3D 11 GPU; the WebView2 runtime (already present on Windows 11) for
web wallpapers only. Or build it yourself: see [Building](#building).

## Running

The built executable: `build\vs2026\Release\WallEnginePaper.exe` (keep the `assets` folder next to it).

- Manual launch: opens the WallEnginePaper window.
- Windows startup: on by default (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, `--minimized` option).
  The application then starts quietly in the notification area. Can be turned off in *Settings › General ›
  Startup*.
- Closing the window keeps the application running in the notification area (the window and its GPU resources are
  released). Click the icon: reopen; right-click: Pause, Mute, Next wallpaper, Span, FPS, Quit.
- Starting the exe again while it runs simply reopens its window.

| Option | Effect |
|---|---|
| `--minimized` | starts without opening the window |
| `--wallpaper <file>` | forces a wallpaper on every screen for this session |
| `--exit-after <s>` | exits cleanly after *s* seconds (tests) |
| `--quit` | closes the running instance |
| `--no-autopause` | ignores fullscreen / maximized / battery pauses for this session (measurements) |
| `--audio-debug` | forces audio capture and summarizes the signal in the log every second |
| `--next-every <s>` | switches to the next wallpaper every *s* seconds (transition tests; changes the config) |
| `--gpu-timing` | adds the process GPU usage (3D engines and video decode, "GPU Engine" counters) to the `Steady state` line |
| `--import <file>` | imports a wallpaper or a `.wep` package (double-click); passed to the running instance |
| `--ui-tab <tab>` | opens the window on a tab (`library`, `screens`, `lockscreen`, `playlist`, `automation`, `editor`, `settings`) |
| `--edit <file.hlsl>` | opens this shader in the editor |
| `--capture-ui <png>` | captures the window after `--capture-delay` |
| `--capture <png>` | saves an image of the first screen after `--capture-delay <s>` (4 s), scaled down to `--capture-width <px>` (960; 0 = actual size); web wallpapers included (WebView2 `CapturePreview`) |
| `--force-hdr` | 16-bit scRGB output even on an SDR screen, plus a check of one converted pixel in the log (tests) |

`tools/bench.sh [seconds] [wallpapers...]` runs each wallpaper with `--no-autopause --exit-after` and prints the
`Steady state` line of the log (FPS and CPU per second, measured after 5 s to exclude loading). Measurements:
`docs/bench-*.txt`.

## Interface

A sidebar on the left (Library, Playlist, Editor · Screens, Lock screen, Taskbar · Automation, Settings), the page title with
a help sentence and the quick controls (mute, next wallpaper, pause) at the top, the **Donate** button and the
render state at the bottom of the sidebar.

- **Library**: thumbnail grid (rendered by the engine), search (in the displayed language too), filters by type,
  import of files or `project.json` folders. **One-click apply**: hovering a card shows a play button in the
  middle of the thumbnail (double-click works too); a single click selects the wallpaper, right-click for a
  specific screen, export or the editor. Side panel: live preview (interactive with the mouse), target screen,
  *Lock screen* and *Edit* buttons, real-time settings and effects, reset.
- **Screens**: to-scale diagram of the screens with their wallpaper, "one wallpaper per screen" or "span" mode.
- **Lock screen**: see [below](#lock-screen).
- **Playlist**: automatic rotation (interval, shuffle, change at startup, selected wallpapers, playlist-specific
  transition).
- **Automation**: scheduling (time slots, sunrise / sunset, light / dark theme) and profiles (manual choice,
  battery profile, rules per foreground application, profile editor).
- **Editor**: shader editor with a live preview (see [Built-in editor](#built-in-editor)).
- **Settings**, by category: *General* (language, interface, accessibility, startup), *Display* (FPS, quality, HDR,
  transitions), *Audio*, *Shortcuts*, *Power saving* (automatic pauses), *Library* (folders, `.wep` association,
  system integration), *About* (support, troubleshooting).

**Precise sliders**: every slider has a numeric field next to it to type an exact value; once a slider has the
focus (click or Tab), the arrow keys adjust it (Shift: fine step, Ctrl: large step, Home / End: limits).

**Feel ("juice")**: the sidebar selection slides with a slight bounce, pages fade in, cards lift on hover and zoom
their thumbnail, applying a wallpaper bursts confetti and makes the card flash, checkboxes are animated switches,
buttons have a glow and a ripple on click, notifications slide up with a time bar, the heart of the donate button
beats. Small sounds (click, switch, an arpeggio when applying, a whoosh for the next wallpaper) are **synthesized
in memory** at launch, without any file. Animations, particles and sounds can each be turned off in *Settings ›
General › Interface*, and everything stops in reduced motion mode. Cost: none with the window closed; with the
window open, the interface was already redrawn every frame.

**Donate**: opens https://www.paypal.me/orontesol in the browser, only on click. The application itself still never
connects to anything.

## Lock screen

Windows lets **no application draw on the lock screen**: only a still image can be set there. *Lock screen* tab:

- **Leave unchanged**: Windows keeps its image (or Windows Spotlight).
- **An image of my choice**: *Choose an image…* (PNG, JPEG, BMP), or *Use* the wallpaper selected in the Library:
  an image is sent as is, an animated wallpaper is captured on the screen showing it. Also available from the
  *Lock screen* button of the Library side panel.
- **Follow the desktop wallpaper**: 3 s after each wallpaper change on the main screen (once the transition is
  over), a full-resolution capture is sent to Windows; a still image is sent directly.
- **Restore the original image**: the first time, the Windows image is copied to
  `%APPDATA%\WallEnginePaper\lockscreen`. To turn Windows Spotlight back on: *Windows lock screen settings*
  (opens `ms-settings:lockscreen`).

WinRT API `Windows.System.UserProfile.LockScreen.SetImageFileAsync` (no administrator rights), called on a dedicated
thread so that the interface never blocks; a preview shows the image sent with the time on top.

## Language, HDR and DPI

- **Language**: English or French, the Windows display language by default (`GetUserDefaultUILanguage`: French
  when Windows is in French, English otherwise), changeable in *Settings › General › Language* without restarting
  (interface, notification area, notifications, dialogs). The English text is the key in the source code; the
  French translations are compiled into the executable (`src/i18n/French.inc`; a missing translation shows the
  English text). The titles, descriptions and settings of the bundled wallpapers are translated too; the bundled
  web wallpapers follow the Windows language by themselves.
- **DPI**: *Per-Monitor v2* (manifest). Each surface is created at the physical size of its screen; the window
  follows the scale of the screen it is on (`WM_DPICHANGED`: fonts and margins recomputed). The DPI of each screen
  is shown in the *Screens* tab.
- **HDR**: on an HDR screen, Windows converts the sRGB image of the wallpaper itself (correct colors, white set by
  the Windows "SDR content brightness" slider): nothing looks washed out, no setting needed. The *HDR output* option
  renders the wallpaper into a **16-bit float scRGB** swap chain (`R16G16B16A16_FLOAT`,
  `DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709`): the image is linearized, then scaled to the same SDR white
  (`DISPLAYCONFIG_SDR_WHITE_LEVEL`), without clipping through 8 bits. SDR screen: the usual 8-bit sRGB output,
  whatever the option. Checked with `--force-hdr` (sRGB pixel 0.267 → scRGB 0.0578, exactly the expected value);
  not tested on a real HDR screen.

## Sharing: `.wep` packages

A `.wep` package is a zip archive: the wallpaper files, `project.json` (title, type, main file, preview) and the
current settings / effects (`"settings"`, `"effects"`).

- **Export**: right-click a wallpaper › *Export as .wep package…*. A project (web, `project.json` folder) goes
  whole; a shader goes with its `#include`s and channel images; an image goes with its depth map; the preview is
  the project one or the thumbnail rendered by the engine. Already compressed media are stored as is, text is
  compressed.
- **Import**: *Import* button, **drag and drop** onto the window (files, folders, packages), or **double-click** a
  `.wep` when the association is on (*Settings › Library*, `HKCU\Software\Classes` keys only, removed when
  unchecked). When the application is already running, the path is passed to it (`WM_COPYDATA`); otherwise it
  starts and opens the Library.
- **Security**: entry names are rejected when absolute, containing a drive, `..`, `:` (alternate stream),
  forbidden characters, a device name (`CON`, `NUL`…) or ending with a dot; 5,000 files and 2 GiB decompressed at
  most; compression ratio > 200 rejected beyond 10 MiB (zip bomb); actual sizes capped during extraction (declared
  sizes may lie); encrypted archives rejected; `project.json` validated (known type, main file present). Extraction
  into a temporary folder **inside the library**, renamed only once everything succeeded: a rejected package leaves
  nothing behind.
- Zip: [miniz](https://github.com/richgel999/miniz) 3.0.2 (a single C file, MIT license), downloaded by CMake with
  its SHA-256 hash verified.

## Overlay effects and interaction

Set **per wallpaper** in the Library side panel (*Effects and interaction*, with a reset) and visible live in the
preview (clicking the preview triggers a ripple). Shaders, videos and images; not web wallpapers (WebView2 composes
its content itself).

- **Post effects**, applied in the chosen order (up / down arrows): chromatic aberration, Gaussian blur (two
  separable passes), bloom (soft threshold, half resolution), vignette, film grain, scanlines.
- **Particles** drawn on top, procedural (no particle buffer): rain on glass (lens-like drops refracting the
  wallpaper, highlight, dark rim, sliding drops), snow, fireflies, dust in light beams. They react to sound (bass,
  beats) and to the mouse (snow moves aside, fireflies are attracted, dust swirls, rain clears under the cursor),
  adjustable.
- **Mouse**: ripples when clicking the desktop (radial distortion of the final image, 8 at most, 1.6 s) and a
  glowing trail following the cursor (adjustable color), from `InputForwarder`.
- **Cost**: without any effect, the wallpaper is drawn directly into the swap chain (no pass, no texture). With
  effects: the wallpaper draws into a scene texture (never overwritten, so that a still image does not have to be
  redrawn), each active effect adds a fullscreen pass, then a final pass writes into the swap chain. A static effect
  (e.g. a vignette on an image) keeps the loop idle; grain and particles redraw every frame. Textures are released
  while paused. Measured: aurora 4.2% → 7.5% GPU with aberration, bloom, vignette, grain and rain
  (`docs/bench-phase5.txt`).

## 2.5D parallax (depth map)

An image paired with its **depth map** becomes a scene in relief: each plane follows the mouse according to its
distance, the foreground slides in front of the background.

- **Files**: `photo.jpg` + `photo_depth.png` (or `photo.depth.png`) in the same folder, grayscale, **bright =
  near** (MiDaS / Depth Anything convention), 8 or 16 bits, any size (reduced to 1024 px). The map does not show up
  as a wallpaper of its own; it follows the image on import and in `.wep` packages. Bundled example: **Valley in
  relief** (`assets/images/valley`, generated by `tools/gen-depth-demo.js`).
- **Settings** (side panel, only shown when a map is found): relief on, relief strength, still plane (depth that
  does not move: 0 = background, 1 = foreground), automatic motion (slow figure-eight orbit, no mouse needed),
  inversion (bright map = far). The *mouse parallax* sets the response to the cursor.
- **Rendering**: for each pixel, a search for the image point landing there ("parallax occlusion mapping": layers
  walked from the foreground to the background, 8 to 64 steps depending on the amplitude, then interpolation).
  **Edges**: the map is prepared on load (range stretched between the 1st and 99th percentiles, foreground dilated
  by ~0.4%, then smoothed): the unavoidable stretching behind an object falls into the background, not on the
  object; a zoom computed from the settings (never from the mouse) guarantees that no image edge shows.
- **Cost**: like a regular image, nothing is redrawn while the mouse is still (idle loop). With automatic motion,
  one image per frame: 60 FPS, ~3% of a core and ~2.6% GPU (RTX 3080, 2 1080p screens, `docs/bench-phase9.txt`).
- **Getting a map**: the application does not compute depth and downloads nothing. Produce a map separately, for
  example with a depth estimation model you run yourself (Depth Anything, MiDaS), photo editing software that exports
  a depth map, or the Z pass of a 3D render (Blender: normalized *Mist* or *Z*, inverted so that near is bright).

## Control and comfort

- **Global hotkeys** (`RegisterHotKey`, active even with the window closed), editable in *Settings › Shortcuts*
  (click, then press the combination; Esc cancels, Backspace clears):

  | Action | Default |
  |---|---|
  | Next wallpaper | Ctrl + Alt + → |
  | Previous wallpaper | Ctrl + Alt + ← |
  | Pause / resume | Ctrl + Alt + P |
  | Mute | Ctrl + Alt + M |
  | Show / hide the window | Ctrl + Alt + W |

  Conflicts are reported: the same combination for two actions, or a combination already taken by another
  application. A combination without Ctrl / Alt / Shift / Win is only accepted for F13–F24, Pause and the media keys.
- **Previous wallpaper**: per-screen history (20 wallpapers), otherwise the rotation order backwards.
- **Scheduling** (*Automation* tab, takes priority over the playlist):
  - time slots (15-minute steps, a slot may go past midnight, outside any slot the chosen wallpaper stays);
  - sunrise and sunset computed locally (NOAA algorithm, ~1 min precision) from a latitude and longitude typed by
    hand, with offsets; midnight sun and polar night handled;
  - Windows light / dark theme (`AppsUseLightTheme`, followed live through `WM_SETTINGCHANGE`).
  The wallpaper is only imposed when the slot changes: a manual choice stays until the next slot.
- **Profiles**: *Gaming* (30 FPS, 75% quality, muted, pause when maximized), *Work* (30 FPS, 30% volume),
  *Battery* (15 FPS, 50% quality, slowed down rather than stopped on battery), plus custom profiles (FPS, quality,
  pause rules, volume, mute). Priority: rule of the foreground application (e.g. `game.exe`), then the "on battery"
  profile, then the chosen profile; switches after ~1 s of stability.
- **Accessibility**: "Show animations in Windows" is respected (`SPI_GETCLIENTAREAANIMATION`, followed live).
  Reduced mode (automatic, always or never): 15 FPS at most, no parallax nor transition, no interface animation.
- **Notification area**: Previous wallpaper, Scheduling (checkbox), Profile submenu.

## Transitions

When the wallpaper changes (manually, playlist, "next wallpaper", schedule), the old and new wallpapers are each
rendered into a `RenderTexture`, then composed by a transition shader: **fade**, **dissolve** (fractal noise with a
glowing rim), **wipe** (random direction, soft edge), **zoom and fade**, or **random**. Duration from 0 to 3 s
(0 = hard cut). Global setting in *Settings › Display › Transitions*, own setting in *Playlist*.

- The old wallpaper is only released at the end of the transition, together with the two intermediate textures (no
  VRAM kept while idle).
- Reapplying the same wallpaper (setting reset, retry) never triggers a transition: a video is therefore never
  decoded twice for nothing (and the same video file stays shared between screens).
- A web wallpaper displays itself (WebView2): hard cut when it is the old or the new wallpaper.
- A surface paused during a transition finishes it immediately.

## Wallpaper types

| Type | Files | Engine | Settings |
|---|---|---|---|
| Shader | `.hlsl` | real-time Shadertoy-style HLSL | speed, hue, color, brightness, parallax, `@param` |
| Video | `.mp4`, `.webm`, `.mkv`, `.mov`, `.avi`, `.wmv` | Media Foundation (Media Engine), **GPU** decoding (D3D11VA), frames copied in VRAM | playback speed, fit, parallax, hue, color, brightness |
| Image | `.png`, `.jpg`, `.bmp`, `.webp`, `.gif` (animated) | WIC; GIFs recomposed frame by frame; 2.5D relief when a depth map comes with the image | fit, parallax (1 by default), GIF speed, relief… |
| Web | `index.html` (+ `project.json`) | Microsoft WebView2 | `properties` section of `project.json` |

- **Video**: seamless loop; the same video shown on several screens (or in the preview) is decoded and heard only
  **once**. After a long pause, the decoder is released and playback resumes at the same spot. "Fill", "fit" or
  "stretch". The available codecs are the Windows ones (H.264, and HEVC/VP9/AV1 depending on installed extensions).
- **Image / video**: nothing is redrawn while the image does not change (new frame, parallax movement, setting): a
  still image costs almost nothing.
- **Web, 100% local**: the wallpaper folder is served on a virtual domain (`https://wallpaper.example/`); every
  request or navigation to the outside is blocked (and logged), the browser network services (component updates,
  sync, SmartScreen…) are turned off. Profile: `%LOCALAPPDATA%\WallEnginePaper\WebView2`. Since the desktop icons
  capture the mouse, moves and clicks are replayed in the page (`pointermove`, `mousemove`, `mousedown`,
  `mouseup`, `click`) and exposed through the `window.wallEnginePaper` object (see
  [JavaScript API](#javascript-api-for-web-wallpapers)).

  Now playing: `GlobalSystemMediaTransportControlsSessionManager` (C++/WinRT, dedicated thread) — any player that
  shows up in the Windows media controls (Spotify, browsers, Windows player…). Statistics: `GetSystemTimes`,
  `GlobalMemoryStatusEx`, PDH counters "GPU Engine" (3D engines) and "GPU Adapter Memory", `GetSystemPowerStatus`.
  Theme: `AppsUseLightTheme` and the DWM accent color, pushed on load and on every change. Can be turned off in
  *Settings › Library › System integration*. Nothing is sent outside the PC; the log contains neither title nor
  artist.

  Sample wallpapers: **Now Playing** (`assets/web/nowplaying`: blurred cover art in the background with a
  crossfade, title, progress, mirrored spectrum, beat pulse, demo mode without music) and **Widgets**
  (`assets/web/widgets`: large clock, date, processor / memory / graphics / battery gauges, Windows light or dark
  theme and accent color).

  `project.json` of a web wallpaper (full example: `assets/web/constellation`):

  ```json
  { "title": "Constellation", "type": "web", "file": "index.html", "preview": "preview.png",
    "properties": { "count": { "type": "slider", "label": "Stars", "value": 220, "min": 40, "max": 600 },
                    "color": { "type": "color", "value": [0.55, 0.42, 1.0] },
                    "attract": { "type": "bool", "value": true } } }
  ```

On failure (missing codec, unreadable file, missing WebView2 runtime), the wallpaper is retried once, then replaced
by the fallback shader, with a notification.

## Building

Requirements: Visual Studio 2022 (17.8+) or 2026 with "Desktop development with C++", CMake ≥ 3.26.
The dependencies (nlohmann/json, Dear ImGui, WebView2 SDK, miniz) are downloaded once by CMake, SHA-256 hash
verified. The Release build also produces `WallEnginePaper.pdb` (same binary) to read crash reports.

```powershell
cmake --preset vs2022            # or vs2026
cmake --build --preset vs2022-release
```

**CI** (GitHub Actions, `.github/workflows/ci.yml`): on every push to `main` and every pull request, Release build
and `ctest` on `windows-latest`, dependencies cached (key: hash of `cmake/Dependencies.cmake`).

**Release** (`.github/workflows/release.yml`): pushing a `vX.Y.Z` tag builds, tests, then `tools/package.ps1`
produces the portable zip, the symbols zip and the Inno Setup installer (`installer/WallEnginePaper.iss`), attached
to a GitHub Release (notes: `docs/release-notes.md`). Run by hand (*Run workflow*), it does the same without
publishing (artifacts only). Locally, without the installer:

```powershell
powershell -File tools/package.ps1 -BuildDir build/vs2026/Release -Version 2.2.0   # dist/
```

The CI is the only place where the network is used besides downloading the dependencies; the application never
uses it.

## Source tree

```
CMakeLists.txt, CMakePresets.json, cmake/      Build, FetchContent dependencies, version
.github/workflows/                           CI (build + tests) and Release (v* tag)
installer/WallEnginePaper.iss                Inno Setup installer; tools/package.ps1: portable zip, symbols, installer
res/                                         app.ico (multi-size), logo.png, manifest, resources
assets/shaders/                              aurora, plasma_spectrum, starfield + pack (shockwaves, spectral_tunnel,
                                             synthwave, nebula, reaction_diffusion, ink, ocean, geode)
assets/images/valley/                        Valley in relief (image + depth map, tools/gen-depth-demo.js)
assets/web/                                  constellation, nowplaying, widgets, sphere (WebGL2), orbits (Canvas)
src/
  main.cpp
  app/AppServices.h            Interface read / driven by the UI (UI ⇄ engine decoupling)
  app/Application.*            Paced loop (wallpapers + UI), surfaces, pauses, playlist, tray, lock screen
  audio/                       AudioCapture (WASAPI loopback), SpectrumAnalyzer (64-band FFT, zones),
                               BeatDetector (beats, tempo)
  i18n/                        Tr / TrFormat / TrText, language (auto, fr, en), French.inc (translations)
  core/                        Log, paths (%APPDATA%\WallEnginePaper), UTF-8/16, Win32 RAII, FileWatcher
  config/                      AppConfig + JSON, ConfigManager (deferred atomic save)
  desktop/                     DesktopHost (classic WorkerW + 24H2), screens, MonitorContext (surface)
  input/InputForwarder.*       Global cursor without a hook
  library/Library.*            Local catalog (assets, imported wallpapers, folders, project.json)
  library/Package.*            .wep packages: export, safe import (miniz)
  render/                      Shared D3D11 device, FrameLimiter, RenderTexture, TextureLoader (WIC),
                               TransitionRenderer, TextureWriter (PNG captures),
                               EffectsRenderer (post effects, particles, ripples, trail),
                               HdrOutput (HDR screen, SDR white, sRGB → scRGB conversion)
  effects/Interaction.*        Cursor ripples and trail (pure logic)
  system/                      Autostart (Run key), FileAssociation (.wep, HKCU), LockScreen (WinRT, MTA thread),
                               SystemInfo (theme, animations, accent, foreground app), MediaSession (SMTC),
                               SystemStats (CPU, RAM, GPU through PDH, battery), GpuUsage (measurements)
  control/                     SunTimes (NOAA), Scheduler, Profiles (effective settings), HotkeyManager
  watchdog/PerformanceWatchdog.*  Fullscreen / maximized per screen, battery, presentation mode
  wallpaper/IWallpaperBackend.h, WallpaperFactory.*   Shared contract, factory
  wallpaper/shader/            ShaderBackend (Shadertoy-style HLSL), ShaderSource (@param, @buffer, @channel,
                               compiler messages)
  wallpaper/media/             MediaCompositor: fit, parallax, color, 2.5D relief (images and videos)
  wallpaper/scene/             SceneBackend (images), GifAnimation (animated GIFs), DepthMap (2.5D parallax)
  wallpaper/video/             VideoPlayer (shared Media Engine), VideoBackend, VideoThumbnail
  wallpaper/web/               WebBackend (WebView2 locked to local content + JS bridge)
  ui/                          ControlPanel (window + ImGui), ControlPanelViews, ShaderEditor, UiStyle, TrayIcon,
                               Juice (animations, springs, particles, synthesized sounds, precise sliders),
                               FileDialogs
tests/                         Tests (ctest)
```

## Audio-reactive wallpapers

- **Capture**: WASAPI "loopback" on the default audio output: only what the PC sends to the speakers (never the
  microphone), analyzed locally. Dedicated thread, follows output changes (headset…).
- **Analysis**: 2048-sample FFT (Hann window), a new analysis every 512 samples (~94/s), 64 bands normalized in dB
  (+3 dB/octave compensation), fast attack, slow release. Above about 1 kHz the bands are logarithmic; below, one
  band per FFT bin. Bass: bands 0 to 9 (~20–260 Hz), mids 10 to 48 (~260 Hz–3.9 kHz), treble 49 to 63.
- **Auto gain** (on by default): a quiet source is raised by up to +18 dB (slow RMS envelope, ~4 s), never
  attenuated, frozen during silences to avoid a jump when the sound resumes.
- **Validation**: sine waves (100 Hz, 1 kHz, 8 kHz), pink noise and a 120 BPM kick actually played and read back in
  loopback with `--audio-debug`: right band, flat pink noise (~0.5 on the three zones), back to 0 within a second of
  silence, estimated latency < 50 ms (43 ms window + 10 ms polling). An interrupted capture (device disabled, mix
  format changed) is reopened automatically.
- **Bass / mid / treble**: three frequency zones (~20–250 Hz, 250 Hz–4 kHz, 4–16 kHz), a mix of the maximum and the
  average of the bands, smoothed by an adjustable attack and release (10 ms / 200 ms).
- **Beat and tempo**: "SuperFlux" spectral flux (rise of the dB spectrum compared with the maximum of the
  neighboring bins of the previous analysis, bass weighted ×1, mids ×0.4, treble ×0.1); a beat is a local peak above
  an adaptive threshold (mean + 1.5 σ over 1.5 s, 2 × the mean, 30% of the strong attacks of the last 3 seconds,
  divided by the sensitivity). Tempo: autocorrelation of the novelty over 6 s, twice per second, weighted around
  120 BPM (avoids octave errors), parabolic interpolation, a change must be confirmed twice; forgotten after 5 s
  without beats. Intensity is 1 on the beat and decays over a quarter period.
  Measured in real loopback: kick at 120 BPM → 119.8 BPM, kick at 128 BPM → 127.9 BPM (in ~3 s), pink noise → no beat.
- **Use**: shaders (`iBass`, `iMid`, `iTreble`, `iBeat`, `iBpm`, `iBeatTime`, `iBeatCount`, `AudioBand(i)`,
  `AudioSample(x)`, `iAudioLevel`), web wallpapers (`wep.audioBands`, `wep.bpm`, `wep.on('beat', …)`,
  `wep.on('audio', …)`), interface preview. Settings: *Settings › Audio* (on/off, sensitivity, auto gain, beat
  sensitivity, attack / release, live spectrum, bass / mid / treble meter with beat dot and tempo).
- **Cost**: the capture only runs when something is drawn; while paused or in a fullscreen game, no audio thread.

## Tests

```powershell
cmake --build --preset vs2026-release --target WallEnginePaperTests
ctest --test-dir build/vs2026 -C Release
```

`tests/SpectrumAnalyzerTest.cpp`: pure sine waves (100 Hz to 12 kHz) in the right band, empty silence, falloff,
level proportional to the volume, auto gain (quiet source raised, loud sound untouched, silence), bass / mid /
treble zones, adjustable release.
`tests/BeatDetectorTest.cpp`: clicks at 90/120/128/140 BPM and kick + hi-hat at 100/120/128 BPM (tempo within
±2 BPM, number of beats, hi-hat ignored), intensity decay, silence, pink noise and sustained tone without beats,
tempo forgotten, sensitivity. `LWE_BEAT_TRACE=1` prints the novelty and the threshold frame by frame.
`tests/ConfigTest.cpp`: JSON round trip of the newer settings (lock screen and interface included), old
`config.json` (defaults), out-of-range values clamped, random transition always concrete.
`tests/EffectsTest.cpp`: activity and animation of effect settings, JSON round trip, invalid order replaced,
ripples (8 at most, lifetime) and trail (spacing, 24 points, fading).
`tests/ShaderSourceTest.cpp`: `@param` / `@buffer` / `@channel` annotations (feedback, resolution, image, audio,
keyboard, reported errors), compiler messages mapped back to the file line, "New shader" template.
`tests/PackageTest.cpp`: safe or rejected archive paths, `project.json`, folder name, export → import round trip
(shader + channel image, settings, effects; image + depth map), hostile archives rejected without writing anything
(zip-slip, absolute path, zip bomb, size, no `project.json`, not a zip), single root folder accepted.
`tests/ControlTest.cpp`: sunrise / sunset (Paris summer / winter, New York, Sydney, polar Tromsø), time slots
(across midnight, gap, end excluded), sun and theme modes, hotkey formatting and parsing, executable matching,
profile priority, effective settings (profile, reduced motion).
`tests/I18nTest.cpp`: forced or automatic language, fallback to English, ImGui `##` identifiers preserved,
`TrFormat`, `TrText`, consistent French table (unique keys, same `{}` fields, line breaks and `%` in both languages:
a translation can never cause a formatting error).
`tests/DepthMapTest.cpp`: matching map (`_depth`, `.depth`, a map without an image = ordinary wallpaper), range
stretched despite an outlier pixel, inversion, uniform map, foreground dilation and step smoothing, cover zoom large
enough for any focus plane, number of steps.

## Architecture notes

**Desktop attachment.** `DesktopHost` sends `0x052C` to `Progman`, then detects the layout: *classic* (top-level
WorkerW behind the icons) or *24H2+* (WorkerW child of Progman: our surfaces are inserted below
`SHELLDLL_DefView`, with `WS_EX_LAYERED`). On exit, the native wallpaper is repainted; an exception filter does the
same on a crash. Explorer restarts and screen changes are handled.

**Pauses.** Global pause (manual, display off, locked session, battery) and **per-screen** pause: every 500 ms,
`PerformanceWatchdog` spots a fullscreen or borderless application (or a maximized one, optionally) on each
screen; only the covered screen stops being drawn. When nothing is drawn anymore, the thread sleeps (0% CPU) and
the driver's temporary memory is given back (`IDXGIDevice3::Trim`).

**Cost.** Device created with `PREVENT_INTERNAL_THREADING_OPTIMIZATIONS`, flip swap chains with a latency waitable
object, low CPU priority and lowered GPU priority, shaders compiled once for N screens. Measured (RTX 3080, two
1080p screens, 60 FPS): ~2.3% of a core and ~47 MB with the window closed; ~3% and ~56 MB with the window open.

**Idle.** When no surface has presented anything for ~0.5 s (still image, video between two slow frames) and the
mouse does not move, the loop only wakes up 10 times per second instead of 60: a still image goes from ~1–3% of a
core to ~0.3–0.9%. The slightest mouse movement (parallax), a setting or a wallpaper change immediately restores the
normal pace.

## Making your own wallpaper

Four ways, from the simplest to the freest:

1. **An image or a video**: *Library › Import…* (or drag and drop the file onto the window). The file is copied to
   `%APPDATA%\WallEnginePaper\library`; settings (fit, parallax, color) and effects (bloom, rain…) in the side
   panel. Add a `_depth.png` next to an image for 2.5D relief.
2. **A shader**: *Editor › New* tab. The commented template is saved in the library and shown in the preview on
   every keystroke; errors are highlighted on their line. Add settings with `@param`, sound with `iBass` /
   `iBeat`, passes with `@buffer` (see [Writing a shader](#writing-a-shader)), then *Apply as wallpaper*. An
   external editor works too: every save hot-recompiles.
3. **A web page**: a folder with `index.html` and `project.json` (title, `web` type, preview, settings), imported
   through *Import…* (pick the folder or the `project.json`). Everything is served locally: no CDN, ship
   libraries, fonts and images in the folder. Examples to copy: `assets/web/constellation` (Canvas 2D, settings,
   mouse), `assets/web/sphere` (WebGL2, sound), `assets/web/nowplaying` (now playing), `assets/web/widgets`
   (statistics, theme).
4. **Share it**: right-click › *Export as .wep package…*; the recipient double-clicks the file.

`project.json` fields: `title`, `type` (`shader`, `video`, `image`, `web`), `file` (main file, relative to the
folder), `preview` (image shown in the library), `description`, `author`, `properties`. A property: `type` `slider`
(`value`, `min`, `max`), `bool` or `color` (`[r, g, b]` between 0 and 1), `label`.

### JavaScript API for web wallpapers

Injected before the page loads, read-only: `const wep = window.wallEnginePaper;`

| Member | Type | Content |
|---|---|---|
| `wep.mouse` | object | `x`, `y` (page pixels), `nx`, `ny` (0–1), `inside` (cursor on this screen) |
| `wep.audio` | `Float32Array(64)` | spectrum, 0–1, from bass to treble |
| `wep.audioLevel` | number | overall level, 0–1 |
| `wep.audioBands` | object | `bass`, `mid`, `treble`, 0–1, smoothed |
| `wep.bpm` | number | estimated tempo (0 when unknown) |
| `wep.beat` | number | 1 on the beat, decays until the next one |
| `wep.params` | object | values of the `project.json` `properties` (number, boolean, `[r, g, b, a]`) |
| `wep.volume`, `wep.muted` | number, boolean | application volume (also applied to the page's `<audio>` / `<video>`) |
| `wep.paused` | boolean | wallpaper paused (fullscreen, manual pause…): stop expensive animations |
| `wep.media` | object | `available`, `title`, `artist`, `album`, `app`, `playing`, `position`, `duration` (s), `artwork` (data URL) |
| `wep.mediaPosition()` | function | track position extrapolated since the last update (s) |
| `wep.system` | object or `null` | `cpu` (%), `ram {percent, used, total}` (GB), `gpu` (%), `vram {used, total}`, `battery {percent, charging}`, `time` |
| `wep.theme` | object | `dark`, `accent` (`'#rrggbb'`), `accentRgb` (`[r, g, b]`) |
| `wep.on(type, fn)` | function | subscribes to an event (below) |

| Event | Argument | Frequency |
|---|---|---|
| `'params'` | `wep.params` | on load and on every setting change |
| `'mouse'` | `wep.mouse` | on every move or click (also replayed as `pointermove`, `mousedown`, `click`… on the page) |
| `'audio'` | `wep.audio` | every frame while sound is active |
| `'beat'` | `{bpm, count, time}` (`time`: `performance.now()`) | on every beat |
| `'pause'` | boolean | on every pause / resume |
| `'media'` | `wep.media` | once per second and on track change (cover art only on change) |
| `'system'` | `wep.system` | once per second |
| `'theme'` | `wep.theme` | on load and when the theme or accent changes |

`'media'` and `'system'` are only collected when the page subscribes. Minimal example:

```html
<canvas id="c"></canvas>
<script>
  const wep = window.wallEnginePaper, c = document.getElementById('c'), g = c.getContext('2d');
  let pulse = 0, color = [0.5, 0.4, 1];
  wep.on('params', p => { if (p.color) color = p.color; });
  wep.on('beat', () => { pulse = 1; });
  (function frame() {
    c.width = innerWidth; c.height = innerHeight;
    const r = 60 + 200 * wep.audioBands.bass + 80 * pulse;
    g.fillStyle = `rgb(${color.map(v => v * 255).join(',')})`;
    g.beginPath(); g.arc(c.width * wep.mouse.nx || c.width / 2, c.height / 2, r, 0, 7); g.fill();
    pulse *= 0.9;
    requestAnimationFrame(frame);
  })();
</script>
```

## Writing a shader

```hlsl
// @title My wallpaper
// @description Shown in the library.
// @param float intensity 1.0 0.0 2.0 "Intensity"
// @param color baseColor 0.2 0.5 1.0 "Color"
// @param bool  showBars  true        "Show spectrum"

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;          // bottom-left origin (Shadertoy)
    float3 col = baseColor.rgb * intensity * (0.5 + AudioBass());
    fragColor = float4(col, 1.0);
}
```

Uniforms: `iResolution`, `iTime`, `iTimeDelta`, `iFrame`, `iFrameRate`, `iDate`, `iMouse`, `iMouseNorm`,
`iParallax`, `iMouseInside`, `iAudioLevel`, `iAudioSpectrum[16]` (through `AudioBand(i)`, `AudioSample(x)`).

| Audio uniform | Content |
|---|---|
| `iBass`, `iMid`, `iTreble` | zones ~20–250 Hz, 250 Hz–4 kHz, 4–16 kHz, smoothed, [0, 1] (also `AudioBass()`…) |
| `iBeat` | 1 on the beat, decays until the next one |
| `iBpm` | estimated tempo (0 when unknown) |
| `iBeatTime` | seconds since the last beat |
| `iBeatCount` | number of beats since the wallpaper was shown |

Each `@param` (16 at most) becomes a macro and a setting in the interface; its label is translated when it matches
an entry of the French table. GLSL aliases are provided (`vec2/3/4`, `fract`, `mix`, `mod`, `texture`,
`texelFetch`…). The shader folder is watched (`ReadDirectoryChangesW`): saving the file, an `#include` or a channel
image, even from another editor, hot-recompiles; an error keeps the previous version and goes to the log.

### Multipass and channels

Up to four buffers (A to D, 16-bit floats) rendered in order before the image, with feedback: a pass reading its own
buffer, or a buffer not rendered yet, gets the previous frame (ping-pong).

```hlsl
// @buffer A half                      // mainBufferA pass, at half resolution (or quarter, 0.1 to 1)
// @channel A 0 A                      // iChannel0 of A = A from the previous frame (feedback)
// @channel A 1 audio                  // 64x2 texture: spectrum (v = 0.25) and waveform (v = 0.75)
// @channel image 0 A                  // the image reads buffer A of this frame
// @channel image 1 image noise.png    // image (path relative to the shader), repeated; "clamp" to clamp
// @channel image 2 keyboard           // 256x3: held, pressed this frame, toggle

void mainBufferA(out float4 fragColor, in float2 fragCoord) { /* ... Channel0(uv) ... */ }
void mainImage(out float4 fragColor, in float2 fragCoord) { fragColor = Channel0(fragCoord / iResolution.xy); }
```

Channels are read in the Shadertoy convention (v = 0 at the bottom): `Channel0(uv)` … `Channel3(uv)`,
`ChannelFetch(iChannel0, pixel)`, `iChannelResolution[n].xy`. In a buffer pass, `iResolution` is the buffer size and
the output is raw (no hue nor brightness). The keyboard is only read when the desktop itself has the focus, and only
for a few game keys (arrows, ZQSD/WASD, space, 1-5).

### Built-in editor

**Editor** tab (or *Edit* from the Library): highlighting (keywords, types, functions, uniforms, annotations), line
numbers, HLSL errors highlighted on their line with their message, clickable error list, live preview recompiled
0.35 s after the last keystroke (the preview keeps the last valid version), Ctrl+S, *Apply as wallpaper*. A file
changed in another editor is reloaded, or flagged when the open text is not saved. **New** starts from a commented
template (settings, audio, multipass hints) saved in the user library.

### Content pack

| Wallpaper | Type | Highlights |
|---|---|---|
| Shockwaves | shader, sound | one ring per beat, core on the bass, spectrum circle |
| Spectral tunnel | shader, sound | walls = spectrum, speed following the tempo |
| Synthwave sunset | shader, sound | city = spectrum, grid lighting up on the beat |
| Pulsing nebula | shader, sound | stars on the treble, colors on the mids, core on the beat |
| Reaction-diffusion | multipass shader | Gray-Scott on two buffers (2 steps per frame), mouse and beats seed it |
| Ink in water | multipass shader | ink carried by a divergence-free current, feedback |
| Ocean at dusk | shader | analytic swell, sun glitter, clouds |
| Geode | shader | Voronoi crystals in rings, facets and sparkles |
| Valley in relief | image + depth map | 2.5D parallax, automatic motion |
| Audio sphere | web (WebGL2) | 18,000 points, latitude = frequency band |
| Orbits | web (Canvas) | lit planets with trails, sun on the beat |

Measured cost (RTX 3080, two 1080p screens at 60 FPS, `docs/bench-phase6.txt`): from 2.5% (synthwave) to 11%
(nebula) GPU. A 4K screen has twice as many pixels as these two screens together: about 5 to 22% of this GPU, a
comfortable margin for 60 FPS in 4K on a card three times less powerful.

## Configuration

`%APPDATA%\WallEnginePaper\config.json` (automatic takeover of the former `%APPDATA%\LocalWallpaperEngine`; paths of
bundled wallpapers renamed in 2.1 are migrated on load). Imported wallpapers: `%APPDATA%\WallEnginePaper\library`.
Log: `%APPDATA%\WallEnginePaper\log.txt`.
