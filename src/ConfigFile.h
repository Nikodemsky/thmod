#pragma once

// (thmod) Changes to config.ini made by the game itself: one value from the options menu, and the upgrade at
// startup (options added by a new version of the mod, options that no longer exist). Everything else in the
// file -- comments, order, line ends, hotkey sections, unknown keys -- stays as the player left it.

// Writes "set <key> <value>" to the file. The value is one word. false = the file could not be changed.
bool ConfigFile_SetValue( const char* key, const char* value, const char* path = "config.ini" );

// Adds missing options, drops obsolete ones; creates the whole file when there is none. Called before ConfigLoad.
// false = the file could not be read or written; the game then simply runs with what is there.
bool ConfigFile_Upgrade( const char* path = "config.ini" );

// ConfigTemplate.cpp: the text of a new config.ini. 0-terminated lists of pieces.
extern const char* const ConfigTemplatePlayer[];    // options for players: added to an old file when missing
extern const char* const ConfigTemplateTechnical[]; // the rest: only in a new file, never added to an old one
