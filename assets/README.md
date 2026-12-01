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

The script writes a plain MPQ v1 archive like `TH4data.mor` (uncompressed, no listfile) and reads
every file back to check it before it reports success.

## Pistoleer look

A Guardian with the **Pistoleer** trait is drawn from his own warrior sprites instead of the
recoloured warrior (not with the Super Mutant / Enclave Soldier game changers, which have their
own looks). The code checks the archive per file: if the file for the hero's current armour and
weapon is there, it is used, otherwise the normal warrior file is. So a set can be added one
file at a time and nothing breaks while it is incomplete.

Path: `PlrGFX\Warrior\Pistoleer\W<armour><weapon>\W<armour><weapon><anim>.CL2`

- armour: `L` light, `M` medium, `H` heavy
- weapon: `G` pistol, `N` bare hands, `U` shield only (all three are in the repo);
  `A` axe and `T` staff are not made yet, so with those the hero looks like a normal warrior
  (they are the only other weapons a Pistoleer can hold)
- the Guardian's colour table (TRN) is not applied to these files, they keep their own colours

| anim | what                 | frames / direction | frame size (original) |
|------|----------------------|-------------------:|-----------------------|
| `AS` | stand, dungeon       | 10 | 96 x 96   |
| `AW` | walk, dungeon        |  8 | 96 x 96   |
| `AT` | attack               | 16 | 128 x 128 |
| `BL` | block                | 6 (`U` set: **2**) | 96 x 96 |
| `HT` | got hit              |  6 | 96 x 96   |
| `DT` | death (`N` set only) | 20 | 128 x 96  |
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
- **Death always uses the bare hands file** (`W?NDT`): when the hero dies the game clears the
  weapon from his look before loading the animation. A `W?GDT` or `W?UDT` file would never be read.

## Porting the look into another build

Three source files, all marked `(thmod)`:

- `src/Windows.cpp`: opens `TH_ns_assets.mor` in `OpenGameArchives` (priority 8800, above
  `TH4data.mor` and the dev mpq, below the localization packs) and closes it in `CloseGameArchives`.
- `src/Player.cpp`: `IsPistoleerLook()`; in `LoadPlayerGFX` the per-file lookup in the
  `Pistoleer` folder and skipping the Guardian TRN; in `SelectPlrAnimation` the Pistoleer files
  are counted when the animation buffers are sized (the game does not check the size on load).
- `src/funcs.h`: the declaration of `IsPistoleerLook()`.

The same pattern works for any other trait or game changer: a check like `IsPistoleerLook`,
its own folder under `PlrGFX\<Class>\`, and the same two spots in `LoadPlayerGFX` and
`SelectPlrAnimation`.
