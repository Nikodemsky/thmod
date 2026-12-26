#include "stdafx.h"
#include <unordered_map>
// (thmod) HudCompact.cpp -- the bottom panels that are not a rectangle (option HudType).
//
// "Compact": the buttons of the classic panel at their full size, globes at 0.8, two rows of belt cells and no
// black text field, so it covers about half of the area. What the text field said comes in a
// tooltip at the cursor, and the chat has its own window above the panel.
// "DefaultNoBox": the classic panel without the text field, belt and experience bar in its place.
// Every position is in HudLayout.h; the classic drawing code asks IsHudShaped() (both) or
// IsHudCompact() and hands over. Buttons, belt, spell icon and numbers of DefaultNoBox are classic.
//
// Art (assets/TH_ns_assets/CtrlPan, in Sanctuary.mor; without it the panel stays classic):
//   HudCompact.CEL         640x144, frames 1-3: full globes with black mana, blue mana, Ice Age;
//                          4: empty globes; 5: everything that is not glass (the horns and the
//                          heads in front of the globes too). Transparent around the panel.
//   HudNoBox.CEL           the same frames of the panel without the text field
//   HudCompactButtons.CEL  frames up, down: 1-8 C P Q S (37x29), 9-10 MENU (75x29), 11-12 SPELLS,
//                          13-14 INV, 15-16 MAP (77x25); 22x22: 17-18 chat, 19-22 player attack
//                          (peaceful, hostile), 23-28 time speed (3 speeds), 29-30 chat log
//   HudChat.CEL            the chat window, 17 + 13 per line high; frames 1-3: 377 wide, 1-3 lines;
//                          4-8: 248 wide, 1-5 lines (DefaultNoBox)

const HudLayout* Hud = &HudClassic;

extern bool ShowMonsterHealthBar;
bool IsHeldItemForBelt( const Item& curItem ); // Item.cpp
void Tooltip_DrawOnce( const vector<string>& lines, int color ); // Tooltip.cpp

namespace {
	enum { ART_W = GUI_Width, ART_H = GUI_MainPanelHeight, FRAME_EMPTY = 4, FRAME_FRONT = 5, BUTTON_FRAMES = 30, CHAT_FRAMES = 8 };
	enum { CHAT_TEXT_X = 8, CHAT_LINE_H = 13 };
	int ChatTextW(){ return Hud->chatW - 2 * CHAT_TEXT_X; }

	struct Art {
		uchar pixel[ ART_H ][ ART_W ];
		uchar solid[ ART_H ][ ART_W ]; // 0 = the world is seen here
	};
	struct Run { short x, y, w; };

	struct Panel {
		Art full;   // full globes
		Art empty;  // empty globes
		Art front;  // no globes: what stands in front of them and around them
		uchar isLiquid[ ART_H ][ ART_W ]; // the glass: full but not front
		vector<Run> runs;            // rows of solid pixels of empty
		HudRect liquid[ 2 ];         // life, mana: the area of the liquid, art pixels
		vector<HudRect> uiRects;     // rectangles that lie wholly inside the panel, art pixels
	};
	Panel* CompactPanel = nullptr;
	Panel* NoBoxPanel = nullptr;
	const Panel& ThePanel(){ return IsHudCompact() ? *CompactPanel : *NoBoxPanel; } // only while IsHudShaped()
	char* HudButtonsCEL = nullptr;
	char* HudChatCEL = nullptr;

	vector<string> InfoTip; // what the text field would show in this frame
	int InfoTipColor = 0;

	// A regular CEL frame: rows from the bottom up, runs of pixels (length) or of holes (-length)
	void DecodeFrame( const char* cel, int frame, int width, int height, uchar* pixel, uchar* solid )
	{
		const uint* header = (const uint*) cel;
		const char* p = cel + header[ frame ], *end = cel + header[ frame + 1 ];
		if( *(const ushort*) p == 10 ) p += 10; // the optional frame header
		int x = 0, y = height - 1;
		while( p < end && y >= 0 ){
			int n = *p++;
			const bool isHole = n < 0;
			if( isHole ) n = -n;
			while( n > 0 && y >= 0 ){
				const int part = min( n, width - x );
				if( ! isHole ){
					memcpy( pixel + y * width + x, p, part );
					memset( solid + y * width + x, 1, part );
					p += part;
				}
				n -= part;
				x += part;
				if( x == width ){ x = 0; --y; }
			}
		}
	}

