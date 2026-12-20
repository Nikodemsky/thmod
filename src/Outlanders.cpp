#include "stdafx.h"
#include "MenuPortrait.h"

// (thmod) OUTLANDERS ---------------------------------------------------------------------
//
// "Outlanders" is a seventh entry on the Choose Class screen. It is NOT a class of the
// engine: every Outlander is an existing subclass (Guardian, Elementalist, Executioner...)
// plus the trait and/or game changer that used to turn it into its own hero (Pistoleer,
// Mamluk, Night Kin...). The engine keeps seeing that subclass, so items, perks, sprites,
// frame tables and saves work exactly as before.
//
// What changes is where the defining trait / game changer comes from:
//
//  * The Outlander id is stored in the upper bits of the hero's Specialization byte
//    (OUTLANDER_SPEC_SHIFT, see funcs.h). The low bits keep the real specialization, which
//    Crupellarius (Murmillo) and Scissor (Secutor) still need. That byte is already in the
//    save file and in the multiplayer player info, so no format changes.
//  * The defining trait is IMPLICIT: HasTrait / CurTrait / SaveInfoHasTrait (funcs.h)
//    answer true for it without it taking one of the four trait slots.
//  * The defining game changer is a real bit in GameChanger, set by OutlanderApplyGc at
//    every step of hero creation that could have cleared it.
//
// Old heroes (trait in a slot, game changer picked on the GC screen) keep working
// untouched: they simply have no Outlander id.
//
// The ids below are SAVED. Never reorder or reuse them; append new ones before OL_COUNT.
// The list on screen is sorted by name, so the id order does not matter for display.

struct OutlanderDef
{
	const char*           name;
	PLAYER_CLASS          cls;
	PLAYER_SUBLASS        sub;
	PLAYER_SPECIALIZATION spec;     // real specialization (only Murmillo / Secutor need one)
	TraitId               trait;    // implicit trait, NoTrait if none
	GAME_CHANGER          gc;       // game changer that is always on, GC_0_CONTINUE if none
	bool                  spOnly;   // hidden in multiplayer
};

static const OutlanderDef OutlanderTable[ OL_COUNT ] = {
	/* OL_0_NONE            */ { "",                PC_0_WARRIOR, PSC_WARRIOR_WARRIOR,      PSCL_NO_SPECIALIZATION,          TraitId::NoTrait,      GC_0_CONTINUE,          false },
	/* OL_1_BARBARIAN       */ { "Barbarian",       PC_5_SAVAGE,  PSC_SAVAGE_SAVAGE,        PSCL_NO_SPECIALIZATION,          TraitId::Barbarian,    GC_0_CONTINUE,          false },
	/* OL_2_CRUPELLARIUS    */ { "Crupellarius",    PC_5_SAVAGE,  PSC_SAVAGE_GLADIATOR,     PSCL_SAVAGE_GLADIATOR_MURMILLO,  TraitId::Crupellarius, GC_0_CONTINUE,          false },
	/* OL_3_DEVASTATOR      */ { "Devastator",      PC_0_WARRIOR, PSC_WARRIOR_INQUISITOR,   PSCL_NO_SPECIALIZATION,          TraitId::Devastator,   GC_0_CONTINUE,          false },
	/* OL_4_ENCLAVE_SOLDIER */ { "Enclave Soldier", PC_0_WARRIOR, PSC_WARRIOR_GUARDIAN,     PSCL_NO_SPECIALIZATION,          TraitId::Pistoleer,    GC_29_ENCLAVE_SOLDIER,  false },
	/* OL_5_FECHTMEISTER    */ { "Fechtmeister",    PC_0_WARRIOR, PSC_WARRIOR_WARRIOR,      PSCL_NO_SPECIALIZATION,          TraitId::Fechtmeister, GC_0_CONTINUE,          false },
	/* OL_6_HYDRAMANCER     */ { "Hydramancer",     PC_2_MAGE,    PSC_MAGE_WARLOCK,         PSCL_NO_SPECIALIZATION,          TraitId::Hydramancer,  GC_0_CONTINUE,          false },
	/* OL_7_MAMLUK          */ { "Mamluk",          PC_2_MAGE,    PSC_MAGE_ELEMENTALIST,    PSCL_NO_SPECIALIZATION,          TraitId::Mamluk,       GC_0_CONTINUE,          false },
	/* OL_8_NIGHT_KIN       */ { "Night Kin",       PC_5_SAVAGE,  PSC_SAVAGE_EXECUTIONER,   PSCL_NO_SPECIALIZATION,          TraitId::NoTrait,      GC_9_NIGHT_KIN,         false },
	/* OL_9_PALADIN         */ { "Paladin",         PC_0_WARRIOR, PSC_WARRIOR_TEMPLAR,      PSCL_NO_SPECIALIZATION,          TraitId::Paladin,      GC_0_CONTINUE,          false },
	/* OL_10_PISTOLEER      */ { "Pistoleer",       PC_0_WARRIOR, PSC_WARRIOR_GUARDIAN,     PSCL_NO_SPECIALIZATION,          TraitId::Pistoleer,    GC_0_CONTINUE,          false },
	/* OL_11_PSION          */ { "Psion",           PC_2_MAGE,    PSC_MAGE_MAGE,            PSCL_NO_SPECIALIZATION,          TraitId::Psion,        GC_0_CONTINUE,          false },
	/* OL_12_RANGER         */ { "Ranger",          PC_0_WARRIOR, PSC_WARRIOR_WARRIOR,      PSCL_NO_SPECIALIZATION,          TraitId::Ranger,       GC_0_CONTINUE,          false },
	/* OL_13_SCISSOR        */ { "Scissor",         PC_5_SAVAGE,  PSC_SAVAGE_GLADIATOR,     PSCL_SAVAGE_GLADIATOR_SECUTOR,   TraitId::Scissor,      GC_0_CONTINUE,          false },
	/* OL_14_SUPER_MUTANT   */ { "Super Mutant",    PC_0_WARRIOR, PSC_WARRIOR_GUARDIAN,     PSCL_NO_SPECIALIZATION,          TraitId::Pistoleer,    GC_28_SUPERMUTANT,      false },
	/* OL_15_TERMINATOR     */ { "Terminator",      PC_0_WARRIOR, PSC_WARRIOR_GUARDIAN,     PSCL_NO_SPECIALIZATION,          TraitId::Pistoleer,    GC_27_TERMINATOR,       false },
	/* OL_16_THIEF          */ { "Thief",           PC_1_ARCHER,  PSC_ARCHER_SHARPSHOOTER,  PSCL_NO_SPECIALIZATION,          TraitId::Thief,        GC_0_CONTINUE,          true  },
	/* OL_17_WARLORD        */ { "Warlord",         PC_0_WARRIOR, PSC_WARRIOR_INQUISITOR,   PSCL_NO_SPECIALIZATION,          TraitId::Warlord,      GC_0_CONTINUE,          false },
	/* OL_18_SIEGEMASTER    */ { "Siegemaster",     PC_0_WARRIOR, PSC_WARRIOR_GUARDIAN,     PSCL_NO_SPECIALIZATION,          TraitId::Siegemaster,  GC_0_CONTINUE,          true  }, // (thmod, mechanics) SP only like the trait
};

