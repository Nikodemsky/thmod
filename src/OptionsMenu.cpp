#include "stdafx.h"
#include "OptionsMenu.h"
#include "ItemOverlay.h"

// To add an option: a row in ConfigStructure (Config.cpp), a "set" line in ConfigTemplate.cpp, and a row in Options[]
// below. A key that ConfigStructure does not have is not shown. If the game keeps a copy of the value or something
// built from it, refresh that in OnChanged().
// Texts are drawn with the fonts of the main menu (ui_art\font16, font24): Latin letters only, and "+" looks like a star.

extern ConfigLine ConfigStructure[];
bool D3dReset(); // dx.cpp

namespace {

	enum OptionType {
		OT_BOOL,
		OT_LEVEL,      // 0 (off) ... 10
		OT_NUMBER,
		OT_CHOICE,
		OT_MUSIC, OT_AMBIENT, OT_SOUND, OT_GAMMA, OT_CONTRAST, // 0 ... 10, not in config.ini
		OT_WALK,       // on / off, not in config.ini
		OT_RESOLUTION, OT_WINDOW, OT_LIGHTING, OT_LANGUAGE,
	};
	enum ApplyTime { AT_ONCE, AT_LOAD, AT_RESTART };

	struct Choice { const char* text; const char* label; int value; }; // text: in config.ini, value: in the variable
	struct Option {
		int section; OptionType type; ApplyTime when;
		const char* key; const char* name; const char* description;
		const Choice* choices; int min, max, step;
	};

	const Choice HudTypeChoices[] = { { "Default", "Default", HUD_DEFAULT }, { "DefaultNoBox", "Default - no black box", HUD_NO_BOX }, { "Compact", "Compact", HUD_COMPACT }, { nullptr } };
	const Choice PlayerRunningSoundsChoices[] = { { "0", "Never", 0 }, { "1", "Walking", 1 }, { "2", "Always", 2 }, { nullptr } };
	const Choice fullscreenChoices[] = { { "winon", "Borderless", 0 }, { "on", "Fullscreen", 1 }, { "winoff", "Window", 2 }, { nullptr } }; // enum WindowMode; "off": see WindowModeFromText
	const Choice AntialiasingChoices[] = { { "off", "Off", 0 }, { "fxaa", "FXAA", 1 }, { "smaa", "SMAA", 2 }, { nullptr } };
	const Choice GrassResolutionChoices[] = { { "0", "High", 0 }, { "1", "Medium", 1 }, { "2", "Low", 2 }, { nullptr } };
	const Choice QuestMarkerTypeChoices[] = { { "0", "Default", 0 }, { "1", "Exclamation mark - static", 1 }, { "2", "Exclamation mark - animated", 2 }, { "3", "Crown - static", 3 }, { "4", "Crown - animated", 4 }, { "5", "Star - static", 5 }, { "6", "Star - animated", 6 }, { nullptr } };
	const Choice FullscreenFXChoices[] = { { "0", "None", 0 }, { "1", "Vignette", 1 }, { "2", "Fog of war", 2 }, { "3", "Both", 3 }, { "5", "Bloom", 5 }, { nullptr } };
	const Choice RetroModeChoices[] = { { "0", "Off", 0 }, { "1", "Game Boy", 1 }, { "2", "Game Boy Pocket", 2 }, { "3", "Virtual Boy", 3 }, { "4", "CGA", 4 }, { "5", "EGA", 5 }, { "6", "C64", 6 }, { "7", "NES", 7 }, { "8", "Amber monitor", 8 }, { "9", "Green monitor", 9 }, { "10", "Sepia", 10 }, { "11", "1-bit Mac", 11 }, { "12", "Newspaper", 12 }, { "13", "Pixelate", 13 }, { "14", "PS1", 14 }, { "15", "PC-98", 15 }, { "16", "ZX Spectrum", 16 }, { "17", "ASCII", 17 }, { "18", "Teletext", 18 }, { "19", "VHS", 19 }, { nullptr } };

	const char* const SectionNames[] = { "Sound", "Display", "Controls", "Interface", "Combat", "Indicators", "Game", "Effects", "Weather" };

