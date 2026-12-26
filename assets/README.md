# Custom sprites (TH_ns_assets.mor)

The submod reads its own assets from an optional archive, `TH_ns_assets.mor`, placed in the
game folder next to `TH4data.mor`. Files in it take priority over the game's data, so a file
with a known name replaces the original and a new name adds something the code can look for.
If the archive is missing, the game simply keeps its normal look.

This folder holds the sources of that archive. `TH_ns_assets/` mirrors the paths inside it:
`TH_ns_assets/PlrGFX/Warrior/Pistoleer/WLG/WLGAS.CL2` is `PlrGFX\Warrior\Pistoleer\WLG\WLGAS.CL2`
in the game.

## Building the archive

Python 3 is all that is needed:

```
python tools/pack_assets.py -o "<game folder>/TH_ns_assets.mor"
```

Without `-o` it writes `TH_ns_assets.mor` to the current folder. To add your own files on top
of the ones from the repo, pass more folders; for the same file name the later folder wins:

```
python tools/pack_assets.py assets/TH_ns_assets my_assets -o TH_ns_assets.mor
```

The script writes a plain MPQ v1 archive like `TH4data.mor` (uncompressed, with a listfile, so MPQ
editors show the folders and file names) and reads every file back to check it before it reports success.

## Bottom panels

`CtrlPan\HudCompact.CEL`, `HudCompactButtons.CEL`, `HudNoBox.CEL` and `HudChat.CEL` are the art of the small
bottom panel and of the default panel without the black box (Options > Interface > HUD Type,
`set HudType Compact` or `DefaultNoBox` in config.ini). If one of them is missing, the panel
of the original game is used. The frames are listed at the top of `src/HudCompact.cpp`, the positions are
in `src/HudLayout.h`.

## Pistoleer look

A Guardian with the **Pistoleer** trait is drawn from his own warrior sprites instead of the
recoloured warrior (not with the Super Mutant / Enclave Soldier game changers, which have their
own looks). The code checks the archive per file: if the file for the hero's current armour and
weapon is there, it is used, otherwise the normal warrior file is. So a set can be added one
file at a time and nothing breaks while it is incomplete.

Path: `PlrGFX\Warrior\Pistoleer\W<armour><weapon>\W<armour><weapon><anim>.CL2`

- armour: `L` light, `M` medium, `H` heavy
- weapon: `G` pistol, `DG` two pistols (the Ambidextrous perk), `N` bare hands, `U` shield only (all are in the repo);
  `A` axe and `T` staff are not made yet, so with those the hero looks like a normal warrior
  (they are the only other weapons a Pistoleer can hold)
- the Guardian's colour table (TRN) is not applied to these files, they keep their own colours

| anim | what                 | frames / direction | frame size (original) |
|------|----------------------|-------------------:|-----------------------|
| `AS` | stand, dungeon       | 10 | 96 x 96   |
| `AW` | walk, dungeon        |  8 | 96 x 96   |
| `AT` | attack               | 16 | 128 x 128 |
| `KK` | kick: melee attack with a pistol (`G`, `DG`) | 16 | 128 x 128 |
| `BL` | block                | 6 (`U` set: **2**) | 96 x 96 |
| `HT` | got hit              |  6 | 96 x 96   |
| `DT` | death (`G`, `DG`, `N`) | 20 | 128 x 96  |
| `FM` | cast fire            | 20 | 96 x 96   |
| `LM` | cast lightning       | 20 | 96 x 96   |
| `QM` | cast quick magic     | 20 | 96 x 96   |
| `ST` | stand, town          | 20 | 96 x 96   |
| `WL` | walk, town           |  8 | 96 x 96   |

Rules for new files:

- **The frame count must match the table.** The game takes it from the class tables, not from the
  file (the Pistoleer fires on frame 10 of `AT`), so a file with fewer frames reads past its end.
- CL2, 8 directions in the usual order (S, SW, W, NW, N, NE, E, SE), colours from the game palette.
- Keep the frame width of the original (the game draws with the width from its class tables).
  The file size does not matter: the animation buffers are sized from the biggest file found.
- **Melee with a pistol in hand** (barrels and other breakable objects) is the kick: `W?GKK` / `W?DGKK`, the foot
  reaches the target on frame 10 like the shot. Without the file the `AT` frames are used. Its swing sound is
  `Sfx\Pistoleer\Kick.wav` (mono 22050 Hz, 16-bit, played 2 frames before the hit).