// (thmod) Siegemaster is temporarily left off the Outlander list. Existing Siegemaster heroes
// still load and play; set to true to offer it again on hero creation.
static constexpr bool OUTLANDER_SHOW_SIEGEMASTER = false;

uchar SelectedOutlander = OL_0_NONE;

//----- (thmod) ---------------------------------------------------------------
static const OutlanderDef& OutlanderDefOf( int id )
{
	return OutlanderTable[ ( id > OL_0_NONE && id < OL_COUNT ) ? id : OL_0_NONE ];
}

//----- (thmod) ---------------------------------------------------------------
TraitId OutlanderTraitOf( int specializationId )
{
	return OutlanderDefOf( OutlanderOf( specializationId ) ).trait;
}

//----- (thmod) ---------------------------------------------------------------
GAME_CHANGER OutlanderGcOf( int specializationId )
{
	return OutlanderDefOf( OutlanderOf( specializationId ) ).gc;
}

//----- (thmod) ---------------------------------------------------------------
const char* GetOutlanderName( int id )
{
	return LMenu( OutlanderDefOf( id ).name );
}

//----- (thmod) ---------------------------------------------------------------
// Traits that belong to an Outlander. They are taken off the ordinary trait list, so the
// same hero cannot be built twice, once with a slot spent on the trait and once without.
bool IsOutlanderTrait( TraitId trait )
{
	if( trait == TraitId::NoTrait ) return false;
	for( int id = OL_0_NONE + 1; id < OL_COUNT; ++id ){
		if( OutlanderTable[ id ].trait == trait ) return true;
	}
	return false;
}

//----- (thmod) ---------------------------------------------------------------
// Game changers that belong to an Outlander. Same idea as IsOutlanderTrait: they no longer
// appear on the Game Changers screen.
bool IsOutlanderGameChanger( int gc )
{
	if( gc == GC_0_CONTINUE ) return false;
	for( int id = OL_0_NONE + 1; id < OL_COUNT; ++id ){
		if( OutlanderTable[ id ].gc == gc ) return true;
	}
	return false;
}

