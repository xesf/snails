# Changelog

All notable changes to this project are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow [Semantic Versioning](https://semver.org/).

## [2.0.0] - 2026-12-03

Version 1 was the original C# release on XNA. Version 2 is a rewrite of the game in native C++ with no third-party dependencies, so this release starts again from the original's game design and data, on a new engine.

### Added

- **A native C++ port of the whole game.** The engine (`src/brain`) and the game (`src/game`) are ported from the original's BrainEngine and SnailsEngine: all 84 stages in 4 themes, every object and tool, the menus and screens, achievements (kept local, with no Steam SDK), the tutorial and How to Play pages, and six languages. It plays at HD, with an extended view that follows the screen's aspect, on a fixed 120 Hz tick.
- **macOS:** a Metal renderer, Cocoa window, GameController and CoreAudio. Packaged as a universal `Snails.app`.
- **PS Vita:** a GXM renderer, pad, touch, SceAudio and a LiveArea bubble with a manual, packaged as a `.vpk`. The front screen is the mouse and the rear panel is a trackpad (slide to move, tap to click). The right stick scrolls panels, and the cursor is drawn so you can see the selected control. Circle on the main menu returns to the intro.
- **Linux and Steam Deck:** an X11 and OpenGL 3.3 build, with evdev gamepads and ALSA audio. The input mode follows the last device used.
- **Windows:** a Win32 and OpenGL 3.3 build, with XInput gamepads and WASAPI audio, packaged as a self-contained `Snails.exe`.
- **Stage, font and sprite editors** in `snails-editor` (macOS and Linux): edit any stage's data, paint tiles, add and delete objects, undo and redo, hot reload, and play-test in place with the tools.
- **`snailsc`**, a content compiler that imports the original's data and builds compact packs, with checks that every conversion round-trips.
- **Gameplay replays.** `snails --replay FILE.SGD` plays a recorded solution and checks its medal. `snails --script` plays timed tool placements and records them, and `tools/scripts/replay_bot.py` searches for solutions. Five bot recordings are included and run as tests.
- **GitHub Actions release workflow** that builds the macOS, Linux, Windows and Vita packages, with the compiled content packs inside, and attaches them to a release, published when every package is there.
- **GPL v2 license**, the same as the original's source release.

### Changed

- The game ships as compiled content packs (`content/*.spk`) instead of loose files. The source assets are not part of this repository.
- Saves and settings use each platform's usual folder: `%APPDATA%\Snails` on Windows, `~/.local/share/Snails` on Linux, and `ux0:data/snails` on the Vita.

### Known limitations

- The Windows window, its OpenGL context, XInput and WASAPI have not been run on a Windows machine yet. The simulation itself plays back identically under Wine.
- Steam Deck is built and tested in Docker only, and the Deck's touch screen is read as a mouse.
- Most of the original's recorded solutions no longer finish on the current stage data, so only five medal replays are checked. Recording the rest is still to do.
- iOS and Android are not started.
- Windows and macOS builds are not signed or notarised: macOS asks you to allow the app on first launch, and Windows may show a SmartScreen warning.

[2.0.0]: https://github.com/xesf/snails/releases/tag/v2.0.0