	const Option Options[] = {
	// Sound
	{ 0, OT_MUSIC, AT_ONCE, "", "Music volume", "How loud the music is." },
	{ 0, OT_AMBIENT, AT_ONCE, "", "Ambient volume", "How loud the background sounds of each place are." },
	{ 0, OT_SOUND, AT_ONCE, "", "Sound effects volume", "How loud fighting, spells and voices are." },
	{ 0, OT_BOOL, AT_RESTART, "BackgroundSound", "Keep sound on in the background", "Sound keeps playing when you switch to another window." },
	{ 0, OT_BOOL, AT_ONCE, "OriginalMusic", "Play only the original Diablo music", "Uses only the original tracks, from the next track on." },
	{ 0, OT_BOOL, AT_ONCE, "MonsterWalkSounds", "Hear footsteps of nearby monsters", "Monsters that walk close to you can be heard." },
	{ 0, OT_CHOICE, AT_ONCE, "PlayerRunningSounds", "Hear your own footsteps", "Never, only when walking, or when walking and running.", PlayerRunningSoundsChoices },

	// Display
	{ 1, OT_GAMMA, AT_ONCE, "", "Gamma", "Overall brightness of the picture." },
	{ 1, OT_CONTRAST, AT_ONCE, "", "Contrast", "Difference between dark and bright areas." },
	{ 1, OT_RESOLUTION, AT_ONCE, "screenwidth", "Resolution", "A higher resolution shows more of the map, not more detail." },
	{ 1, OT_WINDOW, AT_ONCE, "fullscreen", "Window mode", "Fullscreen, borderless window or a normal window.", fullscreenChoices },
	{ 1, OT_NUMBER, AT_ONCE, "fps", "Frame rate limit", "More frames per second need a faster processor.", nullptr, 40, 500, 20 },
	{ 1, OT_BOOL, AT_ONCE, "Vsync", "Vertical sync", "Removes torn frames. Can add a slight delay." },
	{ 1, OT_LIGHTING, AT_RESTART, "PixelLight", "Lighting quality", "Classic, Smooth, Enhanced or Ultra with coloured light." },
	{ 1, OT_BOOL, AT_ONCE, "MultiThreadPixelLight", "Multithread for pixel light", "Spreads pixel light over many processor cores." },
	{ 1, OT_CHOICE, AT_ONCE, "Antialiasing", "Antialiasing", "Smooths jagged edges: off, FXAA (faster) or SMAA (better).", AntialiasingChoices },
	{ 1, OT_BOOL, AT_ONCE, "FSR", "AMD FSR", "Sharper picture when the resolution is below your screen." },
	{ 1, OT_NUMBER, AT_ONCE, "FSRSharpness", "AMD FSR sharpness", "0 is the sharpest, 20 is the softest.", nullptr, 0, 20, 1 },
	{ 1, OT_BOOL, AT_ONCE, "SharpScaling", "Crisp pixels when upscaling", "Keeps pixels sharp. FSR replaces it when it is on." },
	{ 1, OT_BOOL, AT_ONCE, "DynamicZoom", "Zoom the view with the mouse wheel", "The wheel then no longer changes your spell." },
	{ 1, OT_BOOL, AT_LOAD, "ForceZoom", "Forced Zoom", "Always zoomed in. Not together with the mouse wheel zoom." },
	{ 1, OT_NUMBER, AT_ONCE, "ScreenCenterUserShiftVertical", "View shift", "Moves the view up or down by up to 2 tiles.", nullptr, -2, 2, 1 },
	{ 1, OT_BOOL, AT_ONCE, "LowCpuUsage", "Reduce processor load", "Cooler and quieter, but movement can be less smooth." },
	{ 1, OT_BOOL, AT_ONCE, "BackgroundDraw", "Keep drawing in the background", "The game stays visible while another window is active." },
	{ 1, OT_BOOL, AT_RESTART, "LimitCpuCore", "Limit CPU cores", "Uses only one core. Try it if a save cannot be loaded." },
	{ 1, OT_BOOL, AT_RESTART, "DDraw", "Use the old DirectDraw renderer", "For systems without Direct3D. Most effects are lost." },

	// Controls
	{ 2, OT_WALK, AT_ONCE, "", "Walk faster in town", "Your hero jogs instead of walking." },
	{ 2, OT_BOOL, AT_ONCE, "runindungeon", "Run in dungeons", "Your hero runs when no monster is fighting you." },
	{ 2, OT_BOOL, AT_ONCE, "autopickup", "Pick up gold automatically", "Gold is collected when you walk next to it." },
	{ 2, OT_BOOL, AT_ONCE, "easyclick", "Easy click", "Hold the mouse button to repeat attacks and spells." },
	{ 2, OT_BOOL, AT_ONCE, "althold", "Show item names only while Alt is held", "Off: one press of Alt turns the names on or off." },
	{ 2, OT_BOOL, AT_ONCE, "AltOnlyItemPick", "Pick up items only while Alt is held", "Prevents picking up items by accident in a fight." },
	{ 2, OT_BOOL, AT_ONCE, "SwapSpellsOnScroll", "Change spells with the mouse wheel", "Goes through the spells that have a hotkey." },
	{ 2, OT_BOOL, AT_ONCE, "ExpandedSpellsOnScroll", "Mouse wheel includes A-Z hotkeys", "Off: the wheel uses only the F1-F8 hotkeys." },
	{ 2, OT_BOOL, AT_ONCE, "SkipUnusableSpells", "Skip spells you cannot cast now", "Hotkeys and the wheel leave out unusable spells." },
	{ 2, OT_BOOL, AT_ONCE, "MoreManualHotkeys", "Allow spell hotkeys on A-Z and Ctrl", "Set them in the spell list, as with F1-F8." },
	{ 2, OT_BOOL, AT_ONCE, "NewShortcuts", "Use the ready-made spell hotkeys", "The hotkey list at the end of config.ini." },
	{ 2, OT_BOOL, AT_ONCE, "InstantHotkeys", "Cast at once when a hotkey is pressed", "Off: the hotkey only selects the spell." },
	{ 2, OT_BOOL, AT_ONCE, "ExtraMouseButtons", "Use mouse buttons 4 and 5", "Back works as Alt and Forward works as Shift." },
	{ 2, OT_BOOL, AT_ONCE, "FastInventoryItemSwap", "Equip items with Shift-click", "Shift-click puts an item on or takes it off." },
	{ 2, OT_BOOL, AT_ONCE, "FastSwapRightOnAlt", "Alt-click equips the right ring or hand", "Needs the Shift-click option above." },
	{ 2, OT_BOOL, AT_ONCE, "DropItemOnCtrl", "Drop items with Ctrl-click", "Ctrl-click in the inventory drops the item." },
	{ 2, OT_BOOL, AT_ONCE, "ForceMoveOnCtrl", "Ctrl-click only moves your hero", "Walk without attacking. Blocks the Hydra hotkey." },
	{ 2, OT_BOOL, AT_ONCE, "KeepSpellsOnCtrls", "Keep spells on Ctrl as well", "Ctrl still casts its spell next to the options above." },
	{ 2, OT_BOOL, AT_ONCE, "DisableESCinBattle", "Block the Esc menu during a fight", "Only in single player Ironman." },
	{ 2, OT_BOOL, AT_ONCE, "RestrictMouseToWindow", "Keep the mouse inside the window", "Prevents clicking outside the game by accident." },
	{ 2, OT_BOOL, AT_RESTART, "XinputEnabled", "Use a gamepad", "Turns on support for a connected controller." },

	// Interface
	{ 3, OT_LANGUAGE, AT_RESTART, "language", "Language", "More languages appear when their packs are installed." },
	{ 3, OT_CHOICE, AT_ONCE, "HudType", "HUD Type", "No black box and Compact show more of the world, texts are at the cursor.", HudTypeChoices },
	{ 3, OT_BOOL, AT_ONCE, "showNumbersOnHealth", "HP value on the orb", "Always shows current and maximum life." },
	{ 3, OT_BOOL, AT_ONCE, "showNumbersOnMana", "MP value on the orb", "Always shows current and maximum mana." },
	{ 3, OT_BOOL, AT_LOAD, "panel", "Blue mana orb", "Blue instead of black." },
	{ 3, OT_BOOL, AT_LOAD, "potion", "Blue mana potions", "Blue instead of black." },
	{ 3, OT_BOOL, AT_ONCE, "centeredpanels", "Centered panels", "Off: panels open at the edges of the screen." },
	{ 3, OT_BOOL, AT_ONCE, "OnScreenTextOutline", "Dark outline around on-screen text", "Makes text easier to read on bright ground." },
	{ 3, OT_BOOL, AT_ONCE, "NpcSign", "Mark townsfolk who have news", "A marker over their heads." },
	{ 3, OT_CHOICE, AT_ONCE, "QuestMarkerType", "Quest marker type", "The look of the marker over townsfolk who have news.", QuestMarkerTypeChoices },
	{ 3, OT_BOOL, AT_ONCE, "SecondaryTooltip", "Compare items with your equipment", "Shows your worn item next to the one you point at." },
	{ 3, OT_BOOL, AT_ONCE, "ShowItemLevelOnGround", "Show required level of dropped items", "Only for unidentified magic items." },
	{ 3, OT_BOOL, AT_ONCE, "InventoryBackgroundColorBlue", "Blue background for item slots", "Off: the background is red." },
	{ 3, OT_BOOL, AT_ONCE, "InventoryBackgroundOldStyle", "Magenta for unidentified items", "Needs the blue background." },
	{ 3, OT_BOOL, AT_ONCE, "InventoryTurnOffRedColorItems", "No red on items you cannot use", "Needs the blue background." },
	{ 3, OT_BOOL, AT_LOAD, "RelixToScrolls", "Show relics as scrolls", "Icons and names as in the original game." },
	{ 3, OT_BOOL, AT_ONCE, "TransmuteShowRecipeList", "Show the recipe list when transmuting", "Opens together with the transmute panel." },
	{ 3, OT_BOOL, AT_LOAD, "RedInactiveSpellIcons", "Red icons for spells you cannot cast", "Off: the icons are grey." },
	{ 3, OT_BOOL, AT_ONCE, "RememberPerkSelection", "Remember the last selected perk", "The perk window opens where you left it." },
	{ 3, OT_BOOL, AT_ONCE, "ShowSecondaryPerks", "Show what each perk requires", "Marks connected perks in the perk window." },
	{ 3, OT_BOOL, AT_ONCE, "CanSwitchPerkSynergyPanel", "Switch perks and synergies with arrows", "Left and right arrow keys change the window." },
	{ 3, OT_BOOL, AT_ONCE, "showfps", "Show frames per second", "In the corner of the screen." },
	{ 3, OT_BOOL, AT_ONCE, "ShowSystemTime", "Show the current time", "In the upper left corner." },
	{ 3, OT_BOOL, AT_ONCE, "ShowGameMode", "Show the game mode", "In the upper left corner." },
	{ 3, OT_BOOL, AT_ONCE, "ShowResolution", "Show the resolution", "In the upper left corner." },
	{ 3, OT_BOOL, AT_ONCE, "showVersionOnScreen", "Show the game version", "At the top of the screen." },
	{ 3, OT_BOOL, AT_ONCE, "total_kills", "Show lifetime kills of your hero", "Point at the name in the character panel." },

	// Combat
	{ 4, OT_BOOL, AT_ONCE, "showMonsterHealthBar", "Show enemy info bar", "Life, type, immunities and effects of an enemy." },
	{ 4, OT_BOOL, AT_ONCE, "ShowMonsterStunThreshold", "Show enemy's stun threshold", "The damage needed to stun it, on the enemy info bar." },
	{ 4, OT_BOOL, AT_ONCE, "AlternativeMonsterBarBorder", "Decorated enemy info bar", "Off: a plain rectangular border." },
	{ 4, OT_BOOL, AT_ONCE, "Display_Monster_HP_bars", "Show life bars above enemies", "A thin red bar over every enemy." },
	{ 4, OT_BOOL, AT_ONCE, "Display_Player_HP_bars", "Show life bars above heroes and minions", "A thin blue bar, other players included." },
	{ 4, OT_BOOL, AT_ONCE, "ShowMinionBars", "Show list of your minions", "Names and life on the left side of the screen." },
	{ 4, OT_BOOL, AT_ONCE, "alwaysHighlightSummons", "Always outline your minions", "Easier to tell your minions from enemies." },
	{ 4, OT_BOOL, AT_ONCE, "Show_Reflect_Layers", "Show remaining Reflect charges", "A number on the Reflect icon above your hero." },
	{ 4, OT_BOOL, AT_ONCE, "DisplayMonstersLeft", "Show number of enemies left", "Counts the enemies left on the current level." },
	{ 4, OT_BOOL, AT_ONCE, "showBreakWarning", "Warn when your items are about to break", "A text above your hero." },
	{ 4, OT_BOOL, AT_ONCE, "ShowPlayerAuraHitVisual", "Show hits of damaging auras", "Psion, Holy Templar and Devastator." },

	// Indicators
	{ 5, OT_BOOL, AT_ONCE, "showCombatText", "Show floating combat texts", "Turns all options below on or off." },
	{ 5, OT_BOOL, AT_ONCE, "mergeCombatTexts", "Merge texts that appear quickly", "Adds numbers up instead of showing each one." },
	{ 5, OT_BOOL, AT_ONCE, "showInflictedDamage", "Show damage you deal", "Numbers over the enemies you hit." },
	{ 5, OT_NUMBER, AT_ONCE, "MonsterReceivedDamageThreshold", "Smallest dealt damage to show", "Weaker hits are not shown.", nullptr, 0, 100, 1 },
	{ 5, OT_BOOL, AT_ONCE, "showReceivedDamage", "Show damage you take", "Red numbers over your hero." },
	{ 5, OT_NUMBER, AT_ONCE, "receivedDamageThreshold", "Smallest taken damage to show", "Weaker hits are not shown.", nullptr, 0, 100, 1 },
	{ 5, OT_BOOL, AT_ONCE, "showCombatExp", "Show experience from kills", "Experience points for each kill." },
	{ 5, OT_BOOL, AT_ONCE, "showPercentExpGain", "Show experience as percent of level", "How much of the level each kill gives." },
	{ 5, OT_BOOL, AT_ONCE, "showHPRegen", "Show your life regeneration", "Life regained, as floating numbers." },
	{ 5, OT_NUMBER, AT_ONCE, "floatingHPRegenThreshold", "Smallest life regeneration to show", "Life per second.", nullptr, 0, 100, 1 },
	{ 5, OT_BOOL, AT_ONCE, "showMPRegen", "Show your mana regeneration", "Mana regained, as floating numbers." },
	{ 5, OT_NUMBER, AT_ONCE, "floatingManaRegenThreshold", "Smallest mana regeneration to show", "Mana per second.", nullptr, 0, 100, 1 },

	// Game
	{ 6, OT_BOOL, AT_ONCE, "mapblend", "Transparent map", "You can see the ground through the automap." },
	{ 6, OT_BOOL, AT_ONCE, "AutomapShadow", "Dark outline of map lines", "Makes the map readable on bright floors." },
	{ 6, OT_BOOL, AT_ONCE, "StairLabels", "Mark stairs on the map", "Arrows, T for town, Q and E for quest levels." },
	{ 6, OT_BOOL, AT_ONCE, "ShowObjectsOnMiniMap", "Mark chests and barrels on the map", "Off: only in Ironman and Survival." },
	{ 6, OT_BOOL, AT_ONCE, "ShowBattleMarkers", "Mark fighting enemies on the map", "Red squares for every enemy that is in battle." },
	{ 6, OT_BOOL, AT_LOAD, "RandomizeSPQuests", "Random set of quests", "Single player, in a new game. Off: all quests." },
	{ 6, OT_BOOL, AT_LOAD, "SharedStash", "Shared stash for your heroes", "Single player, Easy and Normal. Ask Gillian in town." },
	{ 6, OT_BOOL, AT_ONCE, "NewDunConfirm", "Ask before going deeper in Ironman", "Single player only." },
	{ 6, OT_BOOL, AT_ONCE, "lovecraft", "See enemies only when they are close", "Within 3 tiles. Makes the game much harder." },
	{ 6, OT_BOOL, AT_ONCE, "FastLoading", "Fast loading", "Shorter loading screens and removal of fades between levels." },
	{ 6, OT_BOOL, AT_ONCE, "startvideo", "Play the intro when the game starts", "Used the next time you start the game." },
	{ 6, OT_BOOL, AT_ONCE, "skipvictory", "Skip the ending with a click", "Off: the ending has to be watched." },
	{ 6, OT_BOOL, AT_RESTART, "DiscordRichPresence", "Discord Rich Presence", "Shows your Discord friends what you are playing." },

	// Effects
	{ 7, OT_LEVEL, AT_ONCE, "HeatHaze", "Heat haze over lava", "The air shimmers above burning lava." },
	{ 7, OT_LEVEL, AT_ONCE, "WaterShimmer", "Ripples on water", "Cave maps and the river in town." },
	{ 7, OT_BOOL, AT_ONCE, "WaterReflection", "Reflections of heroes in the river", "Only in town." },
	{ 7, OT_LEVEL, AT_ONCE, "Shockwave", "Shockwave of explosions", "A distortion ring from explosions and novas." },
	{ 7, OT_BOOL, AT_ONCE, "LevelUpGlow", "Golden light when you level up", "A ring of light and a pillar around your hero." },
	{ 7, OT_BOOL, AT_ONCE, "BlueTownPortal", "Blue town portal", "Off: the portal is yellow." },
	{ 7, OT_BOOL, AT_ONCE, "OriginalLightLevels", "Original level brightness", "Mostly changes the Crypt and the Abyss." },
	{ 7, OT_BOOL, AT_LOAD, "original_palettes", "Original level colours", "Also changes when you enter another level." },
	{ 7, OT_BOOL, AT_ONCE, "GrottoTrip", "Colour distortion in the Mossy Grotto", "Grows stronger near the Fungal Roots." },
	{ 7, OT_LEVEL, AT_ONCE, "ChromaticAberration", "Colour fringes at the edges", "Like an old camera lens." },
	{ 7, OT_LEVEL, AT_ONCE, "FilmGrain", "Film grain", "Moving noise, like an old film." },
	{ 7, OT_CHOICE, AT_RESTART, "FullscreenFX", "Full screen effect", "Vignette, fog of war, both, or bloom.", FullscreenFXChoices },
	{ 7, OT_LEVEL, AT_ONCE, "Perspective", "Tilted view, as in Diablo II", "The ground leans away from you." },
	{ 7, OT_LEVEL, AT_ONCE, "TiltShift", "Miniature look", "Blurs the top and the bottom of the view." },
	{ 7, OT_LEVEL, AT_ONCE, "CRT", "Old monitor look", "Scanlines and a visible pixel mask." },
	{ 7, OT_CHOICE, AT_ONCE, "RetroMode", "Look of an old machine", "Game Boy, C64, NES, VHS and 15 more.", RetroModeChoices },
	{ 7, OT_NUMBER, AT_ONCE, "RetroPixel", "Pixel size of the old machine look", "Auto or 1 to 8.", nullptr, 0, 8, 1 },

	// Weather
	{ 8, OT_LEVEL, AT_ONCE, "CloudShadows", "Cloud shadows in town", "Shadows drift over the ground by day." },
	{ 8, OT_LEVEL, AT_ONCE, "SunRays", "Sun rays through trees", "Tristram on sunny days. Can slow the game down." },
	{ 8, OT_LEVEL, AT_ONCE, "WetGround", "Wet ground after rain", "Puddles in Tristram after stormy nights." },
	{ 8, OT_LEVEL, AT_ONCE, "TreeSway", "Trees move in the wind", "Tristram and Ravenholm. Can slow the game down." },
	{ 8, OT_LEVEL, AT_ONCE, "GrassBlades", "Blades of grass", "Tristram and Ravenholm." },
	{ 8, OT_CHOICE, AT_ONCE, "GrassResolution", "Grass detail", "High is the hardest on the graphics card.", GrassResolutionChoices },
	{ 8, OT_LEVEL, AT_ONCE, "ColdBreath", "Visible breath in the cold", "Ice Age, Glacial Caverns and Frozen Loch." },
	{ 8, OT_LEVEL, AT_ONCE, "IceFrost", "Frost on the screen", "In cold places, when you stand still." },
	{ 8, OT_BOOL, AT_ONCE, "IceAgeTreeSnow", "Snow on trees in the Ice Age", "Tristram and Ravenholm." },
	{ 8, OT_BOOL, AT_ONCE, "IceAgeRiverMirror", "Sky in the frozen river in the Ice Age", "Only by day, in Tristram." },
	};