//----- (thmod) ---------------------------------------------------------------
// Makes the hero's game changers match its Outlander: clears every Outlander game changer
// and sets the hero's own. Called wherever hero creation resets or rebuilds GameChanger
// (picking a trait, the game mode screen, going back to the class screen).
void OutlanderApplyGc( CharSaveInfo& saveInfo )
{
	for( int id = OL_0_NONE + 1; id < OL_COUNT; ++id ){
		if( OutlanderTable[ id ].gc != GC_0_CONTINUE ) saveInfo.GameChanger &= ~BIT( OutlanderTable[ id ].gc );
	}
	const GAME_CHANGER gc = OutlanderGcOf( saveInfo.Specialization );
	if( gc != GC_0_CONTINUE ) saveInfo.GameChanger |= BIT( gc );
}

//----- (thmod) ---------------------------------------------------------------
// Sets Class / SubClass / Specialization of a new hero to the Outlander `id`.
void OutlanderSetToSaveInfo( CharSaveInfo& saveInfo, int id )
{
	const OutlanderDef& def = OutlanderDefOf( id );
	saveInfo.Class          = def.cls;
	saveInfo.SubClass       = def.sub;
	saveInfo.Specialization = uchar( uchar( def.spec ) | ( uchar( id ) << OUTLANDER_SPEC_SHIFT ) );
	OutlanderApplyGc( saveInfo );
}

//----- (thmod) ---------------------------------------------------------------
// Outlanders offered right now, sorted by name. Single player only ones are left out of
// multiplayer.
vector<uchar> GetAvailableOutlanders()
{
	vector<uchar> list;
	list.reserve( OL_COUNT );
	for( int id = OL_0_NONE + 1; id < OL_COUNT; ++id ){
		if( OutlanderTable[ id ].spOnly && IsMultiplayer() ) continue;
		if( id == OL_18_SIEGEMASTER && !OUTLANDER_SHOW_SIEGEMASTER ) continue; // (thmod) temporarily hidden
		list.push_back( uchar( id ) );
	}
	std::sort( list.begin(), list.end(), []( uchar a, uchar b ){ return strcmp( OutlanderTable[ a ].name, OutlanderTable[ b ].name ) < 0; } );
	return list;
}

//----- (thmod) ---------------------------------------------------------------
// Description shown on the Outlander list: the game changer's text (if any), then the
// trait's benefit / penalty text (if any), then the single player note.
const char* GetOutlanderDescription( int id )
{
	static char buf[ MENU_TEXT_CAP ];
	const OutlanderDef& def = OutlanderDefOf( id );
	buf[ 0 ] = 0;
	if( def.gc != GC_0_CONTINUE ){
		strncat_s( buf, getGameChangerDescription( def.gc ), _TRUNCATE );
	}
	if( def.trait != TraitId::NoTrait ){
		if( buf[ 0 ] ) strncat_s( buf, "\n\n", _TRUNCATE );
		if( def.gc != GC_0_CONTINUE ){
			strncat_s( buf, GetTraitName( def.trait ), _TRUNCATE );
			strncat_s( buf, ":\n", _TRUNCATE );
		}
		strncat_s( buf, GetTraitDescription( def.trait ), _TRUNCATE );
	}
	if( def.spOnly ){
		strncat_s( buf, "\n\n", _TRUNCATE );
		strncat_s( buf, LMenu( "Single player only." ), _TRUNCATE );
	}
	return buf;
}

//----- (thmod) ---------------------------------------------------------------
// Portrait of the Outlander: the one the Select Hero screen will show for such a hero.
Portrait GetOutlanderPortrait( int id )
{
	CharSaveInfo info = NewSaveInfo;
	std::fill( std::begin( info.Traits ), std::end( info.Traits ), TraitId::NoTrait );
	info.GameChanger = 0;
	OutlanderSetToSaveInfo( info, id );
	return getHeroPortrait( &info );
}

// ---- the list dialog (SELOUTLANDER_LIST_DIALOG) ----------------------------------------
// A copy of the game mode list (GameModes.cpp): six buttons, a list scrollbar, and the
// description / portrait on the parent dialog with its own description scrollbar.

static int OutlanderTitleList[ 2 ] = { ID_CAPTION, 0 };
static int OutlanderOkCancelList[ 3 ] = { ID_OK_BUTTON, ID_CANCEL_BUTTON, 0 };

static int OutlanderButtonList[] = {
	ID_OUTLANDER_1,
	ID_OUTLANDER_2,
	ID_OUTLANDER_3,
	ID_OUTLANDER_4,
	ID_OUTLANDER_5,
	ID_OUTLANDER_6,
	0 };

constexpr std::array nextOutlanderOrder = {
	ID_OUTLANDER_2,
	ID_OUTLANDER_3,
	ID_OUTLANDER_4,
	ID_OUTLANDER_5,
	ID_OUTLANDER_6,
	ID_OUTLANDER_1,
};
constexpr std::array prevOutlanderOrder = {
	ID_OUTLANDER_6,
	ID_OUTLANDER_1,
	ID_OUTLANDER_2,
	ID_OUTLANDER_3,
	ID_OUTLANDER_4,
	ID_OUTLANDER_5,
};