- **Death has its own file per weapon**: `W?GDT`, `W?DGDT` and `W?NDT`, chosen from what the hero holds when he
  dies (`PistoleerDeathSet` in `src/Player.cpp`). A missing one falls back to the bare hands file; the shield only
  set has no death of its own and uses `W?NDT` too.

## Pistol shot

`Missiles\PistolShot.CL2`: the bullet of the Pistoleer, a thin grey trace (the game's own `Missiles\Bullet.CL2` is
empty, so bullets are invisible). One group of 16 frames, 96 x 96, one per flight direction (S, SSW, SW ... clockwise on
the screen), head of the trace in the middle of the frame. Without the file his bullets are invisible again; the
Terminator, the Super Mutant and monsters always use the game's bullet. The trace starts at the barrels:
`PistolBarrels` in `src/Player.cpp`, to be measured again when the `AT` files of `G` / `DG` change.

## Guardian look

A **Guardian without the Pistoleer trait** (and without the Super Mutant / Enclave Soldier game
changers) is drawn from his own warrior sprites, file by file like the Pistoleer.

Path: `PlrGFX\Warrior\Guardian\W<armour><weapon>\W<armour><weapon><anim>.CL2`

- weapon: `N` bare hands, `S` sword, `M` mace, `B` bow / crossbow (no `BL`, a bow cannot block);
  shield looks (`U`, `D`, `H`), axe and staff are not made yet and show the normal look
- frame counts as in the table above, except: `BL` **2**, bow `AS` **8**
- death: `W?NDT` only, as for the Pistoleer

**Frame sizes may differ from the originals.** The code measures every Guardian file when it loads
it and draws that animation with the file's own width (centred as usual), so wider frames need no
code change. Taller frames need nothing either while the feet stay the same distance above the
bottom row (extra rows on top). When rows are added **below** the feet, list the file in
`GuardianLookGrounds` (`src/Player.cpp`): weapon, animation, frame height and the rows below the
feet; the frame is then drawn that much lower. The current set:

| set | AS | AW | AT | BL | HT | FM | LM | QM | ST | WL |
|-----|----|----|----|----|----|----|----|----|----|----|
| `S` | 112x104 | 112x104 | 168x128 | 128x104 | 136x112 | 160x136 (8 rows below the feet) | 168x112 | 128x136 | 96x104 | 96x104 |
| `M` | 112x104 | 112x112 | 144x128 | 128x104 | 136x112 | 160x136 (8 rows below the feet) | 168x112 | 128x136 | 96x128 | 96x128 |
| `N` | 96x96 | 96x96 | 128x128 | 96x96 | 96x96 | 128x112 | 128x112 | 112x112 | 96x96 | 96x96 |
| `B` | 96x96 | 96x96 | 112x128 | - | 96x96 | 112x104 | 112x104 | 112x104 | 96x96 | 96x96 |

`N` also has `DT` 128x96.

## Guardian cast lift

Spell projectiles (Firebolt, Fireball, Charged Bolt, Holy Bolt, Arcane Star ...) start from the caster's tile at a
fixed height, which sits below the hand in the Guardian's own casts. A projectile the Guardian casts with a weapon look
listed in `GuardianLookCastLifts` (`src/Player.cpp`) is drawn that many px higher for its whole flight and its
explosion; now bare hands (`N`), 14 px (hand ~31 px, Firebolt ~17 px above the floor). Drawing only: where it flies
and what it hits are unchanged. While such a projectile flies away from the viewer (N, NW, NE) and is still in the
caster's tile it is drawn behind him, not across his back.

## Guardian crossbow sound

`Sfx\Guardian\Crossbow.wav`: played instead of the five bow sounds when any Guardian shoots a
crossbow (a bow whose base item is named "Crossbow"). Without the file the bow sounds play.
Mono 22050 Hz, 16-bit PCM, about 0.9 s.

## Pistoleer voice

`Sfx\Pistoleer\*.wav`: the Pistoleer's own recordings, played instead of the warrior's lines (same hero check as his
look). The code swaps them by the id of the warrior sound, so they are heard at the same moments: `PistoleerVoiceLines`
in `src/Traits.cpp` is the full list of files with the moment each one is used. A file that is missing means the
warrior's own line is heard, so recordings can be added one at a time.

