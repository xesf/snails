# Building

Requirements: CMake 3.20 or later, a C++17 compiler (Apple clang, GCC or Clang), and Ninja (optional).

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Layout

| Path | What |
|---|---|
| `src/brain/core` | Types, `Array`, `String`, hashing, XNA-compatible math, file helpers |
| `src/brain/data` | XML reader, JSON reader and writer, record tree (port of `DataFileRecord`), legacy `.bdf` reader and writer |
| `src/brain/codec` | CRC-32, LZ4 block format, DEFLATE/zlib decoder, PNG decoder |
| `src/brain/content` | Runtime formats: `.spk` packs, `REC1` records, `TEX1` textures (see `content/formats.h`) |
| `tools/snailsc` | Content compiler |
| `tests` | Unit tests (`snails_tests [filter]`) and the legacy import test |

Runtime code (`src/`) builds with `-fno-exceptions -fno-rtti` and uses no standard library containers (docs/PLAN.md section 3).

## Importing the legacy content

```sh
build/tools/snailsc/snailsc import-legacy assets/legacy assets/src
```

This converts every legacy XML data file (`.xdf`, `.ss`, `.sd`, `.fnt`, `.fntProj`, `.tut`, `.scrConfig`, `.saSol`, `.customStage`) into record JSON next to its original path, for example `stages/ThemeA/ThemeA_01.xdf.json`.

Value types come from `tools/snailsc/legacy_schema.inc`. It lists the type each field name is read as in the C# code (`GetFieldValue<T>("name")`). A value is converted only when every read the game makes returns the same result. Every file is then read back and compared. To regenerate the table from the original sources:

```sh
tools/scripts/gen_legacy_schema.sh ../SnailsGame/Snails > tools/snailsc/legacy_schema.inc
```

Images (`.png`) and shaders (`.fx`) are copied unchanged. See docs/ASSETS.md for which original repository each asset comes from.

The XNA sprite fonts exist only compiled. They are baked once into a PNG atlas and a `SpriteFont` record each:

```sh
build/tools/snailsc/snailsc import-fonts ../SnailsGame/Snails/Snails/Content/fonts assets/src
```

Audio is converted once to WAV masters, using ffmpeg. This is the only external tool in the pipeline, and the build itself never runs it:

```sh
tools/scripts/import_audio.sh assets/legacy assets/src ../SnailsGame/Snails/Snails/Content build/tools/snailsc/snailsc
```

The script recovers files that ffmpeg cannot decode from the original build's compiled `.xnb` (`snailsc xnb-sound`).

## Building the packs

```sh
build/tools/snailsc/snailsc build assets/src build/content
```

This writes one pack per load group: `core.spk`, `themeA.spk` to `themeD.spk` and `custom.spk`. Record JSON becomes `REC1`, and PNG becomes `TEX1` (RGBA8 with premultiplied alpha). Sound effects become `SND1` (PCM16), and music becomes `MUS1` (QOA). Payloads are LZ4-compressed. Every record is decoded again and compared, and every pack entry is decompressed once before the build reports success. Editor-only sources (`.fntProj`, `.saSol`) are not packed.

Other commands:

```sh
snailsc convert in.xdf|in.bdf|in.json out.json|out.bdf   # for example, inspect or edit a legacy save
snailsc dump file                                         # print any data file as record JSON
snailsc dump pack.spk [asset/path]                        # list a pack, or print one asset
snailsc dump image.png                                    # size and CRC-32 of the decoded pixels
snailsc qoa in.wav out.qoa|out.wav                        # QOA encode (or encode+decode) for listening tests
snailsc xnb-sound in.xnb out.wav                          # PCM from a compiled XNA SoundEffect
snailsc xnb-compare tex.xnb source.png                    # compiled texture vs premultiplied PNG
```

The game assets (`assets/legacy`, `assets/src`, `tests/data/legacy`, `tests/replays/legacy`) are not GPL. They are ignored by git in this repository and belong in the private asset repository.
