// (thmod) HudLayout.h -- where the parts of the bottom panel are.
//
// The numbers used to be spelled out at every place that draws a part and again at every
// place that tests the cursor against it. They live here now, once per layout:
//   HudClassic     the panel of the game (option HudType "Default")
//   HudCompactGui  the small panel (option HudType "Compact")
//   HudNoBoxGui    the panel of the game without the black text field ("DefaultNoBox")
// The last two are not rectangles: HudCompact.cpp draws them, IsHudShaped() is true.
//
// All coordinates are in the 640x480 GUI space with the panel at the bottom centre:
//   screen x = x + (ScreenWidth - GUI_Width) / 2,  screen y = y + ScreenHeight - GUI_Height
// (add Screen_LeftBorder / Screen_TopBorder for WorkingSurface). Row 0 of the panel art is
// GUI row HUD_ART_Y. The buttons have their own table with the same coordinates: ModButtons
// in dataseg.cpp, moved by HudCompact_SetupButtons() for the small panel.
#pragma once

struct HudRect { int x, y, w, h; };

struct HudLayout
{
	HudRect art;			// the panel itself: what is drawn, and what counts as "cursor on the panel"
	HudRect spell;			// current spell icon
	HudRect beltHit;		// cursor area of the belt
	HudRect beltArt;		// belt cells, restored from the panel art before the items are drawn (classic only)
	short   beltX[8];		// left edge of the belt columns
	short   beltY[2];		// top edge of the belt rows
	int     beltCols, beltRows;
	int     beltCellW, beltCellH;
	HudRect statUp;			// "+" button: free stat points
	HudRect perkUp;			// "+" button: free perk points
	HudRect statUpText;		// "Stats" is centred in x..x+w, baseline y (h unused)
	HudRect perkUpText;		// "Perks", the same
	HudRect xp;				// experience bar, w = full bar
	HudRect thief;			// Thief light gauge
	int     orbSize;		// animated globes (AnimOrbs.cpp): the 88x88 frames are drawn this big
	int     lifeOrbX, manaOrbX, orbY;
	int     lifeNumX, manaNumX, orbNumY; // numbers on the globes: centre and baseline
	int     chatX, chatBottom, chatW;	// chat window: left edge, last row, width (HudCompact.cpp)
	int     chatLines, chatFirstPic;	// most lines; the frame of HudChat.CEL for one line
};

enum { HUD_ART_Y = GUI_Height - GUI_MainPanelHeight }; // 336

inline constexpr HudLayout HudClassic = {
	/* art        */ {   0, 352, 640, 128 },
	/* spell      */ { 565, 416,  56,  56 },
	/* beltHit    */ { 191, 353, 248,  31 },
	/* beltArt    */ { 205, 357, 232,  28 },
	/* beltX      */ { 205, 234, 263, 292, 321, 350, 379, 408 },
	/* beltY      */ { 356 },
	/* cols, rows */ 8, 1,
	/* belt cell  */ 29, 28,
	/* statUp     */ {  40, 313,  41,  22 },
	/* perkUp     */ { 570, 313,  41,  22 },
	/* statUpText */ {   0, 303, 120,   0 },
	/* perkUpText */ { 530, 303, 120,   0 },
	/* xp         */ { 172, 472, 300,   2 },
	/* thief      */ {  86, 418,   6,  56 },
	/* orbs       */ 88, 96, 461, 338,
	/* numbers    */ 138, 502, 391,
};

// 5 px stay free between the panel (its top edge is row 405), the row of buttons above it
// (378..399) and the chat window (its bottom edge is row 372, HudCompact.cpp).
inline constexpr HudLayout HudCompactGui = {
	/* art        */ {  28, 397, 580,  83 },
	/* spell      */ { 475, 419,  56,  56 }, // the whole frame, the icon is seen in its opening: HudCompact_DrawSpell
	/* beltHit    */ { 125, 418, 109,  56 },
	/* beltArt    */ {},
	/* beltX      */ { 127, 153, 180, 207 },
	/* beltY      */ { 421, 448 },
	/* cols, rows */ 4, 2,
	/* belt cell  */ 24, 24,
	/* statUp     */ { 161, 378,  41,  22 },
	/* perkUp     */ { 260, 378,  41,  22 },
	/* statUpText */ { 108, 394,  52,   0 },
	/* perkUpText */ { 207, 394,  52,   0 },
	/* xp         */ { 100, 408, 445,   2 }, // the groove goes on behind the globes: this is the part that is seen
	/* thief      */ { 115, 428,   6,  44 },
	/* orbs       */ 70, 40, 536, 396,
	/* numbers    */ 74, 570, 440, // the 24 rows AnimOrbs lifts over the globe start below the reflection
	/* chat       */ 132, 372, 377, 3, 1,
};

// HudClassic with the belt and the experience bar where the text field was. The chat window is in the
// gap over them, 5 px from the bar (its top edge is row 430) and from the wings of the globes.
inline constexpr HudLayout HudNoBoxGui = {
	/* art        */ {   0, 340, 640, 140 },
	/* spell      */ { 565, 416,  56,  56 },
	/* beltHit    */ { 167, 437, 308,  37 },
	/* beltArt    */ {},
	/* beltX      */ { 168, 207, 246, 285, 323, 361, 400, 439 },
	/* beltY      */ { 437 },
	/* cols, rows */ 8, 1,
	/* belt cell  */ 34, 35, // bigger than the item pictures, which stay 28x28 in the middle
	/* statUp     */ {  40, 313,  41,  22 },
	/* perkUp     */ { 570, 313,  41,  22 },
	/* statUpText */ {   0, 303, 120,   0 },
	/* perkUpText */ { 530, 303, 120,   0 },
	/* xp         */ { 169, 433, 305,   2 },
	/* thief      */ {  86, 418,   6,  56 },
	/* orbs       */ 88, 96, 461, 338,
	/* numbers    */ 138, 502, 391,
	/* chat       */ 203, 424, 248, 5, 4,
};

enum { HUD_DEFAULT, HUD_COMPACT, HUD_NO_BOX };		// option HudType
extern int HudType;						// Config.cpp
extern const HudLayout* Hud;			// the layout in use (HudCompact.cpp)
inline bool IsHudCompact(){ return Hud == &HudCompactGui; }
inline bool IsHudShaped(){ return Hud != &HudClassic; }	// drawn by HudCompact.cpp: world between its parts, tooltip for the text field, small chat window
void Hud_Apply();						// HudType or the art changed

inline int HudScreenX( int x ){ return x + (ScreenWidth - GUI_Width) / 2; }
inline int HudScreenY( int y ){ return y + ScreenHeight - GUI_Height; }

// HudCompact.cpp
void HudCompact_LoadGfx();
void HudCompact_FreeGfx();
bool HudCompact_HasGfx();
void HudCompact_SetupButtons();
void HudCompact_DrawPanel();
void HudCompact_DrawNumber( int x, int value );
void HudCompact_DrawSpell( int iconIndex, int spellType );
void HudCompact_DrawBelt();
void HudCompact_DrawChat();
void HudCompact_AddUiRects();
void HudCompact_QueueInfoTip();
void HudCompact_DrawInfoTip();
bool HudCompact_IsOver( int x, int y );			// screen pixels
bool HudCompact_HidesMap( int x, int y );
bool HudCompact_IsNear( int x0, int y0, int x1, int y1 );	// can HidesMap be true somewhere in this rectangle
bool HudCompact_IsGlobeFront( int x, int y );