static vector<uchar> OutlandersShown;   // filled on WM_INITDIALOG

// import
void __fastcall ResetButtonText( HWND hdlg, int *elemList, int fontIndex, int limitWidth );
void __fastcall WriteTextToElemData( TextWin *elemData, const char *srcText );
void __cdecl PlaySoundTitleMove();
void __fastcall PaintElem( HWND elem );
int __stdcall SDlgDefDialogProc_( HWND hDlg, unsigned int msg, WPARAM wParam, LPARAM lParam );
int __stdcall CallWindowProcA_( WNDPROC lpPrevWndFunc, HWND hDlg, unsigned int msg, WPARAM wParam, LPARAM lParam );
int __fastcall AnimateSelectionPentagram( HWND hdlg, HWND curButton );
int __fastcall CheckScrollPressAndRelease( HWND scroll );
int __fastcall CheckCursorOnButton( HWND hdlg, HWND button, int cursorX, int cursorY );
int __stdcall DefWindowProcA_( HWND hDlg, unsigned int msg, WPARAM wParam, LPARAM lParam );
void __cdecl PlaySoundTitleSelect();
int __fastcall GetScrollAction( HWND scroll, int cursorX, int cursorY );
void __fastcall SetScrollOnElem( HWND hDlg, int nIDDlgItem, int scrollLineCount, int elemIndex );
void __fastcall InitTextElemList( HWND hWnd, int *elemList, int fontIndex );
int __fastcall InitButtonListText( HWND hdlg, int *elemList, int fontIndex, int limitWidth );
void __fastcall InitSelectionAndLoadPentagram( char *pentagramName );
void __cdecl DeletePentagram();
void __fastcall InitScroll( HWND hDlg, int nIDDlgItem );
void __fastcall DeleteScroll( HWND hDlg, int nIDDlgItem );
void __fastcall DeleteElementListData( HWND hDlg, int *elementList );
void __fastcall WriteAndDrawDialogTitle( HWND hdlg, char *text );
void __fastcall LeaveButton( HWND hdlg, HWND button );
void __fastcall SelectButton( HWND button );
void ShowWindowList( HWND hDlg, int* list, int nCmdShow );
void __fastcall AdjustScrollRect( RECT *rect, int newLeft, int newTop );
void __cdecl CheckEnter(uint& msg, WPARAM& wParam, LPARAM& lParam);
void __fastcall InitButtonListProc( HWND hwnd, int *elemList );

extern int CharParamNameList[];
extern int CharParamValueList[];
extern int ClassDescriptionList[];

// Description scroll, same mechanism as GameModes.cpp (read the comments there).
static int g_OlDescTop  = 0;
static int g_OlDescMax  = 0;
static int g_OlDescPage = 1;
static char g_OlDescShownText[ 512 ] = { 0 };

static void OlDescNoteShown( const char* description )
{
	const char* d = description ? description : "";
	if( strncmp( d, g_OlDescShownText, sizeof( g_OlDescShownText ) - 1 ) != 0 ){
		strncpy( g_OlDescShownText, d, sizeof( g_OlDescShownText ) - 1 );
		g_OlDescShownText[ sizeof( g_OlDescShownText ) - 1 ] = 0;
		g_OlDescTop = 0;
	}
}

