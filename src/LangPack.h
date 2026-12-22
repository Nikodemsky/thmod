#pragma once
// (thmod) Texts of the active language, read at start from TH_lang.mor.
//
// The translations are not compiled into the exe. tools/build_lang.py turns src/Localization*.cpp
// into one file per language inside the archive (lang\polish.dat, ...; the layout is described in
// that script). LangPack_Load() reads the one that config.ini asks for, and the functions in
// Localization.cpp look the texts up here. Whatever is missing is shown in English.

// Raise it together with FORMAT in tools/build_lang.py when the layout changes, or when existing values of
// BASE_MONSTER, UNIQUE_MONSTER, TraitId or GAME_CHANGER get new numbers (the pack stores numbers, not names).
// A pack with another format is not used.
enum { LANGPACK_FORMAT = 1 };

// Order = NUMBER_FUNCS in tools/build_lang.py; the first three = OVL_SPEECH, OVL_ONSCREEN, OVL_QUEST in Localization.cpp
enum LANGPACK_NUMBER_TABLE {
	LPN_SPEECH = 0, LPN_ONSCREEN, LPN_QUEST,
	LPN_MONSTER, LPN_UNIQUE_MONSTER, LPN_TRAIT_NAME, LPN_TRAIT_BENEFIT, LPN_TRAIT_PENALTY, LPN_GC_NAME, LPN_GC_DESC,
	LPN_COUNT
};

bool LangPack_Load( const char* languageName, int language ); // false: no usable file, nothing is loaded
bool LangPack_Parse( const char* data, unsigned int size, int language );

// Both return nullptr when there is no translation. The texts stay valid until the game exits.
const char* LangPack_ByText( int table, const char* en );     // table: OVL_UI ... in Localization.cpp
const char* LangPack_ByNumber( int table, int number );       // table: LANGPACK_NUMBER_TABLE