	enum { SECTIONS = countof( SectionNames ), BACK = SECTIONS };
	enum { LIGHT_CLASSIC, LIGHT_SMOOTH, LIGHT_ENHANCED, LIGHT_ULTRA, LIGHT_COUNT };
	const char* const LightNames[ LIGHT_COUNT ] = { "Classic", "Smooth", "Enhanced", "Ultra" };

	// ---- geometry, pixels of the game's resolution (preview: resources/tools/options_menu/menu_preview.py) ----
	enum {
		BOX_W = 636, BOX_H = 344,          // between the frame corners; the frame adds 12
		TITLE_UP = 46,                     // the logo and the window are this much higher than in the ESC menu
		SECTION_W = 158, SECTION_H = 27,
		ROWS = 15, ROW_H = 18,
		VALUE_RIGHT = BOX_W - 54,          // right end of the values
		TEXT_H = 46,                       // the description at the bottom
		BAR_W = 25, ARROW_H = 22, THUMB_W = 18, THUMB_H = 19,
		PIPS = 10, PIP_W = 8, PIPS_LEFT = 120, // the level bar starts this far left of VALUE_RIGHT
	};
	struct Layout { int x, y, top, inside, separator, split; }; // screen coordinates; y = bottom of the frame

	Layout GetLayout()
	{
		Layout l;
		l.x = ( ScreenWidth - BOX_W - 12 ) / 2;
		l.top = ( ScreenHeight - GUI_Height ) / 2 + 110 - TITLE_UP;
		l.y = l.top + BOX_H;
		l.inside = l.top - 9;
		l.separator = l.y - TEXT_H;
		l.split = l.x + SECTION_W;
		return l;
	}
	int SectionsTop( const Layout& l ){ return l.inside + ( l.separator - l.inside - ( SECTIONS + 1 ) * SECTION_H ) / 2; }
	int RowsTop( const Layout& l ){ return l.inside + 1 + ( l.separator - l.inside - ROWS * ROW_H ) / 2; }

	// ---- state ----
	enum DragKind { DRAG_NONE, DRAG_LEVEL, DRAG_THUMB, DRAG_ARROW, DRAG_TRACK };

	Menu Window[ 2 ] = { { (uint) MENU_ENABLED, (char*) "", GoBackMenuHandler }, { (uint) MENU_ENABLED, 0, 0 } };
	vector<int> Visible[ SECTIONS ];       // indexes in Options
	int  Section = 0;                      // BACK: the Back row
	int  Selected[ SECTIONS + 1 ];         // index in Visible
	int  First[ SECTIONS + 1 ];            // first row on the screen
	bool OnSections = false;               // the keyboard is in the left column
	DragKind Drag = DRAG_NONE;
	int  DragDir = 0, DragGrab = 0;
	i64  DragNext = 0;

	map<string, string> Unsaved;
	i64  UnsavedTime = 0;
	bool SaveFailed = false;

	struct TextChoice { string text, label; };
	vector<TextChoice> Resolutions, Languages;

	// The resolution and the window mode: a choice waits a moment (one can go through the list), then the main loop
	// changes the mode and the window asks to keep it. Without a yes the old mode comes back; only a yes is saved.
	enum WindowMode { WINDOW_BORDERLESS, WINDOW_FULLSCREEN, WINDOW_NORMAL };
	struct VideoMode {
		int width, height, window;
		bool operator==( const VideoMode& m ) const { return width == m.width && height == m.height && window == m.window; }
	};
	enum VideoState { VIDEO_IDLE, VIDEO_WAITING, VIDEO_ASKING };
	VideoState Video = VIDEO_IDLE;
	VideoMode NewMode, OldMode;            // WAITING: NewMode is the choice; ASKING: NewMode is on the screen
	i64  VideoTime = 0;                    // WAITING: when it is changed; ASKING: when OldMode comes back
	bool IsYesSelected = false, IsAnswered = false, IsModeRefused = false;

