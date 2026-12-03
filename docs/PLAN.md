# Snails native port: modernization plan

Port Snails from C# on XNA/FNA to native C++ with no third-party dependencies, so that it builds natively on macOS, PS Vita and Steam Deck/SteamOS first, then on the other platforms the original shipped on (Windows, Linux desktop, iOS, Android, Xbox). The original assets stay the source of truth. A new content compiler turns them into a binary pack, and the authoring tools are rebuilt on the new engine.

## Status

**Phase 1 (data) is complete as of 2026-11-28.** All legacy content imports, verifies and builds into packs, and every conversion is checked by a round trip:

- Data: 280 XML files. Values are typed from the C# reads, 135 stages are converted to `stage.json` and 6 languages to `loc.json`, and the rest stays generic record JSON.
- Images: 38 atlases. The shipped `.xnb` textures confirm both the sources and the premultiply rule.
- Audio: 106 sounds. Effects stay PCM16 and music is QOA, which decodes bit-identically with ffmpeg.
- Fonts: 9 sprite fonts, baked from the compiled XNA fonts.
- Packs: 7, about 50 MB.
- Tests: `ctest` runs the unit tests plus import, verify and build over the real assets.

Moved to later phases: dedicated source formats for sprites, fonts and UI screens arrive with their editors (phase 7); until then they are record JSON. `verify` checks that `levels.xdf` agrees with the stage files (it does). The build does not compute those fields yet.

**Phase 2 (engine core) is in progress.** Done so far:

- XNA math and the graphics device interface.
- The software reference renderer, with exact tests and a golden image.
- `SpriteBatch` and `SpriteFont` with XNA 4 semantics.
- The macOS platform layer: Cocoa window, keyboard, mouse and GameController input, CoreAudio, paths.
- The Metal backend. It matches the software renderer within filtering precision (`make compare`).
- The audio mixer, with streamed QOA music.
- `snails-viewer`, which draws real pack content.
- A top-level `Makefile`.

- The original effects (Gaussian blur, gray blur, water waves) on both renderers.
- The reference harness for the original game (`tools/reference`, `make reference`). It exports `SnailsGame` with `git archive`, so the original repository is never touched, then adds a fixed 1/60 s timestep, a seeded random generator, windowed mode, and screenshots at chosen frames.

Still to do in phase 2:

- Build and run the reference harness. It needs mono, which is being installed.
- Verifying the original's `TextFont` bitmap-font drawing. It arrives with the BrainEngine port in phase 3.

**Phase 3 (BrainEngine port): the engine is ported, and the menus run.** `docs/PORTING.md` lists each subsystem. `BrainGame` runs on a 120 Hz `FixedTicker` and letterboxes into the back buffer. With the first SnailsEngine screens (phase 4 work), the game boots through the logo to the main menu, options (sound and language) and theme and stage selection, on Metal and headless on the software renderer (`make play`, `make shots`). Matching those screens against the original still needs the reference harness (mono).

**Phase 4 (game port): every object type used by the 84 stages is ported**, with lighting, stage sound, the loading tip and the gameplay recorder. All stages load and play headless. `snails --replay` plays the original's recorded solutions (35 in `tests/replays/legacy`, 23 stages, all recorded on older stage builds); 6 reproduce their medal so far. Still to do: the per-medal replay goal (pass every stage at every medal, with new recordings where needed).

**Phase 5 (Steam Deck / Linux): done except Steam services, which are dropped** (decision 2026-11-29: achievements stay local; no Steam SDK). The Linux layer (X11, GLX, evdev, ALSA, all loaded with `dlopen`) and the OpenGL 3.3 renderer build and pass in Docker (`tools/linux`); GL frames match the software renderer under Mesa. The view extends to the screen's aspect (1280 x 800 on the Deck), and the input mode follows the last device used. Not yet run on Deck hardware.

**Phase 6 (PS Vita): builds, not yet run.** The GXM renderer, SceCtrl, touch and SceAudio layer compile with vitasdk, and `tools/linux/build_vita.sh` produces `snails.vpk`. The Vita uses the original's PSMobile settings; its presentation checks out in the software renderer (`--platform PSMobile --size 960x544`). Hardware is needed for the GXM details marked in `vita/gxm_device.cpp`, 60 fps and the memory budget.

**Phase 7 (editors): the stage editor has started.** `snails-editor` (macOS and Linux) runs the real engine with an in-house immediate-mode UI. It edits a stage's source record and rebuilds the live stage from it, so every object type's fields are editable and unknown fields survive: open any of the 84 stages, pan and zoom, select and drag objects, edit fields, save. All 84 stages load and save byte-identical. It also paints tiles from the theme's palette, adds objects from the stage data's templates, deletes them, and play-tests in place (Play runs the stage from its start-up phase; Stop rebuilds it from the record). It has undo and redo, edits the stage's own fields, and draws the links between objects. Link mode toggles an object's linkTo by clicking the selected object's targets. The stage panel also edits the medal criteria, layers and tools (times as hh:mm:ss). Still to do: playing with the tools during a play-test, the Sprite and Font editors, hot reload.

**Phase 8 (other platforms): Windows has started (2026-12-03).** `src/platform/windows` is a Win32 window with a WGL OpenGL 3.3 core context (the GL device shared with Linux), keyboard and mouse, XInput pads (loaded at runtime), WASAPI audio, `%APPDATA%` saves and UTF-16 file paths (`core/file.cpp`). It cross-builds with mingw-w64 in Docker (`tools/windows`) into one static `snails.exe`. The bot replays play back with identical scores and times under Wine, so the simulation is the same on Windows. Not yet run on a real Windows machine: the window, the GL context, XInput and WASAPI are untested (Wine on macOS cannot create a core GL context). The release workflow builds and packages it. iOS and Android are not started.

