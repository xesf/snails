# Asset provenance

The compiled packs and the Vita art that the game and the releases use are committed in `content/`. They are binary and are the form the game ships in; the sources below are not in the repository. `make dist-content` rebuilds `content/` from a checkout that has them.

The asset files are private (not GPL) and are not in this repository. This page records where each part of `assets/legacy` comes from, so the asset repository can be rebuilt from the original repositories.

| Content | Source | Why |
|---|---|---|
| Data files (`.xdf`, `.ss`, `.sd`, `.fnt`, `.tut`, `.scrConfig`, `.customStage`, editor projects) | `SnailsGame` branch `next`, `Snails/SnailsResourcesCustom` and `Snails/SnailsResourcesDebug` | Newest code baseline (docs/PLAN.md section 2) |
| `localization/language_*.xdf`, `achievements.xdf` | `SnailsSteam/SnailsResourcesCustom` | Steam loading tips (MSG_HINT1-10) and the achievement list the Steam app uses (decision 8) |
| Images (`images/**/*.png`) | `SnailsSteam/SnailsResources/images` | These are the exact sources of the shipped textures. All 37 shipped `.xnb` textures match them pixel for pixel after premultiplying (`snailsc xnb-compare`). In `next`, 7 PNGs were converted to 8-bit palette for iOS or edited later (`4e84cb5b`, March 2014), so they are lower quality than what shipped |
| Shaders (`effects/*.fx`) | `SnailsGame` branch `next`, `Snails/SnailsResources/effects` | |
| Audio (`sfx`, `musics`) | `SnailsGame` branch `next` mp3 files, the 2012 originals | The only masters. The `SnailsRes/Sound` WAVs are earlier drafts. `sfx/caption-show.mp3` is truncated and is recovered from `Snails/Snails/Content/sfx/caption-show.xnb` |
| Sprite fonts | Compiled `Snails/Snails/Content/fonts/*.xnb` of `SnailsGame` | Baked once into bitmap atlases (decision 2); the TTFs are not used |

Not yet imported: the iOS LD/LDW layouts (`SnailsiOS/Snails/SnailsResourcesCustom`) and the SnailsFree stages and hints (decision 7).

`snails-free-ad.png` is the only image with no exact source (54 channels differ from the shipped texture). It is only used to advertise the paid game inside the free version.