	int  CountOf( int section ){ return section < SECTIONS ? (int) Visible[ section ].size() : 0; }
	int  MaxFirst(){ return max( 0, CountOf( Section ) - ROWS ); }
	bool HasBar(){ return MaxFirst() > 0; }
	const Option& OptionAt( int row ){ return Options[ Visible[ Section ][ row ] ]; }

	// ---- config.ini and the variables ----
	ConfigLine* FindLine( const char* key )
	{
		for( int i = 0; ConfigStructure[ i ].type; ++i )
			if( ConfigStructure[ i ].type == cfgString && ! _stricmp( ConfigStructure[ i ].name, key ) ) return &ConfigStructure[ i ];
		return nullptr;
	}
	const char* TextOf( const char* key )
	{
		ConfigLine* line = FindLine( key );
		const char* text = line ? ( (CfgParam*) line->value )->str : nullptr;
		return text ? text : "";
	}
	void SetText( const char* key, const char* text )
	{
		ConfigLine* line = FindLine( key );
		if( ! line || ! strcmp( TextOf( key ), text ) ) return;
		( (CfgParam*) line->value )->str = _strdup( text );
		Unsaved[ key ] = text;
		UnsavedTime = GetTickCountTh();
	}
	template<typename T> T& Variable( const char* key ){ return *(T*) ( (CfgParam*) FindLine( key )->value )->param; }

	bool BoolFromText( const char* key ) // as in ConfigLoad
	{
		ConfigLine* line = FindLine( key );
		return line && ( line->def == ON ? _stricmp( TextOf( key ), "off" ) != 0 : _stricmp( TextOf( key ), "on" ) == 0 );
	}

	// Read in many places while a hero is loaded (half of them once, half of them all the time):
	// a change waits in the text and is put into the variable between two games
	bool IsDelayed( const char* key ){ return is( string( key ), "panel", "potion", "RelixToScrolls" ); }

	// Forced while the blue background is off (SetupInventoryBackground)
	bool IsForced( const char* key ){ return is( string( key ), "InventoryBackgroundOldStyle", "InventoryTurnOffRedColorItems" ); }

	// The variable is not simply the value of the option: show and change only the text
	bool IsTextOnly( const Option& o ){ return o.when == AT_RESTART || IsDelayed( o.key ) || IsForced( o.key ); }

	void OnChanged( const Option& o )
	{
		const string key = o.key;
		if( key == "centeredpanels" ) SetupDisplayObjects();
		else if( key == "HudType" ) Hud_Apply();
		else if( key == "OriginalLightLevels" ) MakeLightTable();
		else if( key == "ScreenCenterUserShiftVertical" ) SetupViewShift();
		else if( key == "Vsync" ){
			if( IsFullScreen && ! BigWin && ! DDraw ) D3dReset(); // only the exclusive fullscreen mode has it
		}else if( key == "InventoryBackgroundColorBlue" || IsForced( o.key ) ){
			SetupInventoryBackground();
		}
	}

	// ---- resolution and window mode ----
	VideoMode CurrentMode(){ return { ScreenWidth, ScreenHeight, ! IsFullScreen ? WINDOW_NORMAL : BigWin ? WINDOW_BORDERLESS : WINDOW_FULLSCREEN }; }
	int WindowModeFromText() // as in GetUserParameters
	{
		const string text = TextOf( "fullscreen" );
		return ! _stricmp( text.c_str(), "on" ) ? WINDOW_FULLSCREEN
		     : ! _stricmp( text.c_str(), "win" ) || ! _stricmp( text.c_str(), "winon" ) ? WINDOW_BORDERLESS : WINDOW_NORMAL;
	}
	VideoMode ShownMode()
	{
		if( ! CanChangeVideoMode() ) return { atoi( TextOf( "screenwidth" ) ), atoi( TextOf( "screenheight" ) ), WindowModeFromText() };
		return Video == VIDEO_WAITING ? NewMode : CurrentMode();
	}
	void SaveMode( const VideoMode& mode )
	{
		SetText( "screenwidth", to_string( mode.width ).c_str() );
		SetText( "screenheight", to_string( mode.height ).c_str() );
		if( mode.window != WindowModeFromText() ) SetText( "fullscreen", fullscreenChoices[ mode.window ].text );
	}
	void ChooseMode( const VideoMode& mode )
	{
		if( ! CanChangeVideoMode() ){ SaveMode( mode ); return; } // after a restart
		NewMode = mode;
		Video = VIDEO_WAITING;
		VideoTime = GetTickCountTh() + 1000_ms;
		IsModeRefused = false;
	}
	bool SetMode( const VideoMode& mode ){ return ChangeVideoMode( mode.width, mode.height, mode.window != WINDOW_NORMAL, mode.window != WINDOW_FULLSCREEN ); }
	void Answer( bool isYes )
	{
		IsYesSelected = isYes;
		IsAnswered = true; // OptionsMenu_Update does the rest
		PlayGlobalSound( S_75_I_TITLEMOV );
	}
	ApplyTime WhenOf( const Option& o ){ return ( o.type == OT_RESOLUTION || o.type == OT_WINDOW ) && ! CanChangeVideoMode() ? AT_RESTART : o.when; }

	// ---- volumes ----
	int  VolumeLevel( int volume ){ return ( ( volume - VOL_MIN ) * PIPS + ( VOL_MAX - VOL_MIN ) / 2 ) / ( VOL_MAX - VOL_MIN ); }
	int  LevelVolume( int level ){ return VOL_MIN + ( VOL_MAX - VOL_MIN ) * level / PIPS; }
	enum { PICTURE_MIN = 30, PICTURE_MAX = 100 }; // gamma, contrast
	int  PictureLevel( int pos ){ return ( ( pos - PICTURE_MIN ) * PIPS + ( PICTURE_MAX - PICTURE_MIN ) / 2 ) / ( PICTURE_MAX - PICTURE_MIN ); }
	int  LevelPicture( int level ){ return PICTURE_MIN + ( PICTURE_MAX - PICTURE_MIN ) * level / PIPS; }

	// ---- one option: a position 0 ... CountOfPositions - 1 ----
	bool IsLevel( const Option& o ){ return o.type == OT_LEVEL || ( o.type >= OT_MUSIC && o.type <= OT_CONTRAST ); }

	const char* LockedReason( const Option& o )
	{
		if( ! strcmp( o.key, "HudType" ) ) return HudCompact_HasGfx() ? nullptr : "Needs the newest Sanctuary.mor.";
		switch( o.type ){
		case OT_MUSIC: case OT_AMBIENT: case OT_SOUND: return IsDirectSoundAllocated ? nullptr : "No sound device.";
		case OT_WALK:     return MaxCountOfPlayersInGame == 1 ? nullptr : "Only in single player.";
		case OT_LANGUAGE: return Languages.size() > 1 ? nullptr : "No language packs found.";
		default: return nullptr;
		}
	}
	int PositionCount( const Option& o )
	{
		switch( o.type ){
		case OT_BOOL: case OT_WALK: return 2;
		case OT_NUMBER:     return ( o.max - o.min ) / o.step + 1;
		case OT_CHOICE:     { int n = 0; while( o.choices[ n ].text ) ++n; return n; }
		case OT_RESOLUTION: return (int) Resolutions.size();
		case OT_WINDOW:     return WINDOW_NORMAL + 1;
		case OT_LANGUAGE:   return (int) Languages.size();
		case OT_LIGHTING:   return LIGHT_COUNT;
		default:            return PIPS + 1;
		}
	}
	int FindText( const vector<TextChoice>& list, const string& text )
	{
		for( size_t i = 0; i < list.size(); ++i ) if( ! _stricmp( list[ i ].text.c_str(), text.c_str() ) ) return (int) i;
		return 0;
	}
	int GetPosition( const Option& o )
	{
		int v = 0;
		switch( o.type ){
		case OT_BOOL:     return IsTextOnly( o ) ? BoolFromText( o.key ) : Variable<bool>( o.key );
		case OT_WALK:     return IsFastWalkEnabled != 0;
		case OT_LEVEL:    v = Variable<int>( o.key ); break;
		case OT_NUMBER:   v = ( Variable<int>( o.key ) - o.min ) / o.step; break;
		case OT_MUSIC:    v = VolumeLevel( GetOrSetMusicVolume( 1 ) ); break;
		case OT_AMBIENT:  v = VolumeLevel( GetOrSetAmbientVolume( 1 ) ); break;
		case OT_SOUND:    v = VolumeLevel( GetOrSetSoundVolume( 1 ) ); break;
		case OT_GAMMA:    v = PictureLevel( SetGammaByPos( 0 ) ); break;
		case OT_CONTRAST: v = PictureLevel( SetContrastByPos( 0 ) ); break;
		case OT_CHOICE:
			for( int i = 0; o.choices[ i ].text; ++i )
				if( IsTextOnly( o ) ? ! _stricmp( o.choices[ i ].text, TextOf( o.key ) ) : o.choices[ i ].value == Variable<int>( o.key ) ) return i;
			return 0;
		case OT_RESOLUTION: {
			const VideoMode mode = ShownMode();
			return FindText( Resolutions, to_string( mode.width ) + "x" + to_string( mode.height ) ); }
		case OT_WINDOW:     return ShownMode().window;
		case OT_LANGUAGE:   return FindText( Languages, TextOf( o.key ) );
		case OT_LIGHTING:
			return BoolFromText( "EnrichedLightUltra" ) ? LIGHT_ULTRA : BoolFromText( "EnrichedLightEnhanced" ) ? LIGHT_ENHANCED
			     : BoolFromText( "PixelLight" ) ? LIGHT_SMOOTH : LIGHT_CLASSIC;
		}
		LimitToRange( v, 0, PositionCount( o ) - 1 );
		return v;
	}
	string LabelAt( const Option& o, int pos )
	{
		switch( o.type ){
		case OT_BOOL: case OT_WALK: return pos ? "On" : "Off";
		case OT_NUMBER:
			if( ! strcmp( o.key, "RetroPixel" ) && ! pos ) return "Auto";
			return to_string( Variable<int>( o.key ) ); // may be outside min ... max
		case OT_CHOICE: case OT_WINDOW: return o.choices[ pos ].label;
		case OT_RESOLUTION: return Resolutions[ pos ].label;
		case OT_LANGUAGE:   return Languages[ pos ].label;
		case OT_LIGHTING:   return LightNames[ pos ];
		default:            return pos ? to_string( pos ) : "Off";
		}
	}
	string GetLabel( const Option& o ){ return LabelAt( o, GetPosition( o ) ); }