	char* LoadOptional( const char* name )
	{
		HANDLE file;
		if( ! File_Open( (char*) name, &file, ONE_TRY ) ) return nullptr;
		File_Close( file );
		return (char*) LoadFile( (char*) name );
	}

	uchar* SurfaceAt( int guiX, int guiY ){ return &WorkingSurface[ WorkingWidth * ( HudScreenY( guiY ) + Screen_TopBorder ) + HudScreenX( guiX ) + Screen_LeftBorder ]; }

	// Pixels of the UI: full brightness, no sprite and no coloured light of the world on them
	void PutPixels( uchar* dst, const uchar* src, int n )
	{
		memcpy( dst, src, n );
		if( LightSurface ) memset( LightSurface + ( dst - WorkingSurface ), 0, n );
		AlphaOverlayClearRow( dst, n );
		TintClearRow( dst, n );
	}

	void FindLiquid( Panel& p )
	{
		for( int g = 0; g < 2; ++g ){
			int x0 = ART_W, y0 = ART_H, x1 = 0, y1 = 0;
			for( int y = 0; y < ART_H; ++y ) for( int x = g * ART_W / 2; x < ( g + 1 ) * ART_W / 2; ++x ){
				p.isLiquid[ y ][ x ] = p.full.solid[ y ][ x ] && ! p.front.solid[ y ][ x ];
				if( ! p.isLiquid[ y ][ x ] ) continue;
				x0 = min( x0, x ); x1 = max( x1, x + 1 );
				y0 = min( y0, y ); y1 = max( y1, y + 1 );
			}
			p.liquid[ g ] = { x0, y0, x1 - x0, y1 - y0 };
		}
	}

	void FindRuns( Panel& p )
	{
		p.runs.clear();
		for( int y = 0; y < ART_H; ++y ) for( int x = 0; x < ART_W; ){
			if( ! p.empty.solid[ y ][ x ] ){ ++x; continue; }
			int end = x;
			while( end < ART_W && p.empty.solid[ y ][ end ] ) ++end;
			p.runs.push_back( { (short) x, (short) y, short( end - x ) } );
			x = end;
		}
	}

	// See HeatMask_AddUiRect: rectangles, so the round parts are cut into bands of a few rows.
	// Only columns that belong to the panel in every row of the band, never a pixel of the world.
	void FindUiRects( Panel& p )
	{
		enum { BAND = 12, MIN_W = 8 };
		p.uiRects.clear();
		for( int y = 0; y < ART_H; y += BAND ){
			const int h = min( (int) BAND, ART_H - y );
			auto isSolid = [&]( int x ){ for( int i = 0; i < h; ++i ) if( ! p.empty.solid[ y + i ][ x ] ) return false; return true; };
			for( int x = 0; x < ART_W; ){
				if( ! isSolid( x ) ){ ++x; continue; }
				int end = x;
				while( end < ART_W && isSolid( end ) ) ++end;
				if( end - x >= MIN_W ) p.uiRects.push_back( { x, y, end - x, h } );
				x = end;
			}
		}
	}

