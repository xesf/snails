# Porting guide (C# to C++)

How BrainEngine and SnailsEngine code is ported. The goal is the same behaviour as the shipped game, so the port is a translation, not a redesign.

## Rules

1. **Keep the behaviour, including the bugs.** When the original does something odd that can change what the game does, port it as is and mark it with `// As in the original: ...`. Examples so far: `OOBoundingBox.TransformInPlace(rotation, position)` translates twice; `Sprite.FlipCollisionBox` mirrors around the box's own width.
2. **Keep the structure.** One C++ class per C# class, the same names in `snake_case` for functions and fields, and the same method order. Someone holding the C# file should find the matching code at once. Put the C# file name in the header comment.
3. **Keep the numbers.** Use `f32` where C# uses `float` and `f64` where it uses `double`. Keep integer division and casts, such as `(int)position.X`, and the operation order. Do not "fix" rounding.
4. **Translate exceptions.** The runtime has no exceptions. Where the original throws:
   - for bad data or a missing asset, log with `BRAIN_LOG_ERROR` and return null or a default;
   - for a programming error, use `BRAIN_ASSERT`.
   Callers check the result.
5. **Use no STL in runtime code.** Use `Array`, `String`/`StrView`, `StrMap`/`U32Map` and `DotNetRandom`. `<atomic>` and `<math.h>` are fine.

## Type and API mapping

| C# / XNA | C++ |
|---|---|
| `float`, `double`, `int`, `long`, `bool` | `f32`, `f64`, `i32`, `i64`, `bool` |
| `string` | `String` (owning) or `StrView` (parameter) |
| `List<T>`, `T[]` | `Array<T>` |
| `Dictionary<string, T>` | `StrMap<T>` |
| `Vector2`, `Rectangle`, `Color`, `Matrix`, `MathHelper` | `Vector2`, `Rectangle`, `Color`, `Matrix`, `math_helper::` (`core/math.h`) |
| `System.Random` (`BrainGame.Rand`) | `DotNetRandom`: same sequence for the same seed |
| `DataFileRecord` (`GetFieldValue<T>`, `SelectRecords`) | `Record` (`get_int` / `get_float` / ..., `select`, `child`) |
| `IDataFileSerializable.InitFromDataFileRecord` | `init_from_record(const Record&)` |
| `SpriteBatch`, `SpriteEffects` | `SpriteBatch`, `SPRITE_FLIP_H` / `SPRITE_FLIP_V` |
| `Texture2D` | `TextureId` (owned by the `GfxDevice`) |
| `ResourceManager.GetSprite*` / `Load<T>` | `ResourceManager` (`sprite`, `sprite_set`, `text_font`, `sprite_font`, `record`, `sound`, `music`) |
| `SoundEffectInstance`, `MediaPlayer` | `Mixer` voices and music |
| `TimeSpan` | `i64` milliseconds (`get_time_ms`), or ticks where precision matters |
| `#if DEBUG` code | Keep it behind `#ifndef NDEBUG` when it is useful (debug drawing); drop it otherwise |
| Platform `#if` (`WP7`, `XBOX`, `IOS`, ...) | Drop it; runtime facts replace it (docs/PLAN.md section 4) |

## Layout

- `src/brain/<subsystem>/`: BrainEngine (`collision`, `resources`, `graphics`, `effects`, `ui`, `input`, `audio`, ...).
- `src/game/<subsystem>/`: SnailsEngine.
- Each ported subsystem gets tests in `tests/`: behaviour checks taken from the C# code, plus a content test that loads the real packs when they are built.

## Status