	void SetPosition( const Option& o, int pos )
	{
		if( LockedReason( o ) || pos < 0 || pos >= PositionCount( o ) || pos == GetPosition( o ) ) return;
		switch( o.type ){
		case OT_BOOL:
			SetText( o.key, pos ? "on" : "off" );
			if( ! IsTextOnly( o ) ) Variable<bool>( o.key ) = pos != 0;
			break;
		case OT_LEVEL:
			SetText( o.key, pos ? to_string( pos ).c_str() : "off" );
			Variable<int>( o.key ) = pos;
			break;
		case OT_NUMBER: {
			const int value = o.min + pos * o.step;
			SetText( o.key, to_string( value ).c_str() );
			Variable<int>( o.key ) = value;
			break; }
		case OT_CHOICE:
			SetText( o.key, o.choices[ pos ].text );
			if( ! IsTextOnly( o ) ) Variable<int>( o.key ) = o.choices[ pos ].value;
			break;
		case OT_WALK:
			IsFastWalkEnabled = pos;
			#ifndef NO_FASTWALK
			SRegSaveValue( "Hellfire", "Fast Walk", 0, IsFastWalkEnabled );
			#endif
			break;
		case OT_MUSIC:
			GetOrSetMusicVolume( LevelVolume( pos ) );
			if( ! pos ){ if( IsMusicEnabled ){ IsMusicEnabled = 0; StopMusic(); } }
			else if( ! IsMusicEnabled ){ IsMusicEnabled = 1; PlayMusic(); }
			break;
		case OT_AMBIENT:
			GetOrSetAmbientVolume( LevelVolume( pos ) );
			if( ! pos ){ if( IsAmbientEnabled ){ IsAmbientEnabled = 0; StopAmbient(); } }
			else if( ! IsAmbientEnabled ){ IsAmbientEnabled = 1; PlayAmbient(); }
			break;
		case OT_SOUND:
			GetOrSetSoundVolume( LevelVolume( pos ) );
			if( ! pos ){ if( IsSoundEnable ){ IsSoundEnable = 0; StopAllSounds(); } }
			else IsSoundEnable = 1;
			break;
		case OT_GAMMA:    SetGammaByPos( LevelPicture( pos ) ); break;
		case OT_CONTRAST: SetContrastByPos( LevelPicture( pos ) ); break;
		case OT_RESOLUTION: {
			const string& size = Resolutions[ pos ].text;
			VideoMode mode = ShownMode();
			mode.width = atoi( size.c_str() );
			mode.height = atoi( size.c_str() + size.find( 'x' ) + 1 );
			ChooseMode( mode );
			break; }
		case OT_WINDOW: {
			VideoMode mode = ShownMode();
			mode.window = pos;
			ChooseMode( mode );
			break; }
		case OT_LANGUAGE: SetText( o.key, Languages[ pos ].text.c_str() ); break;
		case OT_LIGHTING:
			SetText( "PixelLight", pos >= LIGHT_SMOOTH ? "on" : "off" );
			SetText( "EnrichedLightEnhanced", pos >= LIGHT_ENHANCED ? "on" : "off" );
			SetText( "EnrichedLightUltra", pos >= LIGHT_ULTRA ? "on" : "off" );
			break;
		}
		OnChanged( o );
		PlayGlobalSound( S_75_I_TITLEMOV );
	}
	void Step( const Option& o, int dir, bool isWrapping )
	{
		const int count = PositionCount( o );
		int pos = GetPosition( o ) + dir;
		if( isWrapping && ! IsLevel( o ) && o.type != OT_NUMBER ) pos = ( pos + count ) % count;
		SetPosition( o, pos );
	}

	// ---- lists made when the window opens ----
	void FillResolutions()
	{
		set<pair<int, int>> sizes = { { 800, 594 }, { 1056, 594 } }; // the smallest one and the one of a new config.ini
		DEVMODEA mode = {};
		mode.dmSize = sizeof( mode );
		for( DWORD i = 0; EnumDisplaySettingsA( nullptr, i, &mode ); ++i ){
			const int w = mode.dmPelsWidth, h = mode.dmPelsHeight;
			if( w >= 800 && h >= 594 && w <= 3840 && h <= 2160 && w > h ) sizes.insert( { w, h } );
		}
		const int w = atoi( TextOf( "screenwidth" ) ), h = atoi( TextOf( "screenheight" ) );
		if( w > 0 && h > 0 ) sizes.insert( { w, h } );
		sizes.insert( { ScreenWidth, ScreenHeight } );
		Resolutions.clear();
		for( auto& size : sizes ){
			const string text = to_string( size.first ) + "x" + to_string( size.second );
			Resolutions.push_back( { text, text } );
		}
	}

	bool IsPackHere( const char* name ) // the folders of OpenMPQ
	{
		if( GetFileAttributesA( name ) != INVALID_FILE_ATTRIBUTES ) return true;
		char path[ MAX_PATH ];
		const DWORD length = GetModuleFileNameA( HInstance, path, MAX_PATH );
		char* slash = length && length < MAX_PATH ? strrchr( path, '\\' ) : nullptr;
		if( ! slash ) return false;
		slash[ 1 ] = 0;
		return GetFileAttributesA( ( string( path ) + name ).c_str() ) != INVALID_FILE_ATTRIBUTES;
	}

	// A language needs its texts in TH_lang.mor and, if its letters are not in the English fonts, its font pack
	void FillLanguages()
	{
		static const struct { int language; const char* pack; } FontPacks[] = {
			{ LANG_RU, "TH4loc_rus.mor" }, { LANG_PT, "TH4loc_prt.mor" }, { LANG_FR, "TH4loc_prt.mor" }, { LANG_DE, "TH4loc_prt.mor" },
			{ LANG_NL, "TH4loc_prt.mor" }, { LANG_ES, "TH4loc_esp.mor" }, { LANG_PL, "TH4loc_pol.mor" }, { LANG_CHI, "TH4loc_chi.mor" },
			{ LANG_TR, "TH4loc_tur.mor" }, { LANG_KO, "TH4loc_kor.mor" }, { LANG_BG, "TH4loc_blg.mor" }, { LANG_UK, "TH4loc_blg.mor" },
			{ LANG_JA, "TH4loc_jpn.mor" }, { LANG_AR, "TH4loc_ara.mor" }, { LANG_HIN, "TH4loc_hin.mor" }, { LANG_CS, "TH4loc_cze.mor" },
			{ LANG_HR, "TH4loc_hrv.mor" },
		};
		Languages = { { to_string( (int) LANG_EN ), "English" } };
		char path[ MAX_PATH ];
		char* opened = nullptr;
		if( ! thlangMPQPtr ){ // opened at start only for a language that is not English
			if( ! IsPackHere( "TH_lang.mor" ) ) return;
			opened = OpenMPQ( path, "\\TH_lang.mor", InstallKey, 8850, 0 );
			if( ! opened ) return;
		}
		for( int i = 0; i < LANG_COUNT; ++i ){
			if( i == LANG_EN ) continue;
			bool isFontHere = true;
			for( auto& font : FontPacks ) if( font.language == i ) isFontHere = IsPackHere( font.pack );
			HANDLE file;
			if( ! isFontHere || ! File_Open( ( string( "lang\\" ) + LanguageNames[ i ] + ".dat" ).c_str(), &file, ONE_TRY ) ) continue;
			File_Close( file );
			string label = LanguageNames[ i ];
			label[ 0 ] = (char) toupper( label[ 0 ] );
			Languages.push_back( { to_string( i ), label } );
		}
		if( opened ) SFileCloseArchive( opened );
	}

	// ---- drawing: palette indexes; 192 ... 255 are the same in the palettes of all levels ----
	struct Font { int space, height, width; uchar widths[ 256 ]; vector<uchar> pixels; bool isLoaded; };
	Font Silver16, Gold16, Gold24;
	struct Sprite { int width, height; vector<uchar> pixels; };
	Sprite BarBack, BarArrows, BarThumb;
	bool IsArtLoaded = false;
	enum { CLEAR = 32 }; // the transparent colour of the font sheets
	enum { INK = 255 };  // never drawn here: marks the window for ItemOverlay