- Format: mono 22050 Hz, 16-bit PCM WAV, about -13 LUFS with peaks just under full scale (the level of the warrior lines;
  grunts about -14.5), next to no silence at the start and end.
- Books have their text on the screen, so the recording should say the same words.
- `InventoryFull1` - `3` and `Hit1` - `2` are variants, one is picked at random.
- `LeverLocked`, `LeverRusted` and `LeverAnotherWay` are the three clicks on a lever of the Pit, in this order.

Code: `PistoleerVoice*` in `src/Traits.cpp`, called in `SoundIsPlaying`, `PlayGlobalSound`, `PlayLocalSound` and
`FreeAllSound` (`src/Engine.cpp`), declarations in `src/funcs.h`.

## In-game menu logo

`Data\Sanctuary.CEL`: the animated logo above the ESC menu and the options window, instead of the game's own
`Data\th_logo2.CEL` ("The Hell" + "Diablo"). Without the file the game's logo is shown.

- CEL without frame headers, frames 430 x 100, any number up to 127 (now 60, the same frames as the main menu logo
  `ui_art\th4_logo_v1.pcx`), 55 ms each, centred on the screen.
- Only colours 0 and 128-254 of the palette: the ones below change with the level, 255 is not drawn as in the palette.

Code: `LoadMenuLogo` and `Menu_DrawLogo` in `src/MenuEngine.cpp`.

## Game changer icons

White (or red) line icons, one for every game changer. The same number is used in all three files: the `PcxGcs[n]` of the
game changer in `getGameChangerPortrait` (`src/GameChangers.cpp`), counted from 0.

| file | where | format |
|------|-------|--------|
| `ui_art\gcs.pcx` | menu | 8-bit, menu palette, tiles 180 x 76 one under another; tiles 0 - 34 are ours, the rest is the original sheet |
| `Data\portraits\gcs_overlay.png` | menu, drawn over the one above in true colour (`src/MenuPortrait.h`) | RGB, the same tiles at 2x: 360 x 152, only 0 - 34 |
| `Data\gc_info\gc_icons.cel` | game changer window in the game | CEL without frame headers, 35 frames 120 x 76, only colours 231-254 of the palette |

**The first two always change together:** the overlay covers the `.pcx`, so a new icon in the `.pcx` alone is not seen.

## Porting the look into another build

Three source files, all marked `(thmod)`:

- `src/Windows.cpp`: opens `TH_ns_assets.mor` in `OpenGameArchives` (priority 8800, above
  `TH4data.mor` and the dev mpq, below the localization packs) and closes it in `CloseGameArchives`.
- `src/Player.cpp`: `IsPistoleerLook()`; in `LoadPlayerGFX` the per-file lookup in the
  `Pistoleer` folder and skipping the Guardian TRN; in `SelectPlrAnimation` the Pistoleer files
  are counted when the animation buffers are sized (the game does not check the size on load).
- `src/funcs.h`: the declaration of `IsPistoleerLook()`.

For the Guardian look: `IsGuardianLook()`, `Cl2FrameSize()`, `GuardianLookGrounds` / `GuardianLookCels`
and the lookup in `LoadPlayerGFX` (`src/Player.cpp`), the width in `NewPlayerAnimation`, the
`Guardian` folder in `SelectPlrAnimation`, and the shift at the top of `DrawPlayer` (`src/Draw.cpp`). Crossbow sound:
`GuardianCrossbowShotSound()` in `src/Player.cpp` (called in `PM_DoRangedAttack`) and
`GuardianSoundsFree()` in `FreeAllSound` (`src/Engine.cpp`). Cast lift: `GuardianLookCastLifts` /
`GuardianLookCastLift()` (`src/Player.cpp`), `MissileLift()` / `MissileDrawnBehindCaster()` and the two lines in
`CastMissile` / `CastMagicExplosion` (`src/Missile.cpp`), the lift and the draw pass in `DrawMissile` (`src/Draw.cpp`).

The same pattern works for any other trait or game changer: a check like `IsPistoleerLook`,
its own folder under `PlrGFX\<Class>\`, and the same two spots in `LoadPlayerGFX` and
`SelectPlrAnimation`.