| BrainEngine | State |
|---|---|
| Data/DataFiles | done (`data/record*`) |
| Collision, Mathematics, System.Random | done |
| Resources: SpriteSet, Sprite, Frame, TextFont, ResourceManager | done (Sample and Music wait for the audio managers) |
| Graphics: SpriteBatch, SpriteFont, effects, render targets, stencil | done (`gfx/`) |
| Graphics: Object2D, SpriteAnimation, SpriteAnimationQueue(Item) | done |
| Effects: all transform effects, TransformBlender, ExplosionEffect | done |
| Graphics: Camera2D, BackgroundLayer, RenderMask, LineBatch | done |
| SpacePartitioning (Quadtree) | done |
| Localization (LanguageManager, with the per-input-device text variants) | done |
| Input: InputBase, Mouse/Keyboard/GamePad/Touch devices, InputRecorder, ControllerRumble | done (touch gestures are recognised by the port; XNA's TouchPanel did it before) |
| Audio: Sample, Music, SampleManager (retrigger limit, 3D attenuation and pan), MusicManager (fades) | done |
| BrainSettings (conditions per platform, presentation, touch; platform name from runtime facts) | done |
| Player: BrainAchievement, AchievementsManager | done |
| UI core: UIControl, ControlCollection, UITimer, Screen, UIScreen, ScreenNavigator, ScreensData, ScreenGlobalCache, Cursor/SoftwareCursor, Fade/Grayout/Blur transitions | done |
| UI controls: Button, Image, Label, Menu, MenuItem(Collection), Slider, ScrollablePanel, TextFontLabel(Input), SpriteFontLabel, TextBox, Mask, Panel (`ui/controls.*`) | done (the slider's focus loop, a stack overflow in the original, stops after one round) |
| BrainGame (fixed-tick loop, services wiring, viewport and projection from SnailsGame) | done (`brain_game.*`) |


| SnailsEngine | State |
|---|---|
| Consts, Enums, ScreenTypes, GameSettings, Formater | done |
| Levels catalogue (LevelStage, ThemeSettings) and stage loading | done |
| Player: PlayerProfile, PlayerStats, PlayerStageStats, PlayersProfileManager | done, with the `profile.sav` format and legacy `.bdf`/`.xdf` import |
| Achievements (the game's checks), with the Steam ids and `achievements.xdf` | done; the platform service (Steam) plugs in through `GamerServices` |
| SnailsGame | boot, screen factory, cursors, footer messages |
| Screens: Startup, BrainsLogo, MainMenu, Options (sound and language menus), ThemeSelection (HD), Quit | done |
| Screens: Credits, Awards, HowToPlay, ThemeUnlocked | done |
| Tutorial: topics, the tutorial code parser, TutorialSign, start-up topics | done; the in-stage topic balloon had no caller left in the original |
| Screens: PlayerStats (a debug button), DebugOptions (F9), XBoxControllerHelp, LD theme selection | to do, optional |
| Screens not used by this version: AutoSave and Overscan (Xbox), Purchase and Rate (app stores), Leaderboards, Login, MessageBox and RemoteAPICall (online services that no longer exist), Recipe and HintWarning (SnailsFree) | not ported |
| Common controls used by those screens (caption, board, button, menus, sliders, intro picture, stage and theme controls, medals) | done |
| Transitions: ScreenTransitions, LeafTransition, the pause grayout | done; the shader blur variant is not ported |
| Stages: Board, paths, Stage, StageData, camera, layers, stats, HUD, cursor, tools menu, gameplay input, LightManager | done, with StageSound and GameplayRecorder (`snails --replay`). HUDMinimap is not ported: `MinimapVisible` is false on every platform. SpotlightLightSource is not ported (LightSource.Create never builds one) |
| StageObjects: MovingObject, Snail, SnailKing, EvilSnail, entrance, exit, counter, prop, slime, apple, vitamin, box, copper | done |
| StageObjects: explosions, dynamite, dynamite boxes (triggered, counted, directional), salt, trampoline, pickables, stage props | done |
| StageObjects: switches (trigger, sacrifice, laser), fire, spikes, pop-up and fade boxes, information sign, C4 | done |
| StageObjects: liquids (water, acid, lava), pipes, pumps, taps, bubbles, floating shells | done |
| StageObjects: laser cannons (fixed, controllable), beams, mirrors, rotation controller | done |
| StageObjects: lamps, street lamps, candle holders (Lamp, FlameLight) | done |
| StageObjects: teleports and Crystal | not ported: no stage uses them |
| Tools: ToolObject, ToolCrate, salt, dynamite, trampoline, vitamin, apple | done |
| In-game screens: StageStart, Gameplay, InGameOptions, StageCompleted, MissionFailed | done, with the loading tip. Not ported: StageStart's briefing board (every caller turns it off), the Xbox controller help, the rate dialog and the paid-version advert |

## Patterns for C# features

| C# | C++ |
|---|---|
| Objects shared by several owners (effects in blenders, animations in queues) | `RefCounted` plus `Ref<T>` / `make_ref<T>()` (`core/ref.h`) |
| `delegate` field (`OnEnd = this.Method`) | `Delegate<R(Args...)>::bind<T, &T::method>(obj)` (`core/delegate.h`) |
| `event` (`+=`, `-=`) | `Event<Args...>` (`add`, `remove`, call) |
| `new` property hiding a base field (`new bool Enabled`) | a `set_x()` method on the derived class; callers that hold the base type set the field directly, as C# did |
| `GetType() == typeof(X)` | a virtual `type()` returning an enum |
| `TimeSpan` from `GameTime` | `TimeSpan` in ticks (`core/game_time.h`). `total_ms()` is `TotalMilliseconds`; `milliseconds()` is `Milliseconds`, the integer component that several effects use |
| `BrainGame.Rand`, `BrainGame.Settings` | `services().rand`, `services().settings` (`game_services.h`) |
| Base constructor calling a virtual `Reset()` | C# dispatches to the derived override and C++ does not. Check that the derived constructor ends in the same state. Where it does not (UITextFontLabel autosizing in the UILabel constructor), the derived constructor repeats the call |
