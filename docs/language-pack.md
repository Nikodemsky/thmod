# Language pack (TH_lang.mor)

The exe contains only English. The texts of the other 21 languages are in an optional archive,
`TH_lang.mor`, placed in the game folder next to `TH4.exe`. This makes the exe about 8.7 MB smaller
and lets players download languages separately.

- `set language` in `config.ini` works as before (0 = English, 7 = Polish, ...).
- Without `TH_lang.mor`, or when it does not contain the chosen language, the game is in English.
  `config.ini` is not changed.
- The `TH4loc_*.mor` packs (fonts, voices) are separate and still needed by the languages that use them.
  Indonesian, Italian, Danish and Swahili need only `TH_lang.mor`.

## Changing a translation

The texts are still edited in `src/Localization??.cpp` (Russian: `src/Localization.cpp`). Then build the
pack again; the exe does not have to be rebuilt. Python 3 is all that is needed:

```
python tools/build_lang.py -o "<game folder>/TH_lang.mor"
python tools/build_lang.py --only polish,german -o TH_lang.mor
python tools/build_lang.py --check
```

The script stops with a file and line number when it cannot read something, and lists rows whose
`%s` / `%i` codes differ from the English text. The game skips such rows and shows them in English,
because a wrong code could crash it.

## In the code

- `src/LangPack.cpp` reads one `lang\<name>.dat` from the archive; `Localization.cpp` looks texts up there.
- `OpenGameArchives()` (`Windows.cpp`) loads it before the font packs are chosen, so that a missing
  language falls back to English together with its fonts.
- The parts of `Localization.cpp` inside `#ifdef LANG_TABLES_IN_EXE` and the `Localization??.cpp` files are
  input for the script and are not compiled.
- Monsters, traits and game changers are stored by number. Adding new ones at the end is fine; if existing
  ones are renumbered, raise `LANGPACK_FORMAT` (`LangPack.h`) and `FORMAT` (`build_lang.py`) and rebuild the pack.
- Adding a language works as described in `vars.h`, plus its `Localization??.cpp`; the script finds it by the
  `LANG_??` name.
- A few short texts (main menu buttons, some summon names) are still in the exe, in `Hell.cpp`,
  `Item.cpp`, `Traits.cpp` and `thehell2.cpp`.