	// Colours of the font sheets (gold 176 ... 191, silver 224 ... 239) in the game's palette. The first four are
	// brighter than the original, which is made for the dark background of the main menu
	const uchar SectionColors[ 16 ]  = { 192, 192, 192, 193, 194, 195, 197, 198, 199, 200, 201, 202, 203, 204, 206, 207 };
	const uchar SelectedColors[ 16 ] = { 192, 192, 192, 192, 192, 192, 192, 192, 193, 195, 197, 199, 201, 202, 206, 207 };
	const uchar OptionColors[ 16 ]   = { 240, 240, 240, 240, 240, 240, 240, 242, 243, 244, 246, 247, 249, 251, 254, 0 };
	const uchar WarningColors[ 16 ]  = { 208, 208, 208, 208, 208, 208, 208, 210, 211, 212, 214, 215, 217, 219, 222, 0 };
	const uchar DimColors[ 16 ]      = { 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 0 };

	bool LoadPicture( const char* name, vector<uchar>& pixels, int& w, int& h )
	{
		w = h = 0;
		if( ! SBmpLoadImage( name, 0, 0, 0, &w, &h, 0 ) || w <= 0 || h <= 0 ) return false;
		pixels.resize( w * h );
		return SBmpLoadImage( name, 0, pixels.data(), w * h, 0, 0, 0 ) != 0;
	}
	void LoadFont( Font& font, const char* binName, const char* picture )
	{
		font.isLoaded = false;
		uchar header[ 258 ];
		HANDLE file;
		if( ! File_Open( binName, &file, ONE_TRY ) ) return;
		const bool isRead = File_GetSize( file, nullptr ) >= (int) sizeof( header ) && File_Read( file, header, sizeof( header ) );
		File_Close( file );
		int h;
		if( ! isRead || ! LoadPicture( picture, font.pixels, font.width, h ) ) return;
		font.space = header[ 0 ];
		font.height = header[ 1 ];
		for( int i = 0; i < 256; ++i ) font.widths[ i ] = (uchar) min( (int) header[ 2 + i ], font.width );
		font.isLoaded = font.height > 0 && h >= font.height * 256;
	}
	void LoadArt()
	{
		if( IsArtLoaded ) return;
		IsArtLoaded = true;
		LoadFont( Silver16, "ui_art\\font16.bin", "ui_art\\font16s.pcx" );
		LoadFont( Gold16,   "ui_art\\font16.bin", "ui_art\\font16g.pcx" );
		LoadFont( Gold24,   "ui_art\\font24.bin", "ui_art\\font24g.pcx" );
		if( ! LoadPicture( "ui_art\\sb_bg.pcx",    BarBack.pixels,   BarBack.width,   BarBack.height   ) ) BarBack.pixels.clear();
		if( ! LoadPicture( "ui_art\\sb_arrow.pcx", BarArrows.pixels, BarArrows.width, BarArrows.height ) ) BarArrows.pixels.clear();
		if( ! LoadPicture( "ui_art\\sb_thumb.pcx", BarThumb.pixels,  BarThumb.width,  BarThumb.height  ) ) BarThumb.pixels.clear();
	}

	uchar* Pixel( int x, int y ){ return &WorkingSurface[ Screen_LeftBorder + x ] + YOffsetHashTable[ Screen_TopBorder + y ]; }

	void FillRow( int x, int y, int w, uchar color )
	{
		uchar* row = Pixel( x, y );
		memset( row, color, w );
		// no light, occluded sprites or tint of the world over it
		if( LightSurface ) memset( LightSurface + ( row - WorkingSurface ), 0, w );
		AlphaOverlayClearRow( row, w );
		TintClearRow( row, w );
	}
	void Fill( int x, int y, int w, int h, uchar color ){ for( int i = 0; i < h; ++i ) FillRow( x, y + i, w, color ); }

	int TextWidth( const Font& font, const char* text )
	{
		int w = 0;
		for( ; *text; ++text ){ const uchar c = *text; w += c != ' ' && font.widths[ c ] ? font.widths[ c ] : font.space; }
		return w;
	}
	void DrawString( const Font& font, const uchar* colors, int x, int y, const char* text ) // y: top
	{
		if( ! font.isLoaded ) return;
		for( ; *text; ++text ){
			const uchar c = *text;
			const int w = c == ' ' ? 0 : font.widths[ c ];
			for( int row = 0; w && row < font.height; ++row ){
				const uchar* from = &font.pixels[ ( c * font.height + row ) * font.width ];
				uchar* to = Pixel( x, y + row );
				for( int i = 0; i < w; ++i ){
					const uchar color = from[ i ];
					if( ( color >= 176 && color < 192 ) || ( color >= 224 && color < 240 ) ) to[ i ] = colors[ color & 15 ];
				}
			}
			x += w ? w : font.space;
		}
	}
	// part of the scrollbar's art: menu palette + 16 is the same colour in the game, 239 is black, 255 is outside
	void DrawBarArt( const Sprite& art, int x, int y, int w, int h, int fromRow )
	{
		if( art.pixels.empty() ) return;
		for( int row = 0; row < h; ++row ){
			const uchar* from = &art.pixels[ ( ( fromRow + row ) % art.height ) * art.width ];
			uchar* to = Pixel( x, y + row );
			for( int i = 0; i < w && i < art.width; ++i )
				if( from[ i ] != 255 ) to[ i ] = from[ i ] >= 239 ? 0 : from[ i ] + 16;
		}
	}
	void DrawCel( char* cel, int x, int y, int frame ){ Surface_DrawCEL( Screen_LeftBorder + x, Screen_TopBorder + y, cel, frame, 12 ); } // y: bottom

	void DrawFrame( const Layout& l )
	{
		Fill( l.x + 3, l.inside + 2, BOX_W + 6, l.y - l.inside - 2, 0 );
		const int top = l.y - BOX_H, right = l.x + BOX_W;
		for( int x = l.x + 8; x < right - 8; x += 12 ){
			DrawCel( TextSlidCELPtr, x, top, 5 );
			DrawCel( TextSlidCELPtr, x, l.y, 7 );
		}
		DrawCel( TextSlidCELPtr, right - 10, top, 5 );
		DrawCel( TextSlidCELPtr, right - 10, l.y, 7 );
		for( int y = top + 12; y < l.y; y += 12 ){
			DrawCel( TextSlidCELPtr, l.x, y, 6 );
			DrawCel( TextSlidCELPtr, right, y, 8 );
		}
		DrawCel( TextSlidCELPtr, l.x, l.y - 11, 6 );
		DrawCel( TextSlidCELPtr, right, l.y - 11, 8 );
		DrawCel( TextSlidCELPtr, l.x, top, 1 );
		DrawCel( TextSlidCELPtr, l.x, l.y, 2 );
		DrawCel( TextSlidCELPtr, right, l.y, 3 );
		DrawCel( TextSlidCELPtr, right, top, 4 );
		for( int y = l.inside + 1; y < l.separator; ++y ){
			uchar* p = Pixel( l.split - 1, y );
			p[ 0 ] = 201; p[ 1 ] = 203; p[ 2 ] = 223;
		}
		memset( Pixel( l.x + 3, l.separator - 1 ), 203, BOX_W + 3 );
		memset( Pixel( l.x + 3, l.separator     ), 197, BOX_W + 3 );
		memset( Pixel( l.x + 3, l.separator + 1 ), 207, BOX_W + 3 );
	}

	// ---- scrollbar ----
	struct Bar { int x, top, bottom, trackTop, trackHeight, thumb; }; // thumb: its top
	Bar GetBar( const Layout& l )
	{
		Bar b;
		b.x = l.x + BOX_W - 19;
		b.top = l.inside + 3;
		b.bottom = l.separator - 1;
		b.trackTop = b.top + ARROW_H;
		b.trackHeight = b.bottom - ARROW_H - b.trackTop;
		b.thumb = b.trackTop + ( MaxFirst() ? ( b.trackHeight - THUMB_H ) * First[ Section ] / MaxFirst() : 0 );
		return b;
	}
	void DrawBar( const Layout& l )
	{
		const Bar b = GetBar( l );
		const bool isOver = CursorX >= b.x && CursorX < b.x + BAR_W;
		DrawBarArt( BarBack, b.x, b.top, BAR_W, b.bottom - b.top, 0 );
		DrawBarArt( BarArrows, b.x, b.top, BAR_W, ARROW_H, Drag == DRAG_ARROW && DragDir < 0 && isOver ? 0 : ARROW_H );
		DrawBarArt( BarArrows, b.x, b.bottom - ARROW_H, BAR_W, ARROW_H, Drag == DRAG_ARROW && DragDir > 0 && isOver ? ARROW_H * 2 : ARROW_H * 3 );
		DrawBarArt( BarThumb, b.x + 3, b.thumb, THUMB_W, THUMB_H, 0 );
	}
	void ScrollTo( int first )
	{
		LimitToRange( first, 0, MaxFirst() );
		First[ Section ] = first;
		LimitToRange( Selected[ Section ], first, first + ROWS - 1 ); // the description is about a visible option
	}
	void ShowSelected()
	{
		const int selected = Selected[ Section ];
		if( selected < First[ Section ] ) ScrollTo( selected );
		else if( selected >= First[ Section ] + ROWS ) ScrollTo( selected - ROWS + 1 );
	}