static void OlDescUpdateScroll( HWND scrollDlg, TextWin* field, int totalLines )
{
	if( !scrollDlg || !field ) return;
	const int fontH = GetCurFontHeight() > 0 ? GetCurFontHeight() : 1;
	g_OlDescPage = field->size.cy / fontH;
	if( g_OlDescPage < 1 ) g_OlDescPage = 1;
	g_OlDescMax = totalLines - g_OlDescPage;
	if( g_OlDescMax < 0 ) g_OlDescMax = 0;
	if( g_OlDescTop > g_OlDescMax ) g_OlDescTop = g_OlDescMax;
	if( g_OlDescTop < 0 ) g_OlDescTop = 0;
	const HWND scroll = GetDlgItem( scrollDlg, ID_DESC_SCROLL );
	if( !scroll ) return;
	SetScrollOnElem( scrollDlg, ID_DESC_SCROLL, g_OlDescMax + 1, g_OlDescTop );
	const bool want = g_OlDescMax > 0;
	if( want != ( IsWindowVisible( scroll ) != 0 ) ){
		ShowWindow( scroll, want ? SW_SHOW : SW_HIDE );
		const HWND parent = GetParent( scrollDlg );
		if( parent ){ InvalidateRect( parent, NULL, FALSE ); UpdateWindow( parent ); }
		InvalidateRect( scrollDlg, NULL, FALSE ); UpdateWindow( scrollDlg );
	}
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall SetOutlanderInfoText( HWND parent, int id, HWND scrollDlg )
{
	ShowWindowList( parent, CharParamNameList, SW_HIDE );
	ShowWindowList( parent, CharParamValueList, SW_HIDE );
	ShowWindowList( parent, ClassDescriptionList, SW_SHOW );

	Portrait portrait = GetOutlanderPortrait( id );
	const char* description = GetOutlanderDescription( id );

	SetWindowTextA( GetDlgItem( parent, ID_CLASS_DESCRIPTION ), description );
	OlDescNoteShown( description );

	g_MenuTextSkipLines = g_OlDescTop;
	DrawTextToElemList( parent, ClassDescriptionList, is(GameLanguage, LANG_RU, LANG_BG, LANG_UK) ? 0 : 1 );
	g_MenuTextSkipLines = 0;
	{
		const HWND field = GetDlgItem( parent, ID_CLASS_DESCRIPTION );
		OlDescUpdateScroll( scrollDlg, field ? (TextWin*) GetWindowLongA( field, GWL_USERDATA ) : nullptr, g_MenuTextLineCount );
	}

	const HWND portraitWin = GetDlgItem( parent, ID_PLAYER_PORTRAIT );
	RECT rect;
	InvalidateRect( portraitWin, 0, 0 );
	GetClientRect( portraitWin, &rect );
	AdjustScrollRect( &rect, 0, rect.bottom * portrait.id );
	SDlgSetBitmap( portraitWin, 0, "Static", -1, 1, portrait.pcx->data, &rect, portrait.pcx->size.cx, portrait.pcx->size.cy, -1 );
	MenuPortrait_Set( portrait.pcx ? portrait.pcx->name : 0, portrait.id, portraitWin, portrait.pcx ? portrait.pcx->data : 0, portrait.pcx ? (int) portrait.pcx->size.cx : 0 );
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall ResetOutlanderButtons( HWND hdlg, const int topIndex )
{
	for( int i = 0; OutlanderButtonList[ i ] != 0; ++i ){
		const HWND button = GetDlgItem( hdlg, OutlanderButtonList[ i ] );
		if( !button ) continue;
		const int index = topIndex + i;
		if( index < (int) OutlandersShown.size() ){
			EnableWindow( button, true );
			if( auto win = (GameModeWin*) GetWindowLongA( button, GWL_USERDATA ); win ){
				WriteTextToElemData( (TextWin*) win, GetOutlanderName( OutlandersShown[ index ] ) );
				win->gameModeIndex = (void*) index;
			}
		}else{
			EnableWindow( button, false );
		}
	}
	ResetButtonText( hdlg, OutlanderButtonList, 2, 1 );
}

//----- (thmod) ---------------------------------------------------------------
static int __fastcall GetOutlanderElemIndex( HWND elem )
{
	if( elem ){
		if( auto win = (GameModeWin*) GetWindowLongA( elem, GWL_USERDATA ); win ){
			return (int) win->gameModeIndex;
		}
	}
	return 0;
}

//----- (thmod) ---------------------------------------------------------------
static void OutlanderRefreshCurrentInfo( HWND hdlg, int button )
{
	if( const HWND elem = GetDlgItem( hdlg, button ); elem ){
		if( const auto win = (GameModeWin*) GetWindowLongA( elem, GWL_USERDATA ); win ){
			const int index = (int) win->gameModeIndex;
			if( index >= 0 && index < (int) OutlandersShown.size() ){
				SelectedOutlander = OutlandersShown[ index ];
				SetOutlanderInfoText( GetParent( hdlg ), SelectedOutlander, hdlg );
			}
		}
	}
}

//----- (thmod) ---------------------------------------------------------------
static void OutlanderRefreshScrollState( const HWND hdlg )
{
	SetScrollOnElem( hdlg, ID_SCROLL, (int) OutlandersShown.size(), GetOutlanderElemIndex( GetFocus() ) );
}

//----- (thmod) ---------------------------------------------------------------
static void OlDescScrollBy( HWND hdlg, int delta )
{
	int top = g_OlDescTop + delta;
	if( top > g_OlDescMax ) top = g_OlDescMax;
	if( top < 0 ) top = 0;
	if( top == g_OlDescTop ) return;
	g_OlDescTop = top;
	PlaySoundTitleMove();
	SetOutlanderInfoText( GetParent( hdlg ), SelectedOutlander, hdlg );
	const HWND parentDlg = GetParent( hdlg );
	if( parentDlg ){ InvalidateRect( parentDlg, NULL, FALSE ); UpdateWindow( parentDlg ); }
	InvalidateRect( hdlg, NULL, FALSE ); UpdateWindow( hdlg );
}

//----- (thmod) ---------------------------------------------------------------
static bool OlDescHandleScrollClick( HWND hdlg, int cursorX, int cursorY )
{
	const HWND scroll = GetDlgItem( hdlg, ID_DESC_SCROLL );
	if( !scroll || !IsWindowVisible( scroll ) ) return false;
	if( !CheckCursorOnButton( hdlg, scroll, cursorX, cursorY ) ) return false;
	switch( GetScrollAction( scroll, cursorX, cursorY ) ){
		case 1: OlDescScrollBy( hdlg, -1 ); break;
		case 2: OlDescScrollBy( hdlg, +1 ); break;
		case 3: OlDescScrollBy( hdlg, -g_OlDescPage ); break;
		case 4: OlDescScrollBy( hdlg, +g_OlDescPage ); break;
		default: break;
	}
	return true;
}

//----- (thmod) ---------------------------------------------------------------
static void OutlanderSelectNext( const HWND hdlg, const HWND button, int order )
{
	const auto& buttonsOrder = ( order > 0 ) ? nextOutlanderOrder : prevOutlanderOrder;
	HWND current = button;
	for( auto i{ 0u }, ie{ buttonsOrder.size() }; i < ie; ++i ){
		current = GetDlgItem( hdlg, buttonsOrder[ GetWindowLongA( current, GWL_ID ) - ID_OUTLANDER_1 ] );
		if( IsWindowEnabled( current ) ){
			SetFocus( current );
			break;
		}
	}
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall OutlanderPageDown( const HWND button )
{
	const HWND hdlg = GetParent( button );
	if( !hdlg ) return;
	const HWND firstBut = GetDlgItem( hdlg, ID_OUTLANDER_1 );
	if( !firstBut ) return;
	auto win = (GameModeWin*) GetWindowLongA( GetDlgItem( hdlg, ID_OUTLANDER_6 ), GWL_USERDATA );
	if( !win ) return;
	const int count = (int) OutlandersShown.size();
	if( (int) win->gameModeIndex + 1 < count ){
		const int nextTop = std::min( GetOutlanderElemIndex( firstBut ) + 6, count - 6 );
		PlaySoundTitleMove();
		ResetOutlanderButtons( hdlg, nextTop );
		OutlanderRefreshCurrentInfo( hdlg, GetWindowLongA( button, GWL_ID ) );
		OutlanderRefreshScrollState( hdlg );
	}else{
		OutlanderSelectNext( hdlg, firstBut, -1 );
	}
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall OutlanderPageUp( const HWND button )
{
	const HWND hdlg = GetParent( button );
	if( !hdlg ) return;
	const HWND firstBut = GetDlgItem( hdlg, ID_OUTLANDER_1 );
	if( !firstBut ) return;
	const auto win = (const GameModeWin*) GetWindowLongA( firstBut, GWL_USERDATA );
	if( !win ) return;
	if( (int) win->gameModeIndex == 0 ){
		OutlanderSelectNext( hdlg, GetDlgItem( hdlg, ID_OUTLANDER_6 ), 1 );
	}else{
		const int nextTop = std::max( GetOutlanderElemIndex( firstBut ) - 6, 0 );
		PlaySoundTitleMove();
		ResetOutlanderButtons( hdlg, nextTop );
		OutlanderRefreshCurrentInfo( hdlg, GetWindowLongA( button, GWL_ID ) );
		OutlanderRefreshScrollState( hdlg );
	}
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall OutlanderDown( const HWND button )
{
	const HWND hdlg = GetParent( button );
	if( auto win = (GameModeWin*) GetWindowLongA( button, GWL_USERDATA ); win ){
		if( (int) win->gameModeIndex + 1 < (int) OutlandersShown.size() ){
			if( GetWindowLongA( button, GWL_ID ) < ID_OUTLANDER_6 ){
				OutlanderSelectNext( hdlg, button, 1 );
			}else if( auto newBut = GetDlgItem( hdlg, ID_OUTLANDER_2 ); newBut ){
				if( auto newWin = (GameModeWin*) GetWindowLongA( newBut, GWL_USERDATA ); newWin ){
					PlaySoundTitleMove();
					ResetOutlanderButtons( hdlg, (int) newWin->gameModeIndex );
					OutlanderRefreshCurrentInfo( hdlg, GetWindowLongA( button, GWL_ID ) );
					OutlanderRefreshScrollState( hdlg );
				}
			}
		}
	}
}

//----- (thmod) ---------------------------------------------------------------
static void __fastcall OutlanderUp( const HWND button )
{
	const HWND hdlg = GetParent( button );
	if( GetWindowLongA( button, GWL_ID ) > ID_OUTLANDER_1 ){
		OutlanderSelectNext( hdlg, button, -1 );
	}else if( auto win = (GameModeWin*) GetWindowLongA( button, GWL_USERDATA ); win ){
		if( const int index = (int) win->gameModeIndex; index > 0 ){
			PlaySoundTitleMove();
			ResetOutlanderButtons( hdlg, index - 1 );
			OutlanderRefreshCurrentInfo( hdlg, GetWindowLongA( button, GWL_ID ) );
			OutlanderRefreshScrollState( hdlg );
		}
	}
}

//----- (thmod) ---------------------------------------------------------------
static LRESULT __stdcall OutlanderSelectButtonProc( const HWND button, unsigned int Msg, WPARAM wParam, LPARAM lParam )
{
	XinputVirtualKeyboard();

	LRESULT result = 0;
	auto oldProc = (WNDPROC) GetPropA( button, "UIOLDPROC" );
	const HWND hdlg = GetParent( button );

	switch( Msg ){
		case WM_GETDLGCODE:
			result = 4;
			break;
		case WM_KEYFIRST:
			switch( wParam ){
				case VK_RETURN:
				case VK_SPACE:  SendMessageA( hdlg, 273, 1, 0 ); break;
				case VK_ESCAPE: SendMessageA( hdlg, 273, 2, 0 ); break;
				case VK_TAB:    OutlanderSelectNext( hdlg, button, ( GetKeyState( VK_SHIFT ) >= 0 ) ? 1 : -1 ); break;
				case VK_LEFT:
				case VK_UP:     OutlanderUp( button ); break;
				case VK_RIGHT:
				case VK_DOWN:   OutlanderDown( button ); break;
				case VK_PRIOR:  OutlanderPageUp( button ); break;
				case VK_NEXT:   OutlanderPageDown( button ); break;
				case VK_DELETE: SendMessageA( hdlg, Msg, wParam, lParam ); break;
				default: break;
			}
			break;
		case WM_DESTROY:
			RemovePropA( button, "UIOLDPROC" );
			if( oldProc ){
				SetWindowLongA( button, GWL_WNDPROC, (LONG) oldProc );
			}
			[[fallthrough]];
		default:
			if( oldProc ){
				result = CallWindowProcA_( oldProc, button, Msg, wParam, lParam );
			}else{
				result = DefWindowProcA_( button, Msg, wParam, lParam );
			}
			break;
		case WM_PAINT:
			PaintElem( button );
			break;
	}
	return result;
}

//----- (thmod) ---------------------------------------------------------------
// Returns 1 (OK, SelectedOutlander holds the choice) or 2 (Cancel).
int __stdcall DialogSelectOutlander( HWND hdlg, unsigned int Msg, WPARAM wParam, LPARAM lParam )
{
	XinputVirtualKeyboard();

	int result = 0;
	bool needToCallDefDialogProc = true;

	switch( Msg ){
		case WM_INITDIALOG:
		{
			OutlandersShown = GetAvailableOutlanders();
			SelectedOutlander = OutlandersShown.empty() ? uchar( OL_0_NONE ) : OutlandersShown[ 0 ];
			for( int i = 0; OutlanderButtonList[ i ] != 0; ++i ){
				const HWND button = GetDlgItem( hdlg, OutlanderButtonList[ i ] );
				if( button ){
					SetPropA( button, "UIOLDPROC", (HANDLE) GetWindowLongA( button, GWL_WNDPROC ) );
					SetWindowLongA( button, GWL_WNDPROC, (LONG) OutlanderSelectButtonProc );
				}
			}

			char tempBuf[ 32 ];
			LoadStringA( HInstance, NewHeroTitle(), tempBuf, 31 );
			if( GameLanguage != LANG_EN ){
				if( const char* t = NewHeroTitleText() ) strcpy( tempBuf, t );
				SetWindowTextA( GetDlgItem( hdlg, ID_OK_BUTTON ), LMenu( "OK" ) );
				SetWindowTextA( GetDlgItem( hdlg, ID_CANCEL_BUTTON ), LMenu( "Cancel" ) );
			}
			SetWindowTextA( GetDlgItem( hdlg, ID_CAPTION ), LMenu( "Choose Outlander" ) );
			WriteAndDrawDialogTitle( GetParent( hdlg ), tempBuf );
			SetWindowLongA( hdlg, GWL_USERDATA, GetWindowLongA( GetParent( hdlg ), GWL_USERDATA ) );
			InitTextElemList( hdlg, OutlanderTitleList, 5 );
			InitButtonListText( hdlg, OutlanderOkCancelList, 4, 0 );
			InitButtonListText( hdlg, OutlanderButtonList, 2, 1 );
			ResetOutlanderButtons( hdlg, 0 );
			InitSelectionAndLoadPentagram( "ui_art\\focus16.pcx" );
			SDlgSetTimer( hdlg, 1, 55, 0 );
			InitScroll( hdlg, ID_DESC_SCROLL );
			HeroInfo_SilverScroll( hdlg, ID_DESC_SCROLL ); // like the Select Hero panel scrollbar
			ShowWindow( GetDlgItem( hdlg, ID_DESC_SCROLL ), SW_HIDE );
			InitScroll( hdlg, ID_SCROLL );
			if( OutlandersShown.size() <= 6 ){
				ShowWindow( GetDlgItem( hdlg, ID_SCROLL ), 0 );
			}
			needToCallDefDialogProc = false;
			result = 0;
			break;
		}
		case WM_DESTROY:
		{
			DeleteScroll( hdlg, ID_DESC_SCROLL );
			DeleteScroll( hdlg, ID_SCROLL );
			DeletePentagram();
			DeleteElementListData( hdlg, OutlanderButtonList );
			DeleteElementListData( hdlg, OutlanderOkCancelList );
			DeleteElementListData( hdlg, OutlanderTitleList );
			WriteAndDrawDialogTitle( GetParent( hdlg ), 0 );
			break;
		}
		case WM_COMMAND:
		{
			if( HIWORD_IDA( wParam ) == BN_KILLFOCUS ){
				LeaveButton( hdlg, (HWND) lParam );
			}else if( HIWORD_IDA( wParam ) == BN_SETFOCUS ){
				InvalidateRect( GetParent( hdlg ), NULL, NULL ); // removes menu freezes, as in the other lists
				UpdateWindow( GetParent( hdlg ) );
				SelectButton( (HWND) lParam );
				AnimateSelectionPentagram( hdlg, (HWND) lParam );
				OutlanderRefreshCurrentInfo( hdlg, (unsigned __int16) wParam );
				OutlanderRefreshScrollState( hdlg );
			}else if( HIWORD_IDA( wParam ) == BN_DOUBLECLICKED || (ushort) wParam == 1 ){
				PlaySoundTitleSelect();
				SDlgKillTimer( hdlg, 1 );
				SDlgEndDialog( hdlg, OutlandersShown.empty() ? 2 : 1 );
			}else if( (ushort) wParam == 2 ){
				PlaySoundTitleSelect();
				SDlgKillTimer( hdlg, 1 );
				SDlgEndDialog( hdlg, 2 );
			}
			break;
		}
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK:
		{
			const int cursorX = (unsigned __int16) lParam;
			const int cursorY = (unsigned int) lParam >> 16;
			if( CheckCursorOnButton( hdlg, GetDlgItem( hdlg, ID_OK_BUTTON ), cursorX, cursorY ) ){
				PlaySoundTitleSelect();
				SDlgKillTimer( hdlg, 1 );
				SDlgEndDialog( hdlg, OutlandersShown.empty() ? 2 : 1 );
			}else if( CheckCursorOnButton( hdlg, GetDlgItem( hdlg, ID_CANCEL_BUTTON ), cursorX, cursorY ) ){
				PlaySoundTitleSelect();
				SDlgKillTimer( hdlg, 1 );
				SDlgEndDialog( hdlg, 2 );
			}else if( CheckCursorOnButton( hdlg, GetDlgItem( hdlg, ID_SCROLL ), cursorX, cursorY ) ){
				switch( GetScrollAction( GetDlgItem( hdlg, ID_SCROLL ), cursorX, cursorY ) ){
					case 1: OutlanderUp( GetFocus() ); break;
					case 2: OutlanderDown( GetFocus() ); break;
					case 3: OutlanderPageUp( GetFocus() ); break;
					case 4: OutlanderPageDown( GetFocus() ); break;
					default: break;
				}
			}else{
				OlDescHandleScrollClick( hdlg, cursorX, cursorY );
			}
			break;
		}
		case WM_LBUTTONUP:
		{
			if( CheckScrollPressAndRelease( GetDlgItem( hdlg, ID_SCROLL ) ) ){
				OutlanderRefreshScrollState( hdlg );
			}
			if( CheckScrollPressAndRelease( GetDlgItem( hdlg, ID_DESC_SCROLL ) ) ){
				SetScrollOnElem( hdlg, ID_DESC_SCROLL, g_OlDescMax + 1, g_OlDescTop );
			}
			break;
		}
		case WM_TIMER:
			AnimateSelectionPentagram( hdlg, GetFocus() );
			needToCallDefDialogProc = false;
			result = 0;
			break;
		case WM_SYSKEYDOWN:
		case WM_SYSKEYUP:
			SendMessageA( SDrawGetFrameWindow( nullptr ), Msg, wParam, lParam );
			break;
	}

	if( needToCallDefDialogProc ){
		result = SDlgDefDialogProc_( hdlg, Msg, wParam, lParam );
	}
	return result;
}