## 1. What we are porting

Sources surveyed: `../SnailsGame` (920 commits, 2012-2022, the FNA build), `../SnailSrc` (WP7/Win8, MonoGame fork, up to 2013), `../SnailsSteam` (Steam, 2015), `../SnailsiOS` (MonoGame iOS, 2014), `../SnailsXNA` (public GPL release, 2022), `../SnailsRes` (artist masters).

| Layer | Source | LOC (C#, FNA build) | Port target |
|---|---|---|---|
| BrainEngine: generic engine on XNA | `SnailsGame/Snails/BrainEngine` | 21.3k (of 25.5k) | `src/brain/` |
| SnailsEngine: game | `SnailsGame/Snails/SnailsEngine` | 51.1k (of 74.7k) | `src/game/` |
| Content pipeline | `SnailsExtensionContent` | 0.6k | `tools/snailsc` |
| Stage Editor: in-game WinForms, `#if STAGE_EDITOR` | `SnailsEngine/StageEditor` | 19.1k | `tools/editor` |
| Sprite Animation Studio | `Tools/SpriteAnimationEditor` | 20.1k | `tools/editor` |
| FontEdit | `Tools/FontEdit` | 3.1k | `tools/editor` |
| LevelsUpdater | `Snails/LevelsUpdater` | 0.1k | folded into `snailsc` |
| DataFilesEditor, TestResolution, TestSpriteBatchEffect | `Tools/` | 3.3k | dropped (see 7) |

The following code is dropped and not ported: ads (`Advertising/`), closed beta (`Beta/`, `Web/`, `Service References/`), WinForms EULA and message box, WP7 `SystemInformation`, the stale duplicate quadtree under `Secutiry/`, and the no-op `Encryption` (it returns its input unchanged).

### Facts that shape the design

- **The XNA surface is small.** Rendering is immediate-mode SpriteBatch quads through one orthographic matrix, with AlphaBlend or Opaque blending, plus:
  - stencil masks, written with an AlphaTestEffect
  - scissor clipping
  - LineList lines
  - render targets (stage, lighting, blur, water)
  - three ps_2_0 shaders: `gaussian-blur`, `gaussian-blur-gray` and `water-waves`
- **The other XNA APIs used are also basic.**
  - Audio: SoundEffect instances (volume, pitch, pan, loop) and a Song/MediaPlayer music stream. XACT is not used.
  - Input: mouse, keyboard, gamepad and touch gestures, all folded into an `InputActions` bitmask.
  - Not used: GetData, FromStream, StorageDevice or GamerServices.
- **Every asset has a raw source.** The only exception is `intro-xhd`, and nothing references it. Images are 38 PNG atlases, audio is mp3 (with ogg copies), and all structured data is XML. No `.xnb` file is needed.
- **All structured data uses one model.** Every custom content type is XML, read into a generic `DataFileRecord` tree (records and string fields), then written as `BinaryDataFile`. Values are parsed loosely: both `1,2` and `1.2` are accepted as decimals, times look like `"00:02:00"`, and colors like `"{R:0 G:0 B:0 A:255}"`.
- **Platform differences are already data-driven.** `game-settings.xdf` uses `<Condition platform|presentation|useTouch>` entries. Everything is authored at 1280x720, and the screen `.xdf` files carry HD/LD layout overrides. There are no per-platform texture sets. The FNA build defines only `MONOMAC`, so every FNA build reports itself as MacOSX.
- **Nothing is deterministic.**
  - The timestep is variable (`IsFixedTimeStep = false`), with no clamp on dt.
  - Fast-forward multiplies dt by 4 rather than running more steps.
  - `Random` is seeded from `DateTime.Now.Millisecond`.
  - The `.sgd` replays are approximate input scripts, not exact recordings.
- **Known defects to fix during the port:**
  - The save-folder path is computed and then discarded (`BrainGame.cs:161`).
  - `spriteset/tools.ss` and `debug.ss` reference images that don't exist.
  - The StageEditor references a `Sprite.Image` member that may not compile.
  - The binary writer writes Vector2 and Size, but the reader can't read them.

## 2. Repository baseline and merges

**Baseline:** `SnailsGame`, branch `next` (`a5188cc4`). This is the FNA port plus the 2022 cleanup.

The five repos are snapshots of one codebase:

| Repo | Relationship to `SnailsGame` |
|---|---|
| `SnailSrc` | `SnailSrc` HEAD is the `old` branch, the same hash |
| `SnailsSteam` | Its `master-mac` is the `steam` branch. It is based on `SnailSrc` and was **never merged** into `next` |
| `SnailsiOS` | Re-imported into `main` with rewritten history, and lossy: about 28 commits and many `.cs` hunks are missing |
| `SnailsXNA` | The same code as the `public` branch (`next` minus the 2022 commits), with prebuilt `.xnb` files and no asset sources |

Core gameplay (StageObjects, Snail, tools) and the 84 stage files match in every repo.

Cross-repo cherry-picks won't apply, because of rewritten hashes, CRLF differences and the 2022 cleanup. So each item below is ported once, directly into the C++ code, from the listed commit:

| From | Commits | What | Action |
|---|---|---|---|
| SnailsSteam | `f15c997`, `aafea66` | A tool hotkey also starts the stage (`ToolsMenu.AnyToolShortcutKeyPressed`, `StageCursor`); loading tips in `StageStartScreen` | Port (gameplay/UX) |
| SnailsSteam | `321db87` | Escape closes the how-to-play window (`GamePlayButtons.Close`); hints MSG_HINT1-10 | Port |
| SnailsSteam | `fb10562` | Cloud saves (`PlayersProfileManagerCROSS` through Steam); localized loading tips (`language_*.xdf`, `UILoadingTip`, Credits) | Port: tips into `loc/`, cloud through `src/services` |
| SnailsSteam | `9ad155a`, `d16e8fa`, `80c830c`, `53d0cbd`, `77bc5b5` | Steam achievements: `IGamerServicesProvider`, stats-driven `PlayerStats` (`SteamStatIds`), revised `achievements.xdf` (`SuccessfullyCompleteFirstLevel`) | Port as the `services` interface. **Take `achievements.xdf` from SnailsSteam**, because the Steam app's achievement IDs must match |
| SnailsiOS | `4eb8b64`, `f52f1dd` | Background parallax origin when zoomed out (`SnailsBackgroundLayer`, `MaxZoomOut`) | Port (visual bug fix) |
| SnailsiOS | `2ea9ab0` | Pinch-zoom delta computed per gesture | Port (touch) |
| SnailsiOS | `69352f6` | `AchievementsManager.QueueAchievement` skips duplicates | Port (bug fix) |
| SnailsiOS | `b659a95` | LDW presentation (iPhone 5 wide), rotation sensitivity | Port as part of runtime presentation selection |
| SnailsiOS | `f3bef7b`, `5e47bae` | Board tile culling by camera rect | Port (needed for Vita performance) |
| SnailsiOS | `374c4b8`, `07c615f`, `e2ac1cb`, `6989523`, `20d61bf`, `6e64597` | Resolution-independent tiled toolbar; `HUDItemControls` box hit areas | Port (touch and Vita) |
| SnailsiOS | `e8fd390`, `c177a93` and the screen `.xdf` files | Touch and LD/LDW layouts for theme and stage selection; `UITheme.xdf`, `StageHUD.ss` and `button-icons.ss` differ | Import the layouts from `SnailsiOS/Snails/SnailsResourcesCustom` as presentation overrides |
| SnailsFree | tree `25a34f03` | A separate engine fork: hints system, `LiquidTap.SingleWay`, `FadeInOutBox.AutoFade`, the bubble sound stopped on remove, 36 extra stages | Merge the engine features (decision 7); the 36 stages become an optional theme pack, to be decided later |
| SnailsiOS MonoGame | `bb98e2b`, `4224907`, `fc6127a`, `028d8f0` | Game Center award callback and leaderboard; retina backbuffer fix | Design input for `services` (async achievement callback) and the iOS platform layer only |

Skipped: ads, iRate, Scoreoid/RemoteServices, the WP7/Xbox/Win8/PSMobile code paths, and the Mac trackpad toggle (`9cab556`, reverted in `3990d44`).

`SnailsXNA/Binaries` is the runnable reference build (prebuilt `.xnb`), useful alongside the reference harness.

## 3. Target architecture

```
snails/
  src/platform/      OS layer, C API (plat_*): window, GPU context, audio out, input, files, time, threads
    macos/           Cocoa + Metal + CoreAudio + GameController   (.m / .mm)
    vita/            vitasdk: SceGxm, SceAudio, SceCtrl, SceTouch
    linux/           X11 + EGL/GLX (dlopen) + GL 3.3, ALSA (dlopen), evdev gamepads  (Steam Deck)
    null/            headless: software renderer, no audio (tests, CI, golden images)
  src/brain/         BrainEngine port plus the XNA replacement ("xna-lite")
    core/            math (Vector2, Matrix, Rectangle, Color, MathHelper), containers, strings, alloc, log
    gfx/             SpriteBatch, Texture, RenderTarget, stencil mask, scissor, LineBatch, Camera2D, effects
    audio/           mixer (48 kHz float), voices, streaming music, SampleManager, MusicManager
    input/           device state, InputActions mapping, gestures, InputRecorder
    content/         pack reader, asset cache (Static/Temporary/UserDefined groups), async loading
    data/            record tree (DataFileRecord), JSON reader/writer (tools and desktop), settings with conditions
    ui/              UIControl tree, screens, ScreenNavigator, transitions
    ...              Effects, Collision, Quadtree, Localization, Achievements
  src/game/          SnailsEngine port (screens, stage, board, objects, tools, HUD, player, tutorials)
  src/services/      optional platform services behind one interface: Steam (dlopen steam_api), none
  tools/snailsc/     content compiler CLI (import-legacy, build, dump, verify)
  tools/editor/      Stage, Sprite and Font editors: a desktop app on src/brain with an immediate-mode UI
  assets/legacy/     original sources, unchanged (copied from SnailsGame, see 5.4)
  assets/src/        new text sources, generated once by `snailsc import-legacy`, then hand-edited
  tests/             unit tests, golden images, replays (tests/replays/legacy = original .sgd)
```

**Language:** C++17, restricted. The runtime uses no exceptions, no RTTI and no standard library containers; it has its own arena and pool allocators and its own small `Array<T>`, `Map<K,V>` and `String` types. The platform layer exposes a C ABI. The reasons:

- The C# is deeply object-oriented. There are about 48 `StageObject` subclasses, a `UIControl` tree, events and properties, and these map almost one-to-one onto C++ classes, which keeps the port mechanical and reviewable.
- vitasdk's GCC builds this subset without problems.

The build uses plain CMake, plus one shell script per platform for packaging (`.app` bundle, Vita `.vpk`, Steam depot).

**No dependencies, in practice:**

- Code links only against the OS SDK: Cocoa/Metal, vitasdk system modules, libc, and Linux system libraries loaded with `dlopen` (libX11, libGL/libEGL, libasound).
- No SDL, FNA, stb or Dear ImGui.
- The PNG decoder, inflate, QOA/QOI codecs, LZ compression, JSON parser and immediate-mode UI are written in-house. Each is small (200-1000 LOC).
- Steamworks is optional and loaded at runtime; the game runs without it.

### 3.1 Replacing XNA

| XNA / FNA | Native replacement |
|---|---|
| `Game`, `GameComponent`, `GameTime` | `brain::App` with fixed-tick `update(Tick)` and `draw(alpha)`; components become explicit members updated in a fixed order |
| `GraphicsDeviceManager`, back buffer, fullscreen toggle | `plat_window_*`, with a virtual resolution set by presentation mode (see 4) |
| `SpriteBatch` (Immediate and Deferred, about 15 Draw overloads, SpriteEffects flip) | `brain::SpriteBatch`: CPU-batched quads, one dynamic vertex buffer, flushed on a texture or state change. Keeps XNA semantics: premultiplied alpha, half-pixel offset, `origin`/`rotation`/`scale` order |
| `BlendState` AlphaBlend / Opaque | Two fixed pipeline states |
| `SamplerState` Clamp+Anisotropic / Wrap | Per-texture address mode and filter (linear; anisotropic is not needed for 2D) |
| `DepthStencilState` and `AlphaTestEffect` mask (`RenderMask`) | Stencil write pass with a discard-on-alpha shader, then a stencil-equal pass |
| `RasterizerState.ScissorTestEnable`, `ScissorRectangle` | `gfx::set_scissor` |
| `RenderTarget2D`, `SetRenderTarget` | `gfx::RenderTarget` (color, plus optional stencil) |
| `BasicEffect` (ortho projection), `LineBatch` | The built-in sprite and line shaders |
| `.fx` blur, gray blur, water | Hand-written per backend (MSL, GLSL 330/ES3, GXP); the software backend uses C++ |
| `SpriteFont` (debug, a few labels) | Pre-baked into `TextFont` bitmap atlases at build time (see 5.3) |
| `SoundEffect`, `SoundEffectInstance` (volume, pitch, pan, loop, Apply3D) | `audio::Voice` in the in-house mixer. Pitch is resampling in semitone-octave space, matching XNA's −1..1 = ±1 octave. Apply3D becomes simple 2D pan and attenuation |
| `Song`, `MediaPlayer` | `audio::Stream` (QOA streaming), with fades as in `MusicManager` |
| `Keyboard`, `Mouse`, `GamePad`, `TouchPanel` gestures | `plat_input_*` raw state, then `brain::input` gesture recognizer (Tap, DoubleTap, Hold, Drag, Pinch, Flick), then `InputActions` |
| `ContentManager.Load<T>`, custom `ContentTypeReader`s | `content::Cache::load<T>(AssetId)` from `.spk` packs (see 5.2) |
| `Vector2`, `Matrix`, `Rectangle`, `Color`, `MathHelper` | `brain::core` math. Float semantics are identical; Matrix is row-major with XNA multiplication order |
| `System.IO` saves | `plat_fs_user_dir()` with atomic writes (temporary file, then rename) |
| `Thread` (async screen loading) | `plat_thread_*`, one loader thread and a job queue |

GPU backends, in build order:

1. **Software** (reference). Needed for golden-image tests and headless CI.
2. **Metal** for macOS.
3. **OpenGL 3.3 / GLES 3** for Linux and Steam Deck; later also Windows, Android and iOS-GLES if needed.
4. **GXM** for Vita.

The backend interface is roughly: create texture, create render target, set state, draw indexed quads, set scissor, set stencil mode, and present. That makes each backend about 1-1.5k LOC.

## 4. Choosing the variant at runtime

Remove every platform `#if` from game code. At startup the platform layer reports **facts**, and `game-settings` conditions are evaluated against them, keeping the existing `<Condition>` mechanism.

| Fact | Source | Drives |
|---|---|---|
| `platform`: macos, vita, steamdeck, linux, windows, ios, android | build target, plus SteamOS/Deck detection (`SteamDeck=1` env or DMI) | platform-specific defaults only (storefront, quit button) |
| `display`: width, height, DPI, aspect | the window or screen | presentation mode and viewport |
| `presentation`: HD or LD | HD whenever possible (decision 3): LD only below 480 lines | picks the HD/LD overrides in screen and control data, `MaxZoomOut`, tools menu layout |
| `input`: keyboard_mouse, gamepad or touch, as a set plus the last used device | connected devices plus the last input event | cursor mode (Free or SnapToControl), button icons, `UseTouch`, hint text |

- **Aspect:** keep the 1280x720 virtual canvas.
  - Extend the view (decision 4). On 16:10 (Steam Deck 1280x800, Macs), 4:3 (iPad) and 21:9, the camera shows more of the stage and the HUD anchors to the edges. A per-stage `maxExtent` clamps it.
  - Menus use edge-anchored layout overrides, with pillarbox or letterbox only as a per-screen fallback.
  - The Vita (960x544) runs HD at a 0.75 scale with a slightly extended view.
- **Input modes switch live:** the last device used decides the prompts, as on Steam Deck.
  - Gamepad support existed in the original only for Xbox and PS Mobile (the `SnapToControl` cursor mode and button icons), so we reuse it and test it everywhere.
  - Vita uses the front touch screen plus the buttons; the rear touch pad can be added later for zoom.

## 5. Data formats for the new version

Principles:

- **Authoring is text.** Sources are UTF-8, diff-friendly and typed, and the editors write them.
- **Runtime is binary.** One pack container, little-endian (every target is little-endian: x86-64, arm64 and the Vita's Cortex-A9), versioned, read with no parsing.
- **Assets are named by path.** An asset ID is the FNV-1a 32-bit hash of the lowercased, `/`-separated content path, for example `images/stage-objects-2` (the same names the C# code uses today). The compiler fails on a hash collision.
- **Units are fixed and explicit.**
  - Time is an integer number of milliseconds. `"00:02:00"` becomes `120000`.
  - Positions are float32 pixels in the 1280x720 space.
  - Angles are degrees in source files and radians in the binary.
  - Color is `"#RRGGBBAA"` in source files and RGBA8 in the binary. Premultiplication is done for textures only.
- **Legacy stays readable.** `snailsc import-legacy` converts `assets/legacy` (XML) into `assets/src` (new formats) once. It is kept as a tool, so old custom stages and `PlayerProfile.bdf` saves can still be imported.

### 5.1 Source formats (`assets/src`)

All structured data moves from XML to **strict JSON (RFC 8259)**:

- It gives typed values and ends the `1,2` versus `1.2` and `"{R:.. G:..}"` string parsing.
- Every editor and diff tool handles it.
- The parser is about 600 LOC.
- Comments go in `"_note"` keys.

| Content | Legacy (XML) | New source | Notes |
|---|---|---|---|
| Images | `images/**/*.png` | `images/**/*.png` (unchanged) | PNG stays the artist format. The in-house decoder handles 8-bit palette and RGBA, which covers all 38 atlases |
| Sound effects, music | `sfx/**/*.mp3`, `musics/*.mp3` (plus ogg copies) | `sfx/**/*.wav`, `musics/*.wav` (PCM16, original rate and channels) | One-time conversion from the 2012 mp3 originals (`tools/scripts/import_audio.sh`, the only step that uses an external tool, ffmpeg). `sfx/caption-show.mp3` is truncated and is recovered from the original build's `.xnb` instead. The `SnailsRes/Sound` WAVs are earlier drafts (different lengths), not masters. Per-sound defaults (volume, loop, min retrigger interval) will go in `audio/sounds.json` |
| Shaders | `effects/*.fx` (HLSL ps_2_0) | `shaders/<name>.{metal,glsl,gxp-src}` | Three effects plus the built-in sprite, line and alpha-test shaders |
| Sprite sets | `spriteset/*.ss` (Sprite Animation Studio XML) | `sprites/*.sprites.json` | `{ "image": "images/acid", "sprites": [ { "id", "fps", "offset": [x,y], "frames": [ { "rect": [l,t,w,h], "ms", "offset", "rotation", "pivot" } ], "collision": [ { "type": "box", "rect": [...] } ] } ] }` |
| Sprite studio projects | `*.saSol` | `sprites/*.project.json` | Editor-only: tile testers, grids, source-frame lists. Not packed |
| Bitmap fonts | `fonts/*.fnt` (plus `*.fntProj`, UTF-16) | `fonts/*.font.json` | `{ "image", "lineHeight", "spaceWidth", "betweenChars", "glyphs": { "A": { "rect": [...], "spacing", "after" } } }`. The project and export files are merged into one |
| TTF sprite fonts | `*.spritefont` (Verdana, Arial, Tw Cen MT, Andy, Lucida Console) | `fonts/*.font.json` plus a PNG atlas | Same fonts (decision 2). They are baked **once** from the compiled `.xnb` SpriteFonts (glyph texture and metrics), so they are pixel-identical. The TTFs are not shipped |
| Settings | `game-settings.xdf` | `config/settings.json` | `{ "ScreenWidth": { "value": 1280, "when": [ { "platform": "vita", "value": 960 } ] } }`. Conditions use the facts in section 4 |
| Levels index | `stages/levels.xdf` | `stages/levels.json` | Themes, music and ambience, and stage order. `goldMedalScore` and the copied stage fields are **computed by `snailsc`** (this replaces LevelsUpdater) and are no longer stored twice |
| Stages | `stages/ThemeX/ThemeX_NN.xdf`, `Custom/*.customStage` | `stages/<theme>/<id>.stage.json` | See the example below. The board is a 2D array of tile indices per layer, not a list of `<Tile boardX boardY>` entries |
| Stage catalogue | `stages/stagedata.sd` | `stages/catalogue.json` | Tiles (path edges, breakable), objects, props, signs, tools, lights, fragments, pipes |
| UI screens and controls | `screens/*.xdf`, `screens/controls/*.xdf` | `ui/*.screen.json`, `ui/controls/*.json` | Keep the 10000x10000 point space and `"presentation": { "HD": {...}, "LD": {...} }` overrides |
| Screen flow | `screens/ScreensData.scrConfig` | `ui/flow.json` | Screen groups and their order |
| Localization | `localization/language_xx.xdf` (`\|` means a line break) | `loc/<lang>.json`: `{ "BTN_START": "Start" }` | `\n` for line breaks. `snailsc loc export/import` writes a TSV for translators. Tutorial and achievement text moves out of those files into `loc/` keys |
| Tutorials | `tutorials/tutorial.tut` | `tutorials/topics.json` | Topic metadata; text by `loc` key, inline markup `[enph]...[unenph]` kept |
| Achievements | `achievements.xdf` | `config/achievements.json` | Includes a Steam API name per achievement |

Stage example (from `ThemeA_01`):

```json
{
  "format": "snails.stage/1",
  "id": "ThemeA_01",
  "key": "2575b898-892a-4c50-9e2f-15df6149e8f8",
  "theme": "ThemeA",
  "goal": "SnailDelivery",
  "snailsToSave": 3, "snailsToRelease": 3,
  "targetTimeMs": 120000,
  "medals": {
    "gold":   { "snails": 3, "coins": [0, 0, 0], "timeMs": 30000 },
    "silver": { "snails": 3, "coins": [0, 0, 0], "timeMs": 35000 },
    "bronze": { "snails": 3, "coins": [0, 0, 0], "timeMs": 55000 }
  },
  "lighting": { "enabled": false, "color": "#000000FF", "shadows": false },
  "camera": { "startCell": [8, 5] },
  "backLayers": { "offset": [0, 0], "ids": ["GARDEN_MONTAINS", "CLOUDS_1", "CLOUDS_2", "CLOUDS_3", "GARDEN_FAR_TREES", "GARDEN_NEAR_TREES"] },
  "tutorialTopics": [101, 121, 122],
  "tools": [ { "id": "TOOL_BOX", "quantity": 10, "shortcut": "ToolBox" } ],
  "board": {
    "columns": 19, "rows": 12, "cell": [60, 60],
    "palette": ["", "TILE_001", "TILE_002"],
    "tiles": [[0, 0, 0, "..."], "..."]
  },
  "objects": [
    { "uid": "StageEntrance_01", "type": "STAGE_ENTRANCE", "pos": [180, 300], "link": "SnailCounter_02",
      "props": { "snails": 3, "intervalMs": 2000, "initialDelayMs": 0, "direction": "Clockwise" } },
    { "uid": "StageProp_01", "type": "STAGE_PROP", "pos": [341, 327], "flipX": true, "props": { "propId": "ROCK1" } }
  ]
}
```

`buildNr`, `desc`, `availableInDemo` and `isCustomStage` move to `levels.json` or are dropped. The numeric `type` is redundant with `id` and is dropped.

### 5.2 Runtime formats (built by `snailsc`, never edited)

**Pack container `.spk`.** One pack per load group, matching the C# `ResourceManager` groups: `core.spk` (UI, fonts, common sprites, settings, loc), `themeA.spk` through `themeD.spk`, and `music.spk` (streamed).

```
Header (32 B):  magic "SNPK" | u16 version | u16 flags | u32 entryCount | u32 tocOffset
                | u32 stringsOffset | u32 contentHash (CRC32 of all sources) | u32 reserved[2]
TOC entry (24 B, sorted by id for binary search):
                u32 id | u32 type (FourCC) | u32 offset | u32 size | u32 rawSize | u16 codec | u16 flags
Payloads:       16-byte aligned. codec 0 = stored, 1 = LZ (in-house LZ4-block-compatible encoder and decoder)
```

- **Loading:** packs are memory-mapped (or read whole on Vita) and kept resident while their group is loaded.
- **Overrides:** a loose-file override directory (`user/mods/` on desktop) takes precedence over packs. This supports custom stages and modding.

**Asset payloads (FourCC type):**

| Type | Layout | Notes |
|---|---|---|
| `TEX1` | `u16 w, h; u8 format; u8 addressMode; u8 filter; u8 pad; pixels` | `format` 0 = RGBA8 **premultiplied** at build time, matching the XNA TextureProcessor default the blending depends on. Formats reserved for later: BC3 (desktop and Vita DXT5), ASTC/ETC2 (mobile). LZ-compressed in the pack. Largest atlas is 1024x1024 = 4 MB raw |
| `SND1` | `u32 rate; u8 channels; u8 flags(loop); u8 codec; u8 pad; u32 frames; data` | Sound effects are **PCM16** (codec 0), like the original XNA build. QOA smeared short transients audibly (a third of the effects measured under 25 dB SNR), and all 101 effects are only 19.8 MB as PCM |
| `MUS1` | the same, codec 1 = QOA | Music is QOA ("Quite OK Audio", about 3.2 bits/sample, in-house codec checked bit-exact against ffmpeg's decoder), decoded while playing. 7.8 MB for all 5 tracks, 30 dB or better |
| `FNT1` | glyph table (`u32 codepoint -> rect, spacing, after`), line metrics, texture id | Covers the TextFont and the pre-baked sprite fonts |
| `SPR1` | sprite table → frame arrays (`rect, ms, offset, rotation, pivot`), collision zones, texture id | |
| `REC1` | generic typed record tree (see below) | Stages, catalogue, settings, UI, flow, tutorials, achievements, levels |
| `LOC1` | `u32 count; (u32 keyHash, u32 strOffset)[] sorted; UTF-8 string blob` | One per language; the language is picked at runtime |
| `SHD1` | per-backend blob table: `{ u8 backend; u32 offset; u32 size }[]` | MSL source or metallib, GLSL source, CG source for Vita (compiled at runtime by `libshacccg`, then cached) |

**`REC1`, the record tree.** It replaces `BinaryDataFile` while keeping the same model, so the C# `FromDataFileRecord` and `ToDataFileRecord` code ports one-to-one.

```
Record: u32 nameStr | u16 fieldCount | u16 childCount | u32 firstField | u32 firstChild
Field:  u32 nameStr | u8 type | u8 pad[3] | u64 value   (or offset into the blob for strings and arrays)
types:  bool, i32, i64, f32, f64, str, color(RGBA8), vec2(f32 x2), rect(i32 x4), time_ms(i32), id(u32 hash), array
```

- All records and fields sit in flat arrays, with names in the pack string table, so a load is a pointer fix-up.
- Values are already typed at build time, so no runtime string parsing.
- Once the port is stable, hot types (stages, catalogue) can get dedicated structs (`STG1`) without changing the source format.

**Save data `profile.sav`** (`plat_fs_user_dir()/profile.sav`):

```
"SNSV" | u16 version | u16 flags | u32 payloadSize | u32 crc32 | REC1 payload
```

- Written atomically, with one backup kept (`profile.sav.bak`).
- Unknown fields are kept on rewrite, for forward compatibility.
- On first run, imports `PlayerProfile.bdf` (or `.xdf`) from the legacy locations, including the macOS `~/Library/Application Support/2BrainsGames/...` and Steam Cloud paths, so existing players keep their progress.
- Steam Cloud syncs the single `profile.sav` file.

**Replays `.srp`:**

```
"SNRP" | u16 version | u32 contentHash | stage key (16 B GUID) | u32 rngSeed | u16 tickHz
| u32 tickCount | RLE stream of (u32 runLength, u64 actions, f32 cursorX, f32 cursorY)
```

- Exact playback requires the deterministic simulation (section 6).
- `snailsc import-sgd` converts the 35 legacy `.sgd` solutions to approximate `.srp` files; they are used as smoke tests (the level is completed with the same medal).

**Custom stages written by users** are saved as `.stage.json` and compiled in memory at load. JSON is read only on desktop, by the editor and custom-stage loading; console builds read only packs.

### 5.3 The `snailsc` content compiler

```
snailsc import-legacy assets/legacy assets/src      # once; XML -> JSON, .fnt+.fntProj merge, sprite font bake
snailsc build assets/src build/content [--target vita|desktop]   # -> *.spk; incremental by source hash
snailsc dump build/content/core.spk [id|path]       # human-readable view of any asset (replaces DataFilesEditor)
snailsc verify assets/src                           # schema checks, missing refs, hash collisions, medal math
snailsc loc export|import                           # TSV round-trip for translators
snailsc import-sgd tests/replays/legacy/*.sgd       # legacy solutions -> .srp
```

`build` is a pure function of `assets/src`, so the same inputs give byte-identical packs. Build targets differ only in texture codec and shader blobs, not in content or layout.

### 5.4 What is copied already

`assets/legacy/` contains the original sources from `SnailsGame/Snails/SnailsResources`, `SnailsResourcesCustom` and `SnailsResourcesDebug`, merged into one tree with the same content paths the game uses (16 MB):

- **Images and shaders:** 38 PNG and 3 `.fx`.
- **Audio:** 106 mp3. The ogg copies were left out; they were converted from these mp3s in 2021.
- **XML data:**
  - 113 `.xdf`
  - 80 `.ss`
  - 51 `.customStage`
  - 12 `.fnt` and 13 `.fntProj`
  - 11 `.spritefont`
  - 8 `.saSol`
  - `stagedata.sd`, `tutorial.tut`, `ScreensData.scrConfig`

Also copied:

- `assets/legacy-editor/StageEditor.Settings.xml`: the stage editor toolbox definitions.
- `tests/replays/legacy/`: the 35 `.sgd` solutions.

Not copied:

- the `.xnb` builds
- `.wma`/`.m4a` music variants
- `SnailsFree` content (12 stages per theme, hint data)
- `SnailsRes` masters: PSD/AI art, TTF fonts and the WAV sound masters (the WAV import step reads these from `../SnailsRes` directly)

Game assets are not GPL. Keep `assets/` out of any public remote; the plan is a separate private asset repo or a git submodule.

## 6. Timing and determinism

- **Fixed simulation tick at 120 Hz** (8.333 ms). Rendering interpolates. Vita renders at 60 or 30 fps with 2 or 4 ticks per frame.
- 120 Hz keeps per-step behavior close to the original at ~60-144 fps, which matters for the frame-callback catch-up loop in `Object2D` and for gravity integration.
- **Fast-forward** runs 4 ticks per tick instead of one 4x-dt step. This is a small, intended behavior change.
- **Two RNG streams:** a gameplay `Random` seeded per stage attempt (deaths, projection angles, explosions) and a cosmetic stream (bubbles, flames, ambience) that does not affect the simulation.
- Gameplay uses float32, with the same operation order as the C# where practical. The goal is replay determinism inside the new engine, not bit-exactness with the C# build.

## 7. Tools and editors

All tools are one desktop app, `snails-editor` (macOS and Linux, later Windows). It runs the real engine plus an in-house immediate-mode UI (panels, lists, property grid, tree, text field, file dialogs through `plat_fs`).

| Tool | Port | Notes |
|---|---|---|
| Stage Editor | **Essential, ported first among the tools.** Board view (tiles, objects, links, camera frame), toolbox from `legacy-editor/StageEditor.Settings.xml`, property panels for about 48 object types, layers, medal criteria, play-test in place (Play/Stop swaps in a `GameplayScreen`), solution record and playback | Replaces the F11 WinForms dialog and its GDI+ board. Writes `.stage.json`. Adds the SnailsFree hints editing (`DrawHints`, `HintManager`) |
| Sprite Animation Studio | Frame list, timeline playback, pivots, collision zones, sprite sheet packing from frame files, tile tester | Writes `.sprites.json` and `.project.json`. Packing writes PNG (in-house encoder) |
| Font editor | Glyph grid over the atlas PNG, per-glyph rect and spacing, live preview text | Writes `.font.json` |
| LevelsUpdater | **Removed:** its fields are computed by `snailsc build` | |
| DataFilesEditor | **Removed:** sources are text, and `snailsc dump` shows binary | |
| TestResolution, TestSpriteBatchEffect | **Removed:** replaced by golden-image tests and a `--res WxH` command-line option | |

Hot reload: the editor and debug builds watch `assets/src` and rebuild changed assets in-process.

## 8. Verification

- **Reference harness from the original.** Patch a branch of `SnailsGame` (the FNA build runs on macOS) to:
  - run a fixed timestep with a seeded RNG
  - dump per-tick state traces (snail positions and states, score, timers) and screenshots on command
- **Trace parity:** run each stage with the same input script in both builds and compare the traces within tolerance. This is the main check that the gameplay port is correct.
- **Pixel parity:** compare screenshots of every screen (HD and LD, each aspect) between the C# reference and the new software renderer. Then compare each GPU backend against the software renderer.
- **Content:**
  - `snailsc verify` in CI
  - round-trip tests: XML → JSON → REC1 → JSON must equal the original data model
  - `.bdf` save import tests
- **Smoke tests:** all 35 legacy solutions must complete their stage with the recorded medal.
- **Platform tests:**
  - Vita: memory budget (512 MB RAM, 128 MB CDRAM) and 60 fps
  - Steam Deck: Steam Input default layout, 16:10, suspend and resume

## 9. Phases

| # | Phase | Delivers | Exit criteria |
|---|---|---|---|
| 0 | Groundwork | Repo skeleton, CMake, CI (macOS, Linux, vitasdk), reference harness in the C# build, asset copy (done) | C# reference produces traces and screenshots |
| 1 | Data | JSON parser, record tree, `snailsc import-legacy`, `build`, `dump`, `verify`; PNG decode, WAV import, QOA, LZ; pack format | All of `assets/legacy` imports and builds; round-trip tests pass |
| 2 | Engine core (xna-lite) | Platform layer for macOS and null; math; SpriteBatch; software and Metal backends; textures; RTs; stencil; scissor; audio mixer and CoreAudio; input; content cache | Sprite and font test scenes match the reference pixel for pixel |
| 3 | BrainEngine port | UI, screens and navigator, transitions, effects, collision, quadtree, localization, achievements, settings conditions, save system | Main menu, options and theme selection run on macOS and match screenshots |
| 4 | Game port | Stage, board, paths, 48 object types, tools, HUD, lighting, tutorials, scoring, replays | All 84 stages play; traces match the reference; legacy solutions pass |
| 5 | Steam Deck / Linux | X11/GL backend, ALSA, evdev gamepad, live input switching, gamepad UI, 16:10 layout, Steam services (achievements, cloud) | Playable on a Deck with Steam Input; Steam features work through dlopen |
| 6 | PS Vita | GXM backend and shaders, SceAudio, SceCtrl and touch, memory budget, HD at 0.75 scale, `libshacccg` boot check, `.vpk` | 60 fps in all themes on hardware; under the memory budget |
| 7 | Editors | `snails-editor` with the Stage, Sprite and Font editors, hot reload | Designer can author a new stage end to end and play it |
| 8 | Remaining platforms | Windows (D3D11 or GL), iOS (Metal, touch), Android (GLES, touch), others as needed | Per-platform store builds |

Phases 2-4 are on the critical path. Phase 1 can run alongside phase 2. Phase 7 can start once phase 4 is underway, since it depends on the game's stage code.

## 10. Decisions (resolved 2026-11-28)

| # | Topic | Decision | Consequences |
|---|---|---|---|
| 1 | PS Vita toolchain | **vitasdk (homebrew) with `libshacccg`** | Vita shaders ship as CG source inside `SHD1` and are compiled at first run with `SceShaccCg`; the compiled GXP is cached in `ux0:data/snails/shaders/`. Players must have `libshacccg.suprx` installed, as for vitaGL games; the game checks at boot and shows a clear message if it is missing. Packaging is a `.vpk` |
| 2 | Sprite fonts | **Keep the same fonts** | `import-legacy` bakes the 11 `.spritefont` files into bitmap atlases plus `.font.json` once. The glyph textures and metrics come from the compiled `.xnb` SpriteFonts in `SnailsXNA/Binaries/Content`, so the look is pixel-identical. This needs a one-time XNB/LZX reader in `snailsc` only. The TTFs are never shipped or needed by the build. Debug-only fonts are baked too, but packed only in debug builds |
| 3 | Presentation mode | **HD whenever possible** | Use HD (1280x720 virtual) on every target, the Vita included (0.75 scale). LD is a fallback only for displays below 480 lines, or where the HD layout fails a readability check. LD and LDW layouts are still imported (section 2) but are not the default anywhere in the first wave. Vita performance work (tile culling, atlas memory) assumes HD |
| 4 | Aspect ratio | **Extend the view** | Gameplay shows more of the stage on wider and taller screens, and the HUD anchors to the screen edges. Where a stage is smaller than the view, the area outside the board is filled with the theme's back layers, and per-stage `"view": { "maxExtent": [w,h] }` in `stage.json` clamps it. Menus get edge-anchored layout through the presentation overrides, with pillarbox or letterbox only as a per-screen fallback. The camera clamp (`InGameCamera`, `MaxZoomOut`) changes from fixed 16:9 to viewport-relative |
| 5 | Fixed timestep | **Accepted**: 120 Hz fixed tick, fast-forward as 4 ticks per tick | Trace parity measures the drift. Medal times are retuned in data if a stage drifts |
| 6 | Audio masters | **Accepted, revised during phase 1**: mp3 → WAV masters. Music becomes QOA; sound effects stay PCM16 | The `SnailsRes` WAVs turned out to be earlier drafts (5 of 12 names match, with different lengths), so the 2012 mp3 files are the masters. QOA was too noisy on short effects, so effects are stored as PCM (19.8 MB in total) |
| 7 | SnailsFree | **Accepted**: merge the engine features (hints, `LiquidTap.SingleWay`, `FadeInOutBox.AutoFade`, bubble-sound fix). Keep the 36 Free stages as an optional theme pack and decide on that content later | The hints system becomes part of `stage.json` and the Stage Editor |
| 8 | Asset baseline | **Accepted**: `import-legacy` takes the Steam `achievements.xdf` and tips and the iOS layouts from their repos | |
| 9 | Steam app | **Accepted**: update app 353260 in place, with save import for existing players | |

### Remaining risks

- **`libshacccg` is a user-installed dependency on Vita.** Mitigation: the boot check, and a shader set kept to about 6 small programs, so a fallback of precompiled GXP blobs remains possible later.
- **Extending the view can reveal unfinished stage edges.** Mitigation: a screenshot sweep of all 84 stages at 16:10, 4:3 and 21:9 in the software renderer, with `maxExtent` set per stage where needed.
- **HD on the Vita means text drawn at 0.75 scale.** Check the smallest fonts (`main-font-small`, tutorial) on hardware early, in phase 6.