	// ---- mouse ----
	bool IsInWindow( const Layout& l ){ return CursorX >= l.x && CursorX < l.x + BOX_W + 12 && CursorY >= l.top - 11 && CursorY <= l.y; }
	int SectionUnderCursor( const Layout& l ) // -1: none
	{
		if( CursorX < l.x + 3 || CursorX >= l.split - 1 || CursorY < SectionsTop( l ) ) return -1;
		const int i = ( CursorY - SectionsTop( l ) ) / SECTION_H;
		return i <= BACK ? i : -1;
	}
	int RowUnderCursor( const Layout& l )
	{
		if( Section == BACK || CursorX <= l.split + 1 || CursorX >= l.x + VALUE_RIGHT + 22 || CursorY < RowsTop( l ) ) return -1;
		const int i = ( CursorY - RowsTop( l ) ) / ROW_H;
		return i < ROWS && First[ Section ] + i < CountOf( Section ) ? First[ Section ] + i : -1;
	}
	int LevelUnderCursor( const Layout& l )
	{
		int level = CursorX - ( l.x + VALUE_RIGHT - PIPS_LEFT );
		level = level < 0 ? 0 : level / PIP_W + 1;
		return min( level, (int) PIPS );
	}

	void SelectSection( int section )
	{
		if( section == Section ) return;
		Section = section;
		PlayGlobalSound( S_75_I_TITLEMOV );
	}
	void Close()
	{
		if( Video == VIDEO_WAITING ){ VideoTime = 0; return; } // first the mode that was just chosen
		PlayGlobalSound( S_75_I_TITLEMOV );
		SelectMainMenu();
	}

	// ---- the question about the new mode ----
	enum { ASK_W = 300, ASK_H = 88, ANSWER_W = 80 };
	int AskLeft( const Layout& l ){ return l.x + ( BOX_W + 12 - ASK_W ) / 2; }
	int AskTop( const Layout& l ){ return l.inside + ( l.y - l.inside - ASK_H ) / 2; }
	int AnswerLeft( const Layout& l, bool isYes ){ return AskLeft( l ) + ( isYes ? 50 : ASK_W - 50 - ANSWER_W ); }
	int AnswerUnderCursor( const Layout& l ) // 1: yes, 0: no, -1: none
	{
		if( CursorY < AskTop( l ) + 52 || CursorY >= AskTop( l ) + 78 ) return -1;
		for( int isYes = 0; isYes < 2; ++isYes )
			if( CursorX >= AnswerLeft( l, isYes ) && CursorX < AnswerLeft( l, isYes ) + ANSWER_W ) return isYes;
		return -1;
	}
	void DrawQuestion( const Layout& l, int pentagram )
	{
		const int x = AskLeft( l ), y = AskTop( l );
		const uchar edge[] = { 201, 197, 207 };
		for( int i = 0; i < (int) countof( edge ); ++i ) Fill( x + i, y + i, ASK_W - i * 2, ASK_H - i * 2, edge[ i ] );
		Fill( x + 3, y + 3, ASK_W - 6, ASK_H - 6, 0 );
		const int seconds = (int) max( (i64) 0, ( VideoTime - GetTickCountTh() + 1000_ms - 1 ) / 1000_ms );
		const char* question = "Keep this display mode?";
		const string rest = "The old one returns in " + to_string( seconds );
		DrawString( Gold16, SelectedColors, x + ( ASK_W - TextWidth( Gold16, question ) ) / 2, y + 10, question );
		DrawString( Silver16, OptionColors, x + ( ASK_W - TextWidth( Silver16, rest.c_str() ) ) / 2, y + 28, rest.c_str() );
		for( int isYes = 0; isYes < 2; ++isYes ){
			const char* text = isYes ? "Yes" : "No";
			const int left = AnswerLeft( l, isYes ) + ( ANSWER_W - TextWidth( Gold16, text ) ) / 2;
			const bool isSelected = ( isYes != 0 ) == IsYesSelected;
			DrawString( Gold16, isSelected ? SelectedColors : SectionColors, left, y + 57, text );
			if( isSelected ) DrawCel( PentSpn2CELPtr, left - 19, y + 70, pentagram );
		}
	}

