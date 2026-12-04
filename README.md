# Snails

They are slow and dumb, and they sure need you!

Snails is a 2D platformer and puzzle game where the main objective is to help the snails reach the level exit.

This repository is a native C++ port of the original game, which is written in C# on XNA. The port has no third-party dependencies: no SDL, no STL containers, no exceptions or RTTI in the runtime.

## The game

There are four game modes:

- **The Escort:** take the snails to the exit.
- **The Exterminator:** kill all the snails.
- **The Snail King:** a special snail, the King, must be taken to the exit and kept alive.
- **Time Attack:** take the snails to the exit within the time limit.

There are many ways to finish a level, and some are better than others. The score depends on the time taken, the number of snails escorted and the coins collected, and it earns a gold, silver or bronze medal.

Main features:

- 84 levels in 4 themes
- Achievements
- Replayability: the same level plays in different ways
- Six languages: English, French, Italian, German, Spanish and Portuguese

The original game is free to play on [Steam](https://store.steampowered.com/app/353260/Snails/) and on [Itch.io](https://xesf.itch.io/snails). Its source is at [xesf/SnailsXNA](https://github.com/xesf/SnailsXNA).

## The port

| Platform | Status |
|---|---|
| macOS | Runs (Metal renderer, Cocoa window, GameController, CoreAudio). |
| PS Vita | Runs on hardware (GXM renderer, pad, touch, rear trackpad). Being tested. |
| Steam Deck and Linux | Builds and passes tests in Docker (X11, OpenGL 3.3, evdev, ALSA). Not yet run on a Deck. |
| Windows | Builds with mingw-w64 and plays back the bot replays identically under Wine. The window and OpenGL path has not been run on Windows yet. |
| iOS, Android | Not started. |

The game plays at HD with an extended view, on a fixed 120 Hz tick. Achievements stay local: there is no Steam SDK. The port keeps the original's quirks and marks them in the code with `// As in the original: ...`.

For the plan, status and decisions, read [docs/PLAN.md](docs/PLAN.md).

## The game assets

The game's source assets (images, sounds and data files) are not GPL and are not in this repository. `assets/src`, `assets/legacy` and the legacy replays are git-ignored and must never be pushed to a public remote. [docs/ASSETS.md](docs/ASSETS.md) records where each file comes from.

What is in the repository is the compiled form that the game reads: the content packs in `content/*.spk`, and the Vita's LiveArea art and manual in `content/vita`. With them, you can build and run the game without any source assets. Only changing the content needs the sources: `make dist-content` rebuilds the packs and the Vita art from a checkout that has `assets/src`.

## Build and run

You need CMake 3.20 or later and a C++17 compiler. Ninja is optional. On macOS, the Xcode command line tools provide the system frameworks.

```sh
make               # configure and build (Debug, in build/)
make test          # unit tests and the bot replays; the content tests too when assets/src exists
make play          # the game in a window, on the packs in content/
make shots         # the game headless on the software renderer, PNG frames in build/shots
make content       # needs assets/src: verify it and build the packs in build/content
make dist-content  # needs assets/src: refresh the committed packs and Vita art in content/
make help          # every target
```

Without Make:

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

[docs/BUILDING.md](docs/BUILDING.md) describes the source layout and the content import. Linux builds run in Docker; see `tools/linux`.

### Windows

The game cross-builds with mingw-w64, in Docker:

```sh
docker build -t snails-windows tools/windows
docker run --rm -v "$PWD":/src -w /src snails-windows tools/windows/build.sh
```

This writes `build-windows/apps/snails.exe`, one self-contained program (add `GUI=ON` for a build without a console window, which logs to `%APPDATA%\Snails\log.txt`). It needs a graphics driver with OpenGL 3.3, finds the packs in a `content` folder beside it (or in `SNAILS_CONTENT`), and keeps saves in `%APPDATA%\Snails`. Gamepads use XInput and audio uses WASAPI.

### PS Vita

```sh
docker run --rm -v "$PWD":/src -w /src vitasdk/vitasdk tools/linux/build_vita.sh
```

This writes `build-vita/apps/snails.vpk`, with the packs, the LiveArea art and the manual from `content/`. Copy it to the Vita and install it with VitaShell. The game writes a log to `ux0:data/snails/log.txt`. The art and the manual are made from the game images by `tools/scripts/make_vita_livearea.py` and `tools/scripts/make_vita_manual.py`, which `make dist-content` runs.

Vita controls:
- **Pad:** the d-pad and left stick move the selection in menus and the cursor in stages. The right stick scrolls panels. Circle goes back.
- **Touch:** the front screen works as the mouse.
- **Rear panel:** slide a finger to move the cursor, tap to click.
- The game follows the last device you used.

## Releases

`.github/workflows/release.yml` builds the macOS app (universal), the Linux and Steam Deck tarball, the Windows zip and the Vita `.vpk`, and attaches them to a release. Push a tag such as `v1.0.0`, or run the workflow by hand with a tag name. iOS and Android are not built yet because they are not ported.

The workflow needs no secret and no other repository. Every package is ready to play, because it contains the compiled packs from `content/`. The source assets are not involved.

The release is created as a draft and published when every package is attached. To keep it a draft, set the repository variable `DRAFT_ONLY` to `true`. A run started by hand publishes only if "publish" is ticked.

## Tools

- **`snailsc`** compiles the content: it imports the legacy files, verifies them and builds the `.spk` packs.
- **`snails-editor`** (macOS and Linux) edits stages, fonts and sprite sets on the real engine, with hot reload and in-place play-testing. It saves the same source files byte for byte.
- **`snails-viewer`** draws real pack content through `SpriteBatch`, on the Metal or the software renderer.
- **`snails --replay FILE.SGD`** plays a recorded solution headless and checks the medal and the score.
- **`snails --script STAGE FILE`** plays a list of timed tool placements and can record the run as an `.SGD`.
- **`tools/scripts/replay_bot.py`** searches for placements that pass a stage. It is slow and solves only some stages; see below.

## Replays

The goal is a recorded solution for every one of the 84 stages at gold, silver and bronze, checked in `ctest`. Recordings from the original game are mostly stale: most no longer finish on the current stage data. The ones made by the bot are in `tests/replays/bot` (5 so far) and run as `replay_*` tests. More recordings are welcome: the game records every run as an `.SGD`.

## Tests

`ctest` runs:
- the unit tests (`snails_tests [filter]`),
- the content tests: import, verify, packs and the texture check against the shipped `.xnb`,
- the bot replays.

## License

The source code is licensed under the [GNU General Public License, version 2](LICENSE), the same as the original game's public source release, which this port derives from. If you use parts of the code, the original authors would like to hear about it.

The licence covers the source code only. The game assets (art, sprites, textures, audio and the data files) are not open source and may not be redistributed; they are not in this repository.

## Credits

The game was created by the original team. This port is built on their code and keeps their game design.

- **Designed and developed by:** Alexandre Fontoura and Jorge Lima
- **Art:** Jorge Lima
- **Music:** Rui Querido
- **Additional levels:** Francisco Ferreira
- **Special thanks:** Adrien Grandemange, Emilio Bologna, Lennart Böwering, Leonor Cachapuz, Marisa David, Michelle Silva, Miguel Lima and Rodrigo A. Gusman
- **Additional sound effects:** [freesfx.co.uk](http://www.freesfx.co.uk/)