	bool IsInside( const HudRect& r, int x, int y ){ return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

	// ---- belt ----
	// The 28x28 item pictures without their empty margin: at their own size if they fit in the cell and the
	// frame line above and below it (all potions do), otherwise scaled down. Row 0 is the row above the cell.
	enum { ITEM_MAX = 32 };
	struct SmallItem { uchar pixel[ ITEM_MAX * ITEM_MAX ], solid[ ITEM_MAX * ITEM_MAX ]; };
	unordered_map<uint64_t, SmallItem> SmallItems; // key: sheet and frame

	// The colours 128-255 are the same on every level, but not on the loading screens, and the belt can be
	// drawn for the first time while BasePalette still belongs to one: so they are taken from a level palette.
	uchar UiPalette[ 256 ][ 3 ];

	uchar NearestColor( int r, int g, int b )
	{
		int best = 0, bestError = INT_MAX;
		for( int i = 128; i < 255; ++i ){
			const uchar* c = UiPalette[ i ];
			const int dr = r - c[ 0 ], dg = g - c[ 1 ], db = b - c[ 2 ];
			const int error = 3 * dr * dr + 6 * dg * dg + 2 * db * db;
			if( error < bestError ){ bestError = error; best = i; }
		}
		return (uchar) best;
	}

	// picture: cellW columns, cellH + 2 rows
	const SmallItem& GetSmallItem( char* sheet, int frame, int width, int cellW, int cellH )
	{
		const uint64_t key = (uint64_t) (size_t) sheet << 16 | (uint) frame;
		auto found = SmallItems.find( key );
		if( found != SmallItems.end() ) return found->second;
		SmallItem& picture = SmallItems[ key ];
		memset( &picture, 0, sizeof picture );
		enum { SIZE = 28 };
		if( width < 1 || width > 2 * SIZE ) return picture;
		vector<uchar> pixel( width * 2 * SIZE ), solid( width * 2 * SIZE );
		DecodeFrame( sheet, frame, width, 2 * SIZE, pixel.data(), solid.data() ); // the picture is the lower half
		int left = width, right = 0, top = 2 * SIZE, bottom = 0;
		for( int y = SIZE; y < 2 * SIZE; ++y ) for( int x = 0; x < width; ++x ) if( solid[ y * width + x ] ){
			left = min( left, x ); right = max( right, x + 1 );
			top = min( top, y ); bottom = max( bottom, y + 1 );
		}
		const int w = right - left, h = bottom - top;
		if( w <= 0 ) return picture;
		if( w <= cellW && h <= cellH + 2 ){
			const int atX = ( cellW - w ) / 2, atY = ( cellH + 2 - h ) / 2;
			for( int y = 0; y < h; ++y ) for( int x = 0; x < w; ++x ){
				const int from = ( top + y ) * width + left + x, to = ( atY + y ) * cellW + atX + x;
				picture.pixel[ to ] = pixel[ from ];
				picture.solid[ to ] = solid[ from ];
			}
			return picture;
		}
		const int size = max( w, h ), size2 = min( cellW, cellH ); // size -> size2, the proportions stay
		const int left2 = left - ( size - w ) / 2, top2 = top - ( size - h ) / 2, atX = ( cellW - size2 ) / 2, atY = 1 + ( cellH - size2 ) / 2;
		for( int y = 0; y < size2; ++y ) for( int x = 0; x < size2; ++x ){
			// average of the source area under this pixel, in 1 / size2 of a source pixel
			int sum = 0, r = 0, g = 0, b = 0;
			const int x0 = x * size, x1 = x0 + size, y0 = y * size, y1 = y0 + size;
			for( int sy = y0 / size2; sy * size2 < y1; ++sy ) for( int sx = x0 / size2; sx * size2 < x1; ++sx ){
				const int px = left2 + sx, py = top2 + sy;
				if( px < left || px >= right || py < top || py >= bottom || ! solid[ py * width + px ] ) continue;
				const int part = ( min( x1, ( sx + 1 ) * size2 ) - max( x0, sx * size2 ) ) * ( min( y1, ( sy + 1 ) * size2 ) - max( y0, sy * size2 ) );
				const uchar* c = UiPalette[ pixel[ py * width + px ] ];
				sum += part; r += part * c[ 0 ]; g += part * c[ 1 ]; b += part * c[ 2 ];
			}
			if( sum * 2 < size * size ) continue; // mostly a hole
			picture.solid[ ( atY + y ) * cellW + atX + x ] = 1;
			picture.pixel[ ( atY + y ) * cellW + atX + x ] = NearestColor( r / sum, g / sum, b / sum );
		}
		return picture;
	}

	// Digits 1-8 of the belt, 4x7, one row in 4 bits
	const uint Digits[ 8 ] = { 0x4C4444E, 0x691248F, 0xE11611E, 0x999F111, 0xF8E1196, 0x688E996, 0xF122444, 0x6996996 };

	void DrawDigit( uchar* dst, int digit )
	{
		enum { W = 4, H = 7, WHITE = 241 };
		auto isInk = [&]( int x, int y ){ return x >= 0 && x < W && y >= 0 && y < H && Digits[ digit ] >> ( ( H - 1 - y ) * W + W - 1 - x ) & 1; };
		for( int y = -1; y <= H; ++y ) for( int x = -1; x <= W; ++x ){
			if( isInk( x, y ) ) dst[ y * WorkingWidth + x ] = WHITE;
			else if( isInk( x - 1, y ) || isInk( x + 1, y ) || isInk( x, y - 1 ) || isInk( x, y + 1 ) ) dst[ y * WorkingWidth + x ] = 0;
		}
	}

	// ---- chat ----
	int TextWidth( const char* begin, const char* end )
	{
		int width = 0;
		while( begin < end ){ int letter, w; begin += ChiNextSmall( (const uchar*) begin, &letter, &w ); width += w + 1; }
		return width;
	}

	// Lines of TalkPanelMessage: broken at spaces, a longer word anywhere
	vector<pair<const char*, const char*>> ChatLines()
	{
		vector<pair<const char*, const char*>> lines;
		const char* begin = TalkPanelMessage;
		while( (int) lines.size() < Hud->chatLines ){
			const char* p = begin, *space = nullptr;
			int width = 0;
			while( *p ){
				int letter, w;
				const int step = ChiNextSmall( (const uchar*) p, &letter, &w );
				if( *p == ' ' ) space = p;
				else if( width + w + 1 > ChatTextW() ) break;
				width += w + 1;
				p += step;
			}
			const char* end = *p && space ? space : p;
			lines.push_back( { begin, end } );
			if( ! *p ) break;
			begin = end;
			while( *begin == ' ' ) ++begin;
		}
		return lines;
	}
	HudRect ChatRect( int lines ){ const int h = 17 + CHAT_LINE_H * ( lines - 1 ); return { Hud->chatX, Hud->chatBottom + 1 - h, Hud->chatW, h }; }
}

//----- (thmod) -----------------------------------------------------------
bool HudCompact_HasGfx(){ return CompactPanel && NoBoxPanel && HudButtonsCEL && HudChatCEL; }

//----- (thmod) -----------------------------------------------------------
static Panel* LoadPanel( const char* name )
{
	char* art = LoadOptional( name );
	if( ! art ) return nullptr;
	if( *(const uint*) art < FRAME_FRONT ){ FreeMemZero( art ); return nullptr; } // from an older Sanctuary.mor
	const bool iceage = Players[ CurrentPlayerIndex ].gameChanger & BIT( GC_15_ICE_AGE ) && ! UserPotionB && ! UserPanelB;
	Panel* p = new Panel{};
	DecodeFrame( art, UserPanelB ? 2 : iceage ? 3 : 1, ART_W, ART_H, p->full.pixel[ 0 ], p->full.solid[ 0 ] );
	DecodeFrame( art, FRAME_EMPTY, ART_W, ART_H, p->empty.pixel[ 0 ], p->empty.solid[ 0 ] );
	DecodeFrame( art, FRAME_FRONT, ART_W, ART_H, p->front.pixel[ 0 ], p->front.solid[ 0 ] );
	FreeMemZero( art );
	FindLiquid( *p );
	FindRuns( *p );
	FindUiRects( *p );
	return p;
}

//----- (thmod) -----------------------------------------------------------
static char* LoadFrames( const char* name, uint count )
{
	char* cel = LoadOptional( name );
	if( cel && *(const uint*) cel != count ) FreeMemZero( cel ); // from an older Sanctuary.mor
	return cel;
}

//----- (thmod) -----------------------------------------------------------
// With a hero in the game: the globes depend on the options and on the hero like the classic art (MayBeViewInit)
void HudCompact_LoadGfx()
{
	HudCompact_FreeGfx();
	HudButtonsCEL = LoadFrames( "CtrlPan\\HudCompactButtons.CEL", BUTTON_FRAMES );
	HudChatCEL = LoadFrames( "CtrlPan\\HudChat.CEL", CHAT_FRAMES );
	CompactPanel = LoadPanel( "CtrlPan\\HudCompact.CEL" );
	NoBoxPanel = LoadPanel( "CtrlPan\\HudNoBox.CEL" );
	void* palette = LoadFile( "Levels\\TownData\\Town.pal" );
	memcpy( UiPalette, palette, sizeof UiPalette );
	FreeMemZero( palette );
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_FreeGfx()
{
	Hud = &HudClassic; // until Hud_Apply
	delete CompactPanel; CompactPanel = nullptr;
	delete NoBoxPanel;   NoBoxPanel = nullptr;
	FreeMemZero( HudButtonsCEL );
	FreeMemZero( HudChatCEL );
	SmallItems.clear();
	InfoTip.clear();
}

//----- (thmod) -----------------------------------------------------------
void Hud_Apply()
{
	Hud = ! HudCompact_HasGfx() ? &HudClassic : HudType == HUD_COMPACT ? &HudCompactGui : HudType == HUD_NO_BOX ? &HudNoBoxGui : &HudClassic;
	SetupPanelButtons();
	SetupDisplayObjects(); // the belt cells
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_SetupButtons()
{
	struct Place { int id, x, y, w, h, firstPic; };
	static const Place places[] = {
		{ B_SPELL,   238, 418, 77, 25, 11 }, { B_INV,     316, 418, 77, 25, 13 }, { B_AUTOMAP, 394, 418, 77, 25, 15 },
		{ B_MENU,    238, 446, 75, 29,  9 }, { B_CHAR,    315, 446, 37, 29,  1 }, { B_PERKS,   354, 446, 37, 29,  3 },
		{ B_QUEST,   393, 446, 37, 29,  5 }, { B_SYNERGY, 432, 446, 37, 29,  7 },
		// above the panel, right end (the "+" buttons are at the left end)
		{ B_CHAT,    465, 378, 22, 22, 29 }, { B_TALK,  492, 378, 22, 22, 17 }, { B_PVP,     519, 378, 22, 22, 19 }, { B_TIME,  519, 378, 22, 22, 23 },
	};
	for( const Place& p: places ){
		Button& b = Buttons[ p.id ];
		b.x = p.x; b.y = p.y; b.w = p.w; b.h = p.h;
		b.cel = &HudButtonsCEL;
		b.pic[ 0 ] = p.firstPic; b.pic[ 1 ] = p.firstPic + 1;
		b.yPicOfs = p.h - 19; // DrawMainButtons: the bottom row of the picture is y + 18 + yPicOfs
	}
	Buttons[ B_GC ].multiPlayer = 0; // no game changers button on this panel: never active
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_DrawPanel()
{
	const Panel& p = ThePanel();
	for( const Run& r: p.runs ) PutPixels( SurfaceAt( r.x, HUD_ART_Y + r.y ), &p.empty.pixel[ r.y ][ r.x ], r.w );

	Player& player = Players[ CurrentPlayerIndex ];
	auto ratio = []( int cur, int maximum ){ return maximum > 0 ? clamp( ftol( double( max( cur, 0 ) ) / double( maximum ) * 80. ), 0, 80 ) : 0; };
	player.RatioLifeGlobe = ratio( player.CurLife, player.MaxCurLife ); // AnimOrbs.cpp reads both
	player.RatioManaGlobe = ratio( player.CurMana, player.MaxCurMana );
	const int ratios[ 2 ] = { (int) player.RatioLifeGlobe, (int) player.RatioManaGlobe };
	for( int g = 0; g < 2; ++g ){
		const HudRect& l = p.liquid[ g ];
		const int bottom = l.y + l.h;
		for( int y = bottom - ( ratios[ g ] * l.h + 79 ) / 80; y < bottom; ++y ) for( int x = l.x; x < l.x + l.w; ){
			if( ! p.isLiquid[ y ][ x ] ){ ++x; continue; }
			int end = x;
			while( end < l.x + l.w && p.isLiquid[ y ][ end ] ) ++end;
			PutPixels( SurfaceAt( x, HUD_ART_Y + y ), &p.full.pixel[ y ][ x ], end - x );
			x = end;
		}
	}
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_DrawNumber( int x, int value )
{
	char text[ 16 ];
	sprintf( text, "%i", value );
	DrawLevelInfoText( HudScreenX( x ) - GetTextWidth( text ) / 2, HudScreenY( Hud->orbNumY ), text, C_0_White, OnScreenTextOutline );
}

//----- (thmod) -----------------------------------------------------------
// The 56x56 icon of the classic panel at its own size. Its dark margin goes under the frame, which is put back.
void HudCompact_DrawSpell( int iconIndex, int spellType )
{
	enum { SIZE = 56, OPENING_X = 6, OPENING_Y = 6, OPENING = 43 };
	const HudRect& r = Hud->spell;
	uchar* at = SurfaceAt( r.x, r.y );
	uchar frame[ SIZE ][ SIZE ];
	for( int y = 0; y < SIZE; ++y ) memcpy( frame[ y ], at + y * WorkingWidth, SIZE );
	DrawSpellIcon( HudScreenX( r.x ) + Screen_LeftBorder, HudScreenY( r.y + SIZE - 1 ) + Screen_TopBorder, Data_SpelIconCEL, iconIndex, SIZE, spellType );
	for( int y = 0; y < SIZE; ++y ){
		const bool isOpening = y >= OPENING_Y && y < OPENING_Y + OPENING;
		uchar* row = at + y * WorkingWidth;
		memcpy( row, frame[ y ], isOpening ? OPENING_X : SIZE );
		if( isOpening ) memcpy( row + OPENING_X + OPENING, frame[ y ] + OPENING_X + OPENING, SIZE - OPENING_X - OPENING );
	}
}

//----- (thmod) -----------------------------------------------------------
// As DrawBeltInventory (Item.cpp). The pictures always come from the 8-bit sheets: replacement
// art (ItemOverlay.cpp) has the size of the inventory cells.
void HudCompact_DrawBelt()
{
	extern bool InventoryTurnOffRedColorItems, InventoryBackgroundOldStyle;
	Player& player = Players[ CurrentPlayerIndex ];
	const int cellW = Hud->beltCellW, cellH = Hud->beltCellH;
	const bool isHeldItem = ! TalkPanelMode && IsHeldItemForBelt( player.ItemOnCursor );
	for( int i = 0; i < IS_8_Belt_Count; ++i ){
		const int guiX = Hud->beltX[ i % Hud->beltCols ], guiY = Hud->beltY[ i / Hud->beltCols ];
		uchar* cell = SurfaceAt( guiX, guiY );
		const int left = HudScreenX( guiX ) + Screen_LeftBorder, bottomRow = HudScreenY( guiY + cellH - 1 ) + Screen_TopBorder;
		if( isHeldItem ){ // where it can go; brighter under the item
			const int x = CursorX + CurCursorWidth / 2 - HudScreenX( guiX ), y = CursorY + CurCursorHeight / 2 - HudScreenY( guiY );
			const bool isOver = x >= 0 && x < cellW && y >= 0 && y < cellH;
			CustomShadowItemSlot( left, bottomRow, cellW, cellH, ! isOver ? blColor.overcells : player.ItemOnCursor.IsReqMet ? blColor.overslot : blColor.notavailable, 1 );
		}
		const Item& item = player.BeltInventory[ i ];
		if( item.ItemCode == IC_M1_NONE ) continue;
		if( ! isHeldItem ) ShadowItemSlot( left, bottomRow, cellW, cellH, InventoryBackgroundOldStyle ? 0 : GetItemBackgroundColorType( item ) );

		int graphicValue = item.GraphicValue + CM_12_ITEMS_PICS_START;
		const int itemWidth = ItemWidthTable[ graphicValue ];
		char* sheet = GetItemSprites( graphicValue ); // changes graphicValue to the frame of the sheet
		const SmallItem& picture = GetSmallItem( sheet, graphicValue, itemWidth, cellW, cellH );
		const bool isUnderCursor = Cur.InventoryCellID == i + IS_50_47_Belt_Start;
		const uchar border = ! item.IsReqMet ? 229 : item.MagicLevel ? 181 : 197;
		const uchar* colors = item.IsReqMet || InventoryTurnOffRedColorItems || isUnderCursor ? nullptr : &LightTable[ 256 * 16 ]; // red
		auto isSolid = [&]( int x, int y ){ return x >= 0 && x < cellW && y >= -1 && y <= cellH && picture.solid[ ( y + 1 ) * cellW + ( item.mirrorImage ? cellW - 1 - x : x ) ]; };
		for( int y = -2; y <= cellH + 1; ++y ) for( int x = -1; x <= cellW; ++x ){
			uchar& dst = cell[ y * WorkingWidth + x ];
			if( isSolid( x, y ) ){
				const uchar c = picture.pixel[ ( y + 1 ) * cellW + ( item.mirrorImage ? cellW - 1 - x : x ) ];
				dst = colors ? colors[ c ] : c;
			}else if( isUnderCursor && ( isSolid( x - 1, y ) || isSolid( x + 1, y ) || isSolid( x, y - 1 ) || isSolid( x, y + 1 ) ) ) dst = border;
		}
		if( BaseItems[ item.baseItemIndex ].UseOnceFlag && item.IsReqMet && item.ItemCode != IC_11_GOLD )
			DrawDigit( cell + ( cellH - 7 ) * WorkingWidth + cellW - 4, i );
	}
}

//----- (thmod) -----------------------------------------------------------
// The message being typed. It goes to all players (the VOICE buttons are only on the classic chat panel).
void HudCompact_DrawChat()
{
	const auto lines = ChatLines();
	const HudRect box = ChatRect( (int) lines.size() );
	Surface_DrawCEL( HudScreenX( box.x ) + Screen_LeftBorder, HudScreenY( box.y + box.h - 1 ) + Screen_TopBorder, HudChatCEL, Hud->chatFirstPic + (int) lines.size() - 1, box.w );
	uchar* dst = nullptr;
	for( size_t i = 0; i < lines.size(); ++i ){
		dst = SurfaceAt( box.x + CHAT_TEXT_X, box.y + 13 + CHAT_LINE_H * (int) i ); // the bottom row of the letters
		for( const char* p = lines[ i ].first; p < lines[ i ].second; ){
			int letter, w;
			p += ChiNextSmall( (const uchar*) p, &letter, &w );
			if( letter ) DrawLetter( int( dst - WorkingSurface ), letter, C_0_White );
			dst += w + 1;
		}
	}
	const char* end = lines.back().second;
	if( *end ) TalkPanelMessage[ end - TalkPanelMessage ] = 0; // no room for more, as on the classic panel
	const int spinX = min( TextWidth( lines.back().first, end ), ChatTextW() - 12 );
	Surface_DrawCelTo( SurfaceAt( box.x + CHAT_TEXT_X + spinX, box.y + 13 + CHAT_LINE_H * ( (int) lines.size() - 1 ) ), PentSpn2CELPtr, PentSpn2PicIndex, 12 );
	if( IsMainDraw ) PentSpn2PicIndex = ( PentSpn2PicIndex & 7 ) + 1;
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_AddUiRects()
{
	auto add = []( const HudRect& r, int y ){
		DisplayObject rect;
		SetupDisplayObject( rect, HudScreenX( r.x ), HudScreenY( r.y + y ), r.w, r.h );
		HeatMask_AddUiRect( rect );
	};
	for( const HudRect& r: ThePanel().uiRects ) add( r, HUD_ART_Y );
	for( const Button& b: Buttons ) if( b.active && b.y < Hud->art.y ) add( { b.x, b.y, b.w, b.h }, 0 );
	if( TalkPanelMode ) add( ChatRect( (int) ChatLines().size() ), 0 );
}

//----- (thmod) -----------------------------------------------------------
bool HudCompact_IsOver( int x, int y )
{
	x -= HudScreenX( 0 );
	y -= HudScreenY( 0 );
	for( const Button& b: Buttons ) if( b.active && IsInside( { b.x, b.y, b.w, b.h }, x, y ) ) return true;
	if( TalkPanelMode && IsInside( ChatRect( (int) ChatLines().size() ), x, y ) ) return true;
	y -= HUD_ART_Y;
	return x >= 0 && x < ART_W && y >= 0 && y < ART_H && ThePanel().full.solid[ y ][ x ];
}

//----- (thmod) -----------------------------------------------------------
// The automap is drawn over the finished frame: these pixels it must leave out
bool HudCompact_HidesMap( int x, int y )
{
	if( ! HudCompact_IsNear( x, y, x, y ) ) return false;
	if( HudCompact_IsOver( x, y ) ) return true;
	x -= HudScreenX( 0 );
	y -= HudScreenY( 0 );
	return IsInside( Hud->statUp, x, y ) && Players[ CurrentPlayerIndex ].AvailableLvlPoints
	    || IsInside( Hud->perkUp, x, y ) && getPlayerPerksPointsLeft( PERK_TYPE_COMMON ) > 0;
}

//----- (thmod) -----------------------------------------------------------
bool HudCompact_IsNear( int x0, int y0, int x1, int y1 )
{
	const HudRect& a = Hud->art;
	return x1 >= HudScreenX( a.x ) && x0 < HudScreenX( a.x + a.w ) && y1 >= HudScreenY( min( ChatRect( Hud->chatLines ).y, min( Hud->statUp.y, a.y ) ) ); // the highest part
}

//----- (thmod) -----------------------------------------------------------
// Parts of the panel in front of the glass (horns, head) and around it: AnimOrbs draws them again over the moving globes
bool HudCompact_IsGlobeFront( int x, int y )
{
	x -= HudScreenX( 0 );
	y -= HudScreenY( HUD_ART_Y );
	return x >= 0 && x < ART_W && y >= 0 && y < ART_H && ThePanel().front.solid[ y ][ x ];
}

//----- (thmod) -----------------------------------------------------------
// Called by DrawInfoPanel in place of drawing the text field
void HudCompact_QueueInfoTip()
{
	InfoTip.clear();
	if( ! SelectCurSpellMode ){
		if( Cur.GraphicsID >= CM_12_ITEMS_PICS_START ) return; // the item is on the cursor, no need to name it
		if( ! MaybeNeedDrawInfoPanel && ! IswarpUnderCursor && Cur.ObjectIndex == -1 && Cur.playerIndex == -1 ){
			const bool isTown = ! Dungeon->genType && ! Dungeon->isQuest;
			if( CurMon != -1 ? ! isTown && ShowMonsterHealthBar : Cur.ItemID != -1 && ( IsAltPressed || AltHighlight ) ) return; // it has its bar / its label
		}
	}
	InfoTipColor = CurFontColor;
	if( InfoPanelHeader[ 0 ] ) InfoTip.push_back( InfoPanelHeader );
	for( int i = 0; i < InfoPanelLinesUsed; ++i ) if( InfoPanel4Lines[ i ][ 0 ] ) InfoTip.push_back( InfoPanel4Lines[ i ] );
}

//----- (thmod) -----------------------------------------------------------
void HudCompact_DrawInfoTip()
{
	if( InfoTip.empty() ) return;
	Tooltip_DrawOnce( InfoTip, InfoTipColor );
	InfoTip.clear();
}