	void ScrollStep() // the arrow or the track is held
	{
		const Layout l = GetLayout();
		const Bar b = GetBar( l );
		if( Drag == DRAG_ARROW ){
			const int arrow = DragDir < 0 ? b.top : b.bottom - ARROW_H;
			if( CursorX >= b.x && CursorX < b.x + BAR_W && CursorY >= arrow && CursorY < arrow + ARROW_H ) ScrollTo( First[ Section ] + DragDir );
		}else{ // until the thumb gets to the cursor
			if( DragDir < 0 ? CursorY < b.thumb : CursorY >= b.thumb + THUMB_H ) ScrollTo( First[ Section ] + DragDir * ( ROWS - 1 ) );
		}
	}
	void Tick()
	{
		const i64 now = GetTickCountTh(); // (this timer doesn't affect gameplay)
		if( ( Drag == DRAG_ARROW || Drag == DRAG_TRACK ) && now >= DragNext ){
			ScrollStep();
			DragNext = now + ( Drag == DRAG_ARROW ? 60_ms : 150_ms );
		}
		if( ! Unsaved.empty() && Drag == DRAG_NONE && now - UnsavedTime > 300_ms ) OptionsMenu_SaveNow();
	}
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_Open()
{
	LoadArt();
	for( auto& list : Visible ) list.clear();
	for( int i = 0; i < (int) countof( Options ); ++i )
		if( ! *Options[ i ].key || FindLine( Options[ i ].key ) ) Visible[ Options[ i ].section ].push_back( i );
	FillResolutions();
	FillLanguages();
	if( Section == BACK ) Section = 0;
	OnSections = false;
	Drag = DRAG_NONE;
	IsModeRefused = false;
	Menu_SetupMenuWindow( Window, 0 );
}

//----- (thmod) -----------------------------------------------------------
bool OptionsMenu_IsOpen()
{
	return CurrentMenuWindowPtr == Window;
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_Update()
{
	if( Video == VIDEO_IDLE ) return;
	const i64 now = GetTickCountTh();
	if( Video == VIDEO_WAITING ){
		if( ! OptionsMenu_IsOpen() || NewMode == CurrentMode() ){ Video = VIDEO_IDLE; return; }
		if( now < VideoTime ) return;
		OldMode = CurrentMode();
		if( SetMode( NewMode ) ){
			Video = VIDEO_ASKING;
			VideoTime = GetTickCountTh() + 15000_ms;
			IsYesSelected = IsAnswered = false;
		}else{
			Video = VIDEO_IDLE;
			IsModeRefused = true;
			SetMode( OldMode );
		}
		return;
	}
	const bool isYes = IsAnswered && IsYesSelected;
	if( ! IsAnswered && now < VideoTime && OptionsMenu_IsOpen() ) return;
	Video = VIDEO_IDLE;
	if( isYes ) SaveMode( NewMode );
	else SetMode( OldMode );
	OptionsMenu_SaveNow();
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_SaveNow()
{
	if( Unsaved.empty() ) return;
	SaveFailed = false;
	for( auto& change : Unsaved ) if( ! ConfigFile_SetValue( change.first.c_str(), change.second.c_str() ) ) SaveFailed = true;
	Unsaved.clear();
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_ApplyOnLoad()
{
	for( const Option& o : Options )
		if( IsDelayed( o.key ) && FindLine( o.key ) ) Variable<bool>( o.key ) = BoolFromText( o.key );
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_Free()
{
	OptionsMenu_SaveNow();
	if( Video == VIDEO_ASKING ) SetMode( OldMode ); // the game ended before the answer
	Video = VIDEO_IDLE;
	Silver16 = Gold16 = Gold24 = Font();
	BarBack = BarArrows = BarThumb = Sprite();
	IsArtLoaded = false;
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_Draw()
{
	if( MouseButtonPressed != MBP_1_LEFT ) Drag = DRAG_NONE; // released outside the window
	Tick();
	static i64 lastFrame = 0;
	static int frame = 0; // of the pentagrams
	const i64 now = GetTickCountTh();
	if( IsMainDraw && now - lastFrame > 25_ms ){ ++frame; lastFrame = now; }

	const Layout l = GetLayout();
	const int logoY = 102 + ( ScreenHeight - GUI_Height ) / 2 - TITLE_UP;
	ItemOverlay_QueueDimRect( ( ScreenWidth - 430 ) / 2, logoY - 99, 430 + 21, 100, 1.0f ); // above the item icons, see Menu_Draw
	ItemOverlay_SnapshotDimRect();
	Menu_DrawLogo( logoY );

	// The icons are drawn over every pixel that did not change since the snapshot: with INK all of them change
	const DisplayObject box = { l.x, l.top - 11, BOX_W + 12, BOX_H + 12, l.y + 1, l.x + BOX_W + 12 };
	Fill( l.x + 3, l.inside + 2, BOX_W + 6, l.y - l.inside - 2, INK );
	ItemOverlay_QueueDimRect( box.Left, box.Top, box.Width, box.Heigth, 1.0f );
	ItemOverlay_SnapshotDimRect();
	HeatMask_AddUiRect( box );
	DrawFrame( l );
	const int pentagram = frame % 8 + 1;

	const int sectionsTop = SectionsTop( l );
	for( int i = 0; i <= BACK; ++i ){
		const int y = sectionsTop + i * SECTION_H;
		DrawString( Gold24, i == Section ? SelectedColors : SectionColors, l.x + 32, y, i == BACK ? "Back" : SectionNames[ i ] );
		if( i == Section ) DrawCel( PentSpn2CELPtr, l.x + 13, y + 19, pentagram );
	}

	const int right = l.x + VALUE_RIGHT, rowsTop = RowsTop( l );
	for( int row = 0; row < ROWS && First[ Section ] + row < CountOf( Section ); ++row ){
		const int index = First[ Section ] + row, y = rowsTop + row * ROW_H;
		const Option& o = OptionAt( index );
		const bool isSelected = index == Selected[ Section ] && ! OnSections, isLocked = LockedReason( o ) != nullptr;
		if( isLocked )        DrawString( Silver16, DimColors, l.split + 32, y, o.name );
		else if( isSelected ) DrawString( Gold16, SelectedColors, l.split + 32, y, o.name );
		else                  DrawString( Silver16, OptionColors, l.split + 32, y, o.name );
		const string label = GetLabel( o );
		if( IsLevel( o ) ){
			const int level = GetPosition( o );
			for( int i = 0; i < PIPS; ++i )
				for( int py = 0; py < 7; ++py ) memset( Pixel( right - PIPS_LEFT + i * PIP_W + 1, y + 5 + py ), i < level ? 199 : 206, PIP_W - 3 );
		}
		if( isLocked || label == "Off" ) DrawString( Silver16, DimColors, right - TextWidth( Silver16, label.c_str() ), y, label.c_str() );
		else                             DrawString( Gold16, SelectedColors, right - TextWidth( Gold16, label.c_str() ), y, label.c_str() );
		if( isSelected ){
			DrawCel( PentSpn2CELPtr, l.split + 13, y + 13, pentagram );
			DrawCel( PentSpn2CELPtr, right + 7, y + 13, pentagram );
		}
	}
	if( HasBar() ) DrawBar( l );

	const char* first = ""; const char* second = ""; bool isWarning = false;
	if( Section < SECTIONS && CountOf( Section ) && ! OnSections ){
		const Option& o = OptionAt( Selected[ Section ] );
		first = o.description;
		second = LockedReason( o );
		if( ! second ){
			const ApplyTime when = WhenOf( o );
			isWarning = when != AT_ONCE;
			second = when == AT_RESTART ? "Takes effect after you restart the game."
			       : when == AT_LOAD    ? "Takes effect the next time you load a hero."
			       : Video == VIDEO_WAITING && ( o.type == OT_RESOLUTION || o.type == OT_WINDOW ) ? "Changes in a moment..." : "Left / Right: change";
		}
	}else if( Section < SECTIONS ) first = "Up / Down: section     Right: options";
	if( IsModeRefused ){ second = "This display mode does not work here. The old one was kept."; isWarning = true; }
	if( SaveFailed ){ second = "Could not save config.ini. The change is lost when you leave the game."; isWarning = true; }
	const int middle = l.x + ( BOX_W + 12 ) / 2;
	DrawString( Silver16, OptionColors, middle - TextWidth( Silver16, first ) / 2, l.separator + 6, first );
	DrawString( Silver16, isWarning ? WarningColors : OptionColors, middle - TextWidth( Silver16, second ) / 2, l.separator + 24, second );
	if( Video == VIDEO_ASKING ) DrawQuestion( l, pentagram );
}

//----- (thmod) -----------------------------------------------------------
int OptionsMenu_Key( int key )
{
	if( Video == VIDEO_ASKING ){
		switch( key ){
		case VK_ESCAPE: Answer( false ); break;
		case VK_RETURN: Answer( IsYesSelected ); break;
		case VK_LEFT: case VK_RIGHT: case VK_TAB:
			IsYesSelected = ! IsYesSelected;
			PlayGlobalSound( S_75_I_TITLEMOV );
			break;
		}
		return 1;
	}
	const int count = CountOf( Section );
	int& selected = Selected[ Section ];
	const int old = selected;
	switch( key ){
	case VK_ESCAPE:
		Close();
		return 1;
	case VK_TAB: {
		const int dir = GetAsyncKeyState( VK_SHIFT ) < 0 ? SECTIONS - 1 : 1;
		SelectSection( Section == BACK ? 0 : ( Section + dir ) % SECTIONS );
		OnSections = false;
		return 1; }
	}
	if( OnSections || Section == BACK ){
		switch( key ){
		case VK_UP:    SelectSection( Section > 0 ? Section - 1 : (int) BACK ); break;
		case VK_DOWN:  SelectSection( Section < BACK ? Section + 1 : 0 ); break;
		case VK_RIGHT: case VK_RETURN:
			if( Section == BACK ){ if( key == VK_RETURN ) Close(); return 1; }
			OnSections = false;
			PlayGlobalSound( S_75_I_TITLEMOV );
			break;
		}
		if( Section == BACK ) OnSections = true;
		return 1;
	}
	if( ! count ) return 1;
	switch( key ){
	case VK_UP:
		if( ! selected ){ OnSections = true; PlayGlobalSound( S_75_I_TITLEMOV ); return 1; } // the way to the sections on a gamepad
		--selected;
		break;
	case VK_DOWN:   ++selected; break;
	case VK_PRIOR:  selected -= ROWS - 1; break;
	case VK_NEXT:   selected += ROWS - 1; break;
	case VK_HOME:   selected = 0; break;
	case VK_END:    selected = count - 1; break;
	case VK_LEFT:   Step( OptionAt( selected ), -1, true ); break;
	case VK_RIGHT:  Step( OptionAt( selected ), 1, true ); break;
	case VK_RETURN:
		if( Video == VIDEO_WAITING && WhenOf( OptionAt( selected ) ) == AT_ONCE && is( OptionAt( selected ).type, OT_RESOLUTION, OT_WINDOW ) ) VideoTime = 0; // now
		else Step( OptionAt( selected ), 1, true );
		break;
	default: return 1;
	}
	LimitToRange( selected, 0, count - 1 );
	if( selected != old ) PlayGlobalSound( S_75_I_TITLEMOV );
	ShowSelected();
	return 1;
}

//----- (thmod) -----------------------------------------------------------
int OptionsMenu_MouseButton( bool isDown )
{
	if( ! isDown ){
		const bool wasDragging = Drag != DRAG_NONE;
		Drag = DRAG_NONE;
		return wasDragging;
	}
	const Layout l = GetLayout();
	if( Video == VIDEO_ASKING ){
		const int answer = AnswerUnderCursor( l );
		if( answer >= 0 ) Answer( answer != 0 );
		return 1;
	}
	if( ! IsInWindow( l ) ) return 1; // nothing under the window reacts while it is open
	const int section = SectionUnderCursor( l );
	if( section == BACK ){ Close(); return 1; }
	if( section >= 0 ){ SelectSection( section ); OnSections = false; return 1; }

	const Bar b = GetBar( l );
	if( HasBar() && CursorX >= b.x && CursorX < b.x + BAR_W && CursorY >= b.top && CursorY < b.bottom ){
		DragNext = GetTickCountTh() + 350_ms;
		if( CursorY < b.trackTop || CursorY >= b.bottom - ARROW_H ){
			Drag = DRAG_ARROW;
			DragDir = CursorY < b.trackTop ? -1 : 1;
			PlayGlobalSound( S_75_I_TITLEMOV );
			ScrollStep();
		}else if( CursorY >= b.thumb && CursorY < b.thumb + THUMB_H ){
			Drag = DRAG_THUMB;
			DragGrab = CursorY - b.thumb;
		}else{
			Drag = DRAG_TRACK;
			DragDir = CursorY < b.thumb ? -1 : 1;
			ScrollStep();
		}
		return 1;
	}

	const int row = RowUnderCursor( l );
	if( row < 0 ) return 1;
	Selected[ Section ] = row;
	OnSections = false;
	const Option& o = OptionAt( row );
	const int right = l.x + VALUE_RIGHT;
	if( IsLevel( o ) ){
		if( CursorX >= right - PIPS_LEFT - 12 && ! LockedReason( o ) ){
			Drag = DRAG_LEVEL;
			SetPosition( o, LevelUnderCursor( l ) );
		}
	}else if( PositionCount( o ) == 2 ){
		Step( o, 1, true ); // on / off: anywhere in the row
	}else{ // the left half of the value: back, the right half: forward
		// The halves of the widest value, not of the shown one: else the middle moves with every click, and clicks
		// at one place can go to and fro between two values and never reach the third.
		int width = 40;
		for( int i = 0, n = PositionCount( o ); i < n; ++i ) width = max( width, TextWidth( Gold16, LabelAt( o, i ).c_str() ) );
		const int half = width / 2;
		if( CursorX >= right - half * 2 - 8 ) Step( o, CursorX < right - half ? -1 : 1, true );
	}
	return 1;
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_MouseMove()
{
	static int oldX = -1, oldY = -1;
	if( CursorX == oldX && CursorY == oldY ) return;
	oldX = CursorX; oldY = CursorY;
	const Layout l = GetLayout();
	if( Video == VIDEO_ASKING ){
		const int answer = AnswerUnderCursor( l );
		if( answer >= 0 ) IsYesSelected = answer != 0;
		return;
	}
	if( Drag == DRAG_LEVEL ){
		SetPosition( OptionAt( Selected[ Section ] ), LevelUnderCursor( l ) );
	}else if( Drag == DRAG_THUMB ){
		const Bar b = GetBar( l );
		const int room = b.trackHeight - THUMB_H;
		ScrollTo( ( ( CursorY - DragGrab - b.trackTop ) * MaxFirst() + room / 2 ) / room );
	}else if( Drag == DRAG_NONE && IsInWindow( l ) ){
		const int row = RowUnderCursor( l );
		if( row >= 0 ){ Selected[ Section ] = row; OnSections = false; }
	}
}

//----- (thmod) -----------------------------------------------------------
void OptionsMenu_Wheel( int delta )
{
	if( ! HasBar() || ! delta || Drag != DRAG_NONE || Video == VIDEO_ASKING ) return;
	ScrollTo( First[ Section ] + ( delta > 0 ? -3 : 3 ) );
	const int row = RowUnderCursor( GetLayout() );
	if( row >= 0 ) Selected[ Section ] = row;
}
