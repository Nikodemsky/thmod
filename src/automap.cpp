#include "stdafx.h"

short LevelAutomapData[512];// 004D03A0
int MapRowPos;// 004D07A0
int MapColPos;// 004D07A4
int AutomapMode;// 004D07A8
char AutomapZoomOffset[42];// 004D07B0
char AutoMap[ 40 ][ 40 ];// 004D07D0
int AutomapZoomFactor;// 004D0E10
int AutomapRow;// 004D0E14
int AutomapCol;// 004D0E18
int AutomapZoom32;// 004D0E1C
int AutomapZoom16;// 004D0E20
int AutomapZoom8;// 004D0E24
int AutomapZoom4;// 004D0E28
int AutomapZoom2;// 004D0E2C

unsigned int AutomapPointsCount = 0;
unsigned int AutomapLinePointsCount = 0;
line_vertex AutomapPoints[20000];
line_vertex AutomapLines[10000];

int AutomapRotated;

// (th4) AUTOMAP SHADOW (config AutomapShadow, local only -- nothing here is synced or saved): the map
// lines of DrawAutoMap's cell loop are drawn twice, first as a black copy shifted one pixel right
// and down, then normally on top. AutomapDrawLine and AutomapDrawPoint1 do the shifting and
// recolouring while AutomapShadowPass is set, in both of their paths (the D3D line / point lists
// used with MapBlend, and the software Bresenham into the 8-bit frame), so the shadow keeps the
// map's transparency. Players, monsters and items on the map are not shadowed.
bool AutomapShadowPass = false;

// (thmod) STAIR LABELS (config StairLabels, local only -- nothing here is synced or saved): a small
// white glyph is drawn just right of each staircase on the automap / minimap, telling where it leads:
//   arrow up = previous level, arrow down = next level (and town doors into dungeons),
//   T = town, Q = quest dungeon entrance, E = exit from a quest dungeon.
// The kind comes from the level's Warps list, not from the stairs drawing. Each warp is matched to the
// right-most stairs cell (LevelAutomapData BIT(16)) within 2 automap cells of it, so the label sits next to
// the whole staircase; warps without stairs art (portals, town doors) are labelled at their own cell.
// Glyphs are drawn with AutomapDrawLine, so they scale with the zoom and get the AUTOMAP SHADOW pass
// and the MapBlend transparency like every other map line.
// Quest dungeon entrances that are not warps (Quests[].row/col, entered by stepping on them, e.g. the
// Church Sacristy door) get the Q too, and their door / doorway square is drawn in orange (QUEST ENTRY COLOR).
enum STAIR_LABEL: char { SL_NONE, SL_UP, SL_DOWN, SL_TOWN, SL_QUEST, SL_EXIT };
static char StairLabelAt[ Map_40 ][ Map_40 ];
static bool QuestEntryAt[ Map_40 ][ Map_40 ];  // cells whose map lines are drawn in QuestEntryColor
const uchar QuestEntryColor = 211;             // orange of C_4_Orange text ("Seeing: N"): 208-221; 209 = its brightest, too close to the yellow doors
static uchar AutomapColorOverride = 0;         // 0 = normal colours in AutomapDrawStaticObject
struct StairLabelPos { int x, y; char kind; int cellX, cellY; ushort flags; bool square; };
static StairLabelPos StairLabelQueue[ 64 ];
static int StairLabelCount = 0;

static char StairLabelKind( const Warp& warp )
{
	if( warp.destDungeon == DUN_0_TOWN || warp.GameMessage == WM_1032_RETURN_TO_TOWN ) return SL_TOWN;
	switch( warp.GameMessage ){
	case WM_1026_NEXT_DUNGEON:
	case WM_1031_GOTO_DUNGEON:              return SL_DOWN;
	case WM_1027_PREV_DUNGEON:              return SL_UP;
	case WM_1028_RETURN_FROM_QUEST_DUNGEON: return SL_EXIT;
	case WM_1029_GOTO_QUEST_DUNGEON:        return SL_QUEST;
	default:                                return SL_NONE;
	}
}

// nearest door / doorway / pillar square within 1 cell of (row0, col0); false if there is none
static bool FindEntrySquare( int row0, int col0, int& outRow, int& outCol )
{
	int bestDist = 99;
	for( int dr = -1; dr <= 1; ++dr ) for( int dc = -1; dc <= 1; ++dc ){
		int row = row0 + dr, col = col0 + dc;
		if( ! In40(row, col) ) continue;
		ushort flags = GetStaticObjectFlags(row, col, 0);
		bool isSquare = (flags & (BIT(9)|BIT(10)|BIT(11)|BIT(12))) || (flags & 0xF) == 1;
		int dist = abs(dr) + abs(dc);
		if( isSquare && dist < bestDist ){ bestDist = dist; outRow = row; outCol = col; }
	}
	return bestDist != 99;
}

static void StairLabels_Build()
{
	memset( StairLabelAt, 0, sizeof StairLabelAt );
	memset( QuestEntryAt, 0, sizeof QuestEntryAt );
	StairLabelCount = 0;
	if( ! StairLabels ) return;
	for( const Warp& warp: Warps ){
		char kind = StairLabelKind( warp );
		if( kind == SL_NONE ) continue;
		int row0 = (warp.Row - MapDirty_16) >> 1;
		int col0 = (warp.Col - MapDirty_16) >> 1;
		int bestRow = row0, bestCol = col0, bestScore = -1000000;
		for( int dr = -2; dr <= 2; ++dr ) for( int dc = -2; dc <= 2; ++dc ){
			int row = row0 + dr, col = col0 + dc;
			if( ! In40(row, col) || ! (GetStaticObjectFlags(row, col, 0) & BIT(16)) ) continue;
			// screen x grows with (row - col): prefer the right-most stairs cell, then the upper one
			int score = (row - col) * 64 - (row + col);
			if( score > bestScore ){ bestScore = score; bestRow = row; bestCol = col; }
		}
		// a quest entrance warp without stairs art: colour its door / doorway square instead
		if( kind == SL_QUEST && bestScore == -1000000 && FindEntrySquare(row0, col0, bestRow, bestCol) ){
			QuestEntryAt[ bestRow ][ bestCol ] = true;
		}
		if( In40(bestRow, bestCol) ) StairLabelAt[ bestRow ][ bestCol ] = kind;
	}
	// quest dungeon entrances that live in Quests[], not in Warps (same conditions as the "To ..." hover text,
	// ShowDungeonEntryDescriptionsFromQuestLocEntries in Quests.cpp)
	for( int questIndex = 0; questIndex < Quest_Count; ++questIndex ){
		const Quest& quest = Quests[ questIndex ];
		if( quest.dungeonStart != Dungeon || quest.questDungeon == DUN_NO || quest.status == QS_0_NO ) continue;
		if( questIndex == Q_15_ARCHBISHOP_LAZARUS && quest.status2 < LQS_3_MAKE_PORTAL_TO_UNHOLY_ALTAR ) continue;
		if( questIndex == Q_9_VALOR && ! IsValorVaultOpen() ) continue;
		int row0 = (quest.row - MapDirty_16) >> 1;
		int col0 = (quest.col - MapDirty_16) >> 1;
		// the entrance is usually a door / doorway square right at the spot; take the nearest such cell
		int bestRow = row0, bestCol = col0;
		bool square = FindEntrySquare(row0, col0, bestRow, bestCol);
		if( ! In40(bestRow, bestCol) ) continue;
		if( square ) QuestEntryAt[ bestRow ][ bestCol ] = true;
		StairLabelAt[ bestRow ][ bestCol ] = SL_QUEST;
	}
}

static void StairLabels_Queue( int mapX, int mapY, int x, int y )
{
	if( ! In40(mapX, mapY) ) return;
	char kind = StairLabelAt[ mapX ][ mapY ];
	if( kind == SL_NONE || StairLabelCount >= (int)countof(StairLabelQueue) ) return;
	if( IsNotMapOpen && ! AutoMap[ mapX ][ mapY ] ) return; // not explored yet
	// anchor = right edge and vertical centre of what AutomapDrawStaticObject draws in this cell
	ushort flags = GetStaticObjectFlags(mapX, mapY, 0);
	int rightX, centerY;
	if( flags & BIT(16) ){                                  // stairs icon
		rightX = x + AutomapZoom8 + AutomapZoom4; centerY = y + 1;
	}else if( flags & BIT(10) ){                            // door on the main diagonal (square x .. x+16)
		rightX = x + AutomapZoom16;                centerY = y - AutomapZoom4;
	}else if( flags & BIT(9) ){                             // door on the secondary diagonal (square x-16 .. x)
		rightX = x;                                centerY = y - AutomapZoom4;
	}else{                                                  // doorway / pillar square or anything else (x-8 .. x+8)
		rightX = x + AutomapZoom8;                 centerY = y - AutomapZoom4;
	}
	StairLabelQueue[ StairLabelCount++ ] = { rightX, centerY, kind, x, y, flags, QuestEntryAt[ mapX ][ mapY ] };
}

// glyph polylines on a 60 x 100 grid (width 0.6 of the height), {-1,-1} ends a stroke
static const short StairGlyph[][32] = {
	/* SL_NONE  */ { -1 },
	/* SL_UP    */ { 30,0, 30,100, -1,-1,  0,35, 30,0, 60,35, -1 },
	/* SL_DOWN  */ { 30,0, 30,100, -1,-1,  0,65, 30,100, 60,65, -1 },
	/* SL_TOWN  */ { 0,0, 60,0, -1,-1,  30,0, 30,100, -1 },
	/* SL_QUEST */ { 15,0, 45,0, 60,20, 60,80, 45,100, 15,100, 0,80, 0,20, 15,0, -1,-1,  35,70, 65,105, -1 },
	/* SL_EXIT  */ { 60,0, 0,0, 0,100, 60,100, -1,-1,  0,50, 45,50, -1 },
};

static void StairLabels_Draw()
{
	// palette 240 = (243,243,243) in every level palette; NOT 255 -- palette.cpp forces entry 255 to (5,5,5) at runtime
	const uchar white = 240;
	int iconW = AutomapZoom16 + AutomapZoom8 + AutomapZoom4;   // width of the 4-line stairs icon
	int h = max( 6, (iconW * 3 + 5) / 10 );                    // ~30% of it, never below a readable 6 px
	for( int n = 0; n < StairLabelCount; ++n ){
		const StairLabelPos& p = StairLabelQueue[ n ];
		if( p.square ){
			// QUEST ENTRY COLOR: redraw the entrance square in orange on top of everything drawn in this pass,
			// so it wins even where a neighbouring cell draws the same square in the normal colour
			int x = p.cellX, y = p.cellY, z8 = AutomapZoom8, z4 = AutomapZoom4;
			int cx;                                                           // centre x of the square
			if( p.flags & (BIT(10)|BIT(14)) )      cx = x + z8;               // door on the main diagonal
			else if( p.flags & (BIT(9)|BIT(13)) )  cx = x - z8;               // door on the secondary diagonal
			else                                   cx = x;                    // doorway / pillar square
			AutomapDrawLine( cx, y - z8, cx - z8, y - z4, QuestEntryColor );
			AutomapDrawLine( cx, y - z8, cx + z8, y - z4, QuestEntryColor );
			AutomapDrawLine( cx, y,      cx - z8, y - z4, QuestEntryColor );
			AutomapDrawLine( cx, y,      cx + z8, y - z4, QuestEntryColor );
		}
		int lx = p.x + max( 3, AutomapZoom4 ); // just right of the icon
		int ty = p.y - h / 2;                  // centred on it
		const short* g = StairGlyph[ p.kind ];
		bool pen = false;
		int px = 0, py = 0;
		for( int i = 0; i + 1 < (int)countof(StairGlyph[0]); ){
			if( g[ i ] == -1 ){
				if( g[ i + 1 ] != -1 ) break;    // {-1}: end of glyph
				pen = false; i += 2; continue;   // {-1,-1}: end of stroke
			}
			int x = lx + (g[ i ] * h + 50) / 100;
			int y = ty + (g[ i + 1 ] * h + 50) / 100;
			if( pen ) AutomapDrawLine( px, py, x, y, white );
			px = x; py = y; pen = true; i += 2;
		}
	}
}
uchar AutomapCurrentDrawColor;
int Xofs, Yofs; // Player center on screen buf ( x + Screen_LeftBorder, y + ScreenTopEnd ) 

enum Automap_Param
{
	Default_MiniMapBigX = 382, // 318 + Screen_LeftBorder, but hack for registry option compatibility, fix after moving option to config ?
	Default_MiniMapBigY = 98, // TODO: check why it less then Screen_TopBorder
	Default_MiniMapSmallX = 222, // TODO: should be 158 + Screen_LeftBorder, but hack for registry option compatibility, fix after moving option to config ?
	Default_MiniMapSmallY = 130, // TODO: check why it less then Screen_TopBorder
	Default_AutomapTransparency = 191
};

int MiniMapBigX = Default_MiniMapBigX + 64;
int MiniMapBigY = Default_MiniMapBigY;
int MiniMapSmallX = Default_MiniMapSmallX + 64;
int MiniMapSmallY = Default_MiniMapSmallY;
uint AutomapTransparency = Default_AutomapTransparency;

void LoadMapConfig()
{
	bool loaded = SRegLoadValue( "Hellfire", "Minimap Big X",   0, &MiniMapBigX);
	MiniMapBigX += 64;
	if( ! loaded                                                            || MiniMapBigX   < 0 || MiniMapBigX   > ScreenWidth  ) MiniMapBigX   = Default_MiniMapBigX + 64;
	if( ! SRegLoadValue( "Hellfire", "Minimap Big Y",   0, &MiniMapBigY   ) || MiniMapBigY   < 0 || MiniMapBigY   > ScreenHeight ) MiniMapBigY   = Default_MiniMapBigY;

	loaded = SRegLoadValue( "Hellfire", "Minimap Small X", 0, &MiniMapSmallX);
	MiniMapSmallX += 64;
	if( ! loaded                                                            || MiniMapSmallX < 0 || MiniMapSmallX > ScreenWidth  ) MiniMapSmallX = Default_MiniMapSmallX + 64;
	if( ! SRegLoadValue( "Hellfire", "Minimap Small Y", 0, &MiniMapSmallY ) || MiniMapSmallY < 0 || MiniMapSmallY > ScreenHeight ) MiniMapSmallY = Default_MiniMapSmallY;

	if( !SRegLoadValue( "Hellfire", "Automap Transparency", 0, (int*)&AutomapTransparency ) ) AutomapTransparency = Default_AutomapTransparency;
}

void SaveMapConfig()
{
	SRegSaveValue( "Hellfire", "Minimap Big X",   0, MiniMapBigX - 64   );
	SRegSaveValue( "Hellfire", "Minimap Big Y",   0, MiniMapBigY );
	SRegSaveValue( "Hellfire", "Minimap Small X", 0, MiniMapSmallX - 64 );
	SRegSaveValue( "Hellfire", "Minimap Small Y", 0, MiniMapSmallY );
	SRegSaveValue( "Hellfire", "Automap Transparency", 0, AutomapTransparency );
}

//----- (00401D1D) --------------------------------------------------------
void ResetAutoMap()
{
	AutomapMode = 1;
	AutomapZoomFactor = 50;
	AutomapZoom32 = 32;
	AutomapZoom16 = 16;
	AutomapZoom8 = 8;
	AutomapZoom4 = 4;
	AutomapZoom2 = 2;
}

// (fixes) RAVENHOLM MAP: Ravenholm is a quest level built from the town's tiles, and the town has no .AMP (the game
// never drew a map of Tristram), so its automap and minimap showed only the arrow and the portal. Its map is drawn
// from the collision instead, in the dungeon maps' style:
//   - only the village inside its outer stone fences. kRavenMapRegion is traced around them on the map render (it
//     runs over the fences or just outside); what can be walked to from outside it -- up to RAVEN_MAP_STRIP steps
//     in, through walkable cells -- and the obstacles touching that are the void; the area is the biggest
//     4-connected piece of the rest (pockets between double fences are void too);
//   - its border: ONE line (the outer fence's inner face, or the area's edge) and a band of dots 4 dots wide behind
//     it (2 cells x the 2 dots a cell has across; the 4 dots of a cell continue the 16-dot pattern of
//     AutomapDrawStaticObject's 40x40 square);
//   - inside: lines along the walk-blocking cells that border walkable ones -- the houses, the mausoleum, the inner
//     fences, the river. Trees, rocks, the cauldron and other small obstacles are left out (kRavenMapSmall: their
//     pieces; then any blocking patch under RAVEN_MAP_MIN_CELLS cells), except inside the houses' footprints.
// Only explored cells (DoVision's CF_128_DISCOVERED), unless the config says map=open. Edges in one straight row are
// drawn as one line: AutomapLines[] holds 5000 lines and the map is drawn twice (AUTOMAP SHADOW). A row is cut where
// it leaves the screen, as AutomapDrawLine drops a whole line with an end outside it.
void AutoMapIsometricCalc(int row, int col, int& x, int& y); // defined further down

enum { RM_AREA = 1, RM_WALL = 2, RM_VOID = 4, RM_BAND = 8, RM_REGION = 16, RM_BLOCK = 32,
	RAVEN_MAP_MIN_CELLS = 8, RAVEN_MAP_STRIP = 3, RAVEN_MAP_BAND = 2 };
static uchar RavenMap[ 112 ][ 112 ];
static bool RavenMapReady = false;	// built at the first draw after InitDungeonAutomapData

static const uchar kRavenMapRegion[][3] = {	// row, first col, last col: around the village's outer fences
	{11,56,72}, {11,74,80}, {11,82,88}, {11,92,95}, {12,51,96}, {13,51,96}, {14,51,97}, {15,51,97}, {16,51,97}, {17,51,97},
	{18,51,97}, {19,51,96}, {20,51,96}, {21,51,96}, {22,52,96}, {23,52,96}, {24,52,96}, {25,52,96}, {26,52,96}, {27,52,96},
	{28,52,96}, {29,52,97}, {30,52,97}, {31,52,97}, {32,52,97}, {33,48,97}, {34,48,97}, {35,48,97}, {36,48,97}, {37,48,97},
	{38,48,97}, {39,48,97}, {40,48,97}, {41,47,96}, {42,47,96}, {43,48,97}, {44,48,97}, {45,47,97}, {46,47,97}, {47,48,97},
	{48,48,97}, {49,47,97}, {50,47,97}, {51,47,97}, {52,47,96}, {53,48,96}, {54,48,96}, {55,47,96}, {56,47,96}, {57,47,96},
	{58,47,96}, {59,47,96}, {60,46,96}, {61,46,96}, {62,46,96}, {63,46,96}, {64,46,96}, {65,44,97}, {66,44,97}, {67,44,97},
	{68,44,97}, {69,43,97}, {70,43,96}, {71,43,96}, {72,43,96}, {73,43,96}, {74,43,96}, {75,43,97}, {76,43,97}, {77,43,97},
	{78,43,97}, {79,43,97}, {80,43,97}, {81,44,97}, {82,44,97}, {83,43,97}, {84,43,97}, {85,43,97}, {86,43,97}, {87,43,97},
	{88,44,97}, {89,44,97}, {90,44,97}, {91,44,96}, {92,43,96}, {93,44,97}, {94,43,97}, {95,44,97}, {96,44,97}, {97,45,49},
	{97,52,55}, {97,58,60}, {97,62,66}, {97,74,89}, {97,91,96}, {98,54,54}, {98,64,64}, {98,77,78}, {99,53,53}, {99,55,55},
	{99,77,79}, {100,55,55} };

static const int kRavenStepR[4] = { 1, -1, 0, 0 }, kRavenStepC[4] = { 0, 0, 1, -1 };

// 4-connected piece from (r, c) through cells with all of `through` and none of `stop`; returns its size, cells in queue
static int RavenMap_Piece( int r, int c, uchar through, uchar stop, bool (&mark)[ 112 ][ 112 ], short* queue )
{
	int tail = 0;
	queue[ tail++ ] = (short)( r * 112 + c ); mark[ r ][ c ] = true;
	for( int head = 0; head < tail; ){
		const int cell = queue[ head++ ], cr = cell / 112, cc = cell % 112;
		for( int k = 0; k < 4; ++k ){
			const int nr = cr + kRavenStepR[k], nc = cc + kRavenStepC[k];
			if( nr < 0 || nr >= 112 || nc < 0 || nc >= 112 || mark[ nr ][ nc ] ) continue;
			const uchar m = RavenMap[ nr ][ nc ];
			if( ( m & through ) != through || ( m & stop ) ) continue;
			mark[ nr ][ nc ] = true; queue[ tail++ ] = (short)( nr * 112 + nc );
		}
	}
	return tail;
}

// (thmod) WHAT THE MAP DRAWS, as lists: AutomapDrawCollisionMap used to test all 112 x 112 cells three times per pass, two
// passes a frame (~1.1 ms, profiler 2026-12-24), though RavenMap changes only here and few cells have an edge.
struct RavenMapEdge { uchar r, c, bits; };		// bits 1: toward col - 1 / row - 1, 2: toward col + 1 / row + 1
static std::vector<RavenMapEdge> RavenMapEdgesC;	// edges facing col -+ 1, in the order the map draws them: by col, then row
static std::vector<RavenMapEdge> RavenMapEdgesR;	// edges facing row -+ 1: by row, then col
static std::vector<RavenMapEdge> RavenMapBand;	// the dotted band
static void RavenMap_BuildLists();

static void RavenMap_Build()
{
	static const ushort kRavenMapSmall[] = {	// trees, rocks, the cauldron, graves ... (pieces of RAVENHOLM / RavenholmDC.dun)
		131, 157, 168, 180, 213, 219, 221, 222, 223, 224, 225, 226, 227, 229, 231, 232, 233, 234, 554, 557, 958,
		959, 963, 966, 970, 971, 974, 975, 978, 990, 994, 995, 999, 1014, 1015, 1018, 1030, 1031, 1034, 1038, 1043, 1233 };
	static const int houses[][4] = {	// house / mausoleum footprints (row0, row1, col0, col1): never thinned out
		{20,33,89,95}, {50,66,89,95}, {78,83,89,94}, {44,48,63,74}, {64,68,67,71}, {56,60,76,80}, {82,85,51,55} };
	static short queue[ 112 * 112 ];
	static bool mark[ 112 ][ 112 ];
	static uchar steps[ 112 ][ 112 ];
	memset( RavenMap, 0, sizeof( RavenMap ) );
	for( auto& a : kRavenMapRegion ) for( int c = a[1]; c <= a[2]; ++c ) RavenMap[ a[0] ][ c ] = RM_REGION;
	// blocking cells; walls = blocking region cells, small obstacles left out
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		const int piece = FineMap[ r ][ c ];
		if( !TileBlockWalking[ piece ] ) continue;
		RavenMap[ r ][ c ] |= RM_BLOCK;
		if( !( RavenMap[ r ][ c ] & RM_REGION ) ) continue;
		bool isSmall = false;
		for( ushort s : kRavenMapSmall ) if( piece == s ){ isSmall = true; break; }
		if( isSmall ) for( auto& h : houses ) if( r >= h[0] && r <= h[1] && c >= h[2] && c <= h[3] ){ isSmall = false; break; }
		if( !isSmall ) RavenMap[ r ][ c ] |= RM_WALL;
	}
	// patches of walls smaller than RAVEN_MAP_MIN_CELLS are small obstacles too
	memset( mark, 0, sizeof( mark ) );
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( !( RavenMap[ r ][ c ] & RM_WALL ) || mark[ r ][ c ] ) continue;
		const int size = RavenMap_Piece( r, c, RM_WALL, 0, mark, queue );
		if( size < RAVEN_MAP_MIN_CELLS ) for( int i = 0; i < size; ++i ) RavenMap[ queue[i] / 112 ][ queue[i] % 112 ] &= ~RM_WALL;
	}
	// the void: outside the region, the walkable cells reached from there in RAVEN_MAP_STRIP steps, the blocking
	// cells next to those (8 neighbours)
	memset( mark, 0, sizeof( mark ) ); memset( steps, 0, sizeof( steps ) );
	int tail = 0;
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( RavenMap[ r ][ c ] & RM_REGION ) continue;
		mark[ r ][ c ] = true; queue[ tail++ ] = (short)( r * 112 + c );
	}
	for( int head = 0; head < tail; ){
		const int cell = queue[ head++ ], cr = cell / 112, cc = cell % 112;
		if( steps[ cr ][ cc ] >= RAVEN_MAP_STRIP ) continue;
		for( int k = 0; k < 4; ++k ){
			const int nr = cr + kRavenStepR[k], nc = cc + kRavenStepC[k];
			if( nr < 0 || nr >= 112 || nc < 0 || nc >= 112 || mark[ nr ][ nc ] || ( RavenMap[ nr ][ nc ] & RM_BLOCK ) ) continue;
			mark[ nr ][ nc ] = true; steps[ nr ][ nc ] = steps[ cr ][ cc ] + 1; queue[ tail++ ] = (short)( nr * 112 + nc );
		}
	}
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ) if( mark[ r ][ c ] ) RavenMap[ r ][ c ] |= RM_VOID;
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( !( RavenMap[ r ][ c ] & RM_BLOCK ) || mark[ r ][ c ] ) continue;
		for( int dr = -1; dr <= 1; ++dr ) for( int dc = -1; dc <= 1; ++dc ){
			const int nr = r + dr, nc = c + dc;
			if( nr >= 0 && nr < 112 && nc >= 0 && nc < 112 && mark[ nr ][ nc ] ) RavenMap[ r ][ c ] |= RM_VOID;
		}
	}
	// the area: the biggest 4-connected piece of the rest
	memset( mark, 0, sizeof( mark ) );
	int bestSize = 0, bestCell = -1;
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( ( RavenMap[ r ][ c ] & RM_VOID ) || mark[ r ][ c ] ) continue;
		const int size = RavenMap_Piece( r, c, 0, RM_VOID, mark, queue );
		if( size > bestSize ){ bestSize = size; bestCell = r * 112 + c; }
	}
	memset( mark, 0, sizeof( mark ) );
	if( bestCell >= 0 ){
		const int size = RavenMap_Piece( bestCell / 112, bestCell % 112, 0, RM_VOID, mark, queue );
		for( int i = 0; i < size; ++i ) RavenMap[ queue[i] / 112 ][ queue[i] % 112 ] |= RM_AREA;
	}
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( RavenMap[ r ][ c ] & RM_AREA ) continue;
		RavenMap[ r ][ c ] |= RM_VOID; RavenMap[ r ][ c ] &= ~RM_WALL;	// only the area's walls are drawn
	}
	// closed pockets: walkable cells walled in on every side (the inside of a house's walls) are filled in as part of
	// the building, so it is drawn as one solid outline instead of a hollow one; pockets that touch the void stay open
	memset( mark, 0, sizeof( mark ) );
	int bestOpen = 0, bestOpenCell = -1;
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( ( RavenMap[ r ][ c ] & ( RM_AREA | RM_WALL ) ) != RM_AREA || mark[ r ][ c ] ) continue;
		const int size = RavenMap_Piece( r, c, RM_AREA, RM_WALL, mark, queue );
		if( size > bestOpen ){ bestOpen = size; bestOpenCell = r * 112 + c; }
	}
	memset( mark, 0, sizeof( mark ) );
	if( bestOpenCell >= 0 ) RavenMap_Piece( bestOpenCell / 112, bestOpenCell % 112, RM_AREA, RM_WALL, mark, queue );
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( ( RavenMap[ r ][ c ] & ( RM_AREA | RM_WALL ) ) != RM_AREA || mark[ r ][ c ] ) continue;
		const int size = RavenMap_Piece( r, c, RM_AREA, RM_WALL, mark, queue );
		bool touchesVoid = false;
		for( int i = 0; i < size && !touchesVoid; ++i ){
			const int pr = queue[ i ] / 112, pc = queue[ i ] % 112;
			for( int dr = -1; dr <= 1; ++dr ) for( int dc = -1; dc <= 1; ++dc ){
				const int nr = pr + dr, nc = pc + dc;
				if( nr >= 0 && nr < 112 && nc >= 0 && nc < 112 && ( RavenMap[ nr ][ nc ] & RM_VOID ) ) touchesVoid = true;
			}
		}
		if( !touchesVoid ) for( int i = 0; i < size; ++i ) RavenMap[ queue[ i ] / 112 ][ queue[ i ] % 112 ] |= RM_WALL;
	}
	// the dotted band: void cells up to RAVEN_MAP_BAND cells from the area (8 neighbours)
	for( int r = 0; r < 112; ++r ) for( int c = 0; c < 112; ++c ){
		if( !( RavenMap[ r ][ c ] & RM_VOID ) ) continue;
		for( int dr = -RAVEN_MAP_BAND; dr <= RAVEN_MAP_BAND; ++dr ) for( int dc = -RAVEN_MAP_BAND; dc <= RAVEN_MAP_BAND; ++dc ){
			const int nr = r + dr, nc = c + dc;
			if( nr >= 0 && nr < 112 && nc >= 0 && nc < 112 && ( RavenMap[ nr ][ nc ] & RM_AREA ) ) RavenMap[ r ][ c ] |= RM_BAND;
		}
	}
	RavenMapReady = true;
	RavenMap_BuildLists();
}

static bool RavenMapShown( int r, int c )
{
	return !IsNotMapOpen || ( FlagMap[ r ][ c ] & CF_128_DISCOVERED );
}

static bool AutomapCellEdgeRaw( int r, int c, int nr, int nc )	// explored or not
{	// an inner wall next to an open area cell, or an open area cell next to the void (the border line)
	if( nr < 0 || nr >= 112 || nc < 0 || nc >= 112 ) return false;
	const uchar m = RavenMap[ r ][ c ], n = RavenMap[ nr ][ nc ];
	return ( m & RM_WALL ) ? ( n & ( RM_AREA | RM_WALL ) ) == RM_AREA
	                       : ( m & RM_AREA ) && ( n & RM_VOID );
}
static bool AutomapCellEdge( int r, int c, int nr, int nc ){ return AutomapCellEdgeRaw( r, c, nr, nc ) && RavenMapShown( r, c ); }

static void RavenMap_BuildLists()	// (thmod) see RavenMapEdge
{
	RavenMapEdgesC.clear(); RavenMapEdgesR.clear(); RavenMapBand.clear();
	for( int a = 0; a < 112; ++a ) for( int b = 0; b < 112; ++b ){
		const uchar bc = ( AutomapCellEdgeRaw( b, a, b, a - 1 ) ? 1 : 0 ) | ( AutomapCellEdgeRaw( b, a, b, a + 1 ) ? 2 : 0 );
		if( bc ) RavenMapEdgesC.push_back( { (uchar)b, (uchar)a, bc } );
		const uchar br = ( AutomapCellEdgeRaw( a, b, a - 1, b ) ? 1 : 0 ) | ( AutomapCellEdgeRaw( a, b, a + 1, b ) ? 2 : 0 );
		if( br ) RavenMapEdgesR.push_back( { (uchar)a, (uchar)b, br } );
		if( RavenMap[ a ][ b ] & RM_BAND ) RavenMapBand.push_back( { (uchar)a, (uchar)b, 0 } );
	}
}

static bool AutomapOnScreen( int x, int y )	// AutomapDrawLine's own bounds
{
	return x >= Screen_LeftBorder && x < WorkingWidth - Screen_RightBorder && y >= Screen_TopBorder && y < WorkingHeight - Screen_BottomBorder;
}

struct AutomapEdgeRun { bool on = false; int x1 = 0, y1 = 0, x2 = 0, y2 = 0; };

static void AutomapEdgeRunEnd( AutomapEdgeRun& run, uchar color )
{
	if( run.on ) AutomapDrawLine( run.x1, run.y1, run.x2, run.y2, color );
	run.on = false;
}

static void AutomapEdgeRunStep( AutomapEdgeRun& run, bool edge, int x1, int y1, int x2, int y2, uchar color )
{
	if( edge && AutomapOnScreen( x1, y1 ) && AutomapOnScreen( x2, y2 ) ){
		if( !run.on ){ run.on = true; run.x1 = x1; run.y1 = y1; }
		run.x2 = x2; run.y2 = y2;
	}else{
		AutomapEdgeRunEnd( run, color );
	}
}

static void AutomapDrawCollisionMap()
{
	if( !RavenMapReady ) RavenMap_Build();
	const uchar color = 200;	// AutomapDrawStaticObject's wall and dot colour
	const int z2 = AutomapZoom2, z4 = AutomapZoom4, z8 = AutomapZoom8;
	// AutoMapIsometricCalc is linear in the cell: x = ox + z8 * ( r - c ), y = oy + z4 * ( r + c )
	int ox = 0, oy = 0;
	AutoMapIsometricCalc( 0, 0, ox, oy );
	// edges facing col - 1 (up-right) and col + 1 (down-left): a row runs along row
	AutomapEdgeRun first, second;
	int line = -1, prev = -2;	// the column (then row) being walked and the last cell drawn in it: a gap ends both runs
	for( const RavenMapEdge *q = RavenMapEdgesC.data(), *end = q + RavenMapEdgesC.size(); q < end; ++q ){
		const int r = q->r, c = q->c, x = ox + z8 * ( r - c ), y = oy + z4 * ( r + c );
		if( c != line || r != prev + 1 ){ AutomapEdgeRunEnd( first, color ); AutomapEdgeRunEnd( second, color ); }
		line = c; prev = r;
		const bool shown = RavenMapShown( r, c );
		AutomapEdgeRunStep( first, shown && ( q->bits & 1 ), x, y - z4, x + z8, y, color );
		AutomapEdgeRunStep( second, shown && ( q->bits & 2 ), x - z8, y, x, y + z4, color );
	}
	AutomapEdgeRunEnd( first, color ); AutomapEdgeRunEnd( second, color );
	// edges facing row - 1 (up-left) and row + 1 (down-right): a row runs along col
	line = -1; prev = -2;
	for( const RavenMapEdge *q = RavenMapEdgesR.data(), *end = q + RavenMapEdgesR.size(); q < end; ++q ){
		const int r = q->r, c = q->c, x = ox + z8 * ( r - c ), y = oy + z4 * ( r + c );
		if( r != line || c != prev + 1 ){ AutomapEdgeRunEnd( first, color ); AutomapEdgeRunEnd( second, color ); }
		line = r; prev = c;
		const bool shown = RavenMapShown( r, c );
		AutomapEdgeRunStep( first, shown && ( q->bits & 1 ), x, y - z4, x - z8, y, color );
		AutomapEdgeRunStep( second, shown && ( q->bits & 2 ), x + z8, y, x, y + z4, color );
	}
	AutomapEdgeRunEnd( first, color ); AutomapEdgeRunEnd( second, color );
	// the dotted band
	for( const RavenMapEdge *q = RavenMapBand.data(), *end = q + RavenMapBand.size(); q < end; ++q ){
		if( !RavenMapShown( q->r, q->c ) ) continue;
		const int x = ox + z8 * ( q->r - q->c ), y = oy + z4 * ( q->r + q->c );
		AutomapDrawPoint1( x, y - z2, color ); AutomapDrawPoint1( x - z4, y, color );
		AutomapDrawPoint1( x + z4, y, color ); AutomapDrawPoint1( x, y + z2, color );
	}
}

//----- (00401D61) --------------------------------------------------------
void InitDungeonAutomapData()
{
	int a2 = 10;
	int i = 1;
	do{
		int x = (a2 << 6) / 90;
		AutomapZoomOffset[ i ] = 2 * ( GUI_PanelWidth / x ) + 1;
		int modX = GUI_PanelWidth % x;
		if( modX ){
			AutomapZoomOffset[ i ] = 2 * ( GUI_PanelWidth / x ) + 2;
		}
		if( modX >= 32 * a2 / 100 ){
			++AutomapZoomOffset[ i ];
		}
		a2 += 5;
		++i;
	}while( i < 41 );
	memset(LevelAutomapData, 0, sizeof( LevelAutomapData ));
	char* levelAmpFile = 0;
	switch( Dungeon->graphType ){
	case DT_1_CHURCH  : levelAmpFile = "Levels\\L1Data\\L1.AMP"; break;
	case DT_2_CATACOMB: levelAmpFile = "Levels\\L2Data\\L2.AMP"; break;
	case DT_3_CAVE    : levelAmpFile = "Levels\\L3Data\\L3.AMP"; break;
	case DT_4_HELL    : levelAmpFile = "Levels\\L4Data\\L4.AMP"; break;
	case DT_5_CRYPT   : levelAmpFile = "NLevels\\L5Data\\L5.AMP"; break;
	case DT_6_ABYSS   : levelAmpFile = "NLevels\\L6Data\\L6.AMP"; break;
	default           :
		if( Dungeon == DUN_44_RAVENHOLM ){ RavenMapReady = false; break; }	// (fixes) RAVENHOLM MAP: no .AMP, but the explored cells start over below
		return;
	}

	if( levelAmpFile ){
		int size;
		char* amp = (char*)LoadFile(levelAmpFile, &size);
		for( int i = 0; i < size; i += 2 ){
			LevelAutomapData[i / 2 + 1] = amp[i] + (amp[i + 1] << 8); // (rt) hardware-independent word load
		}
		FreeMem(amp);
	}

	memset( AutoMap, 0, sizeof( AutoMap ) );
	for( int i = 0; i < 112*112; i++ ){
		FlagMap[ 0 ][ i ] &= ~CF_128_DISCOVERED;
	}
}

//----- (00401EC2) --------------------------------------------------------
void ShiftAutomapUp()
{
	if( AutomapZoomFactor == 15 ){
		if( MiniMapSmallY > 0 ) --MiniMapSmallY;
	}else if( AutomapZoomFactor == 25 ){
		if( MiniMapBigY > 0 ) --MiniMapBigY;
	}else{
		--AutomapRow;
		--AutomapCol;
	}
}

//----- (00401ECF) --------------------------------------------------------
void ShiftAutomapDown()
{
	if( AutomapZoomFactor == 15 ){
		if( MiniMapSmallY < ScreenHeight ) ++MiniMapSmallY;
	}else if( AutomapZoomFactor == 25 ){
		if( MiniMapBigY < ScreenHeight ) ++MiniMapBigY;
	}else{
		++AutomapRow;
		++AutomapCol;
	}
}

//----- (00401EDC) --------------------------------------------------------
void ShiftAutomapLeft()
{
	if( AutomapZoomFactor == 15 ){
		if( MiniMapSmallX > 0 ) --MiniMapSmallX;
	}else if( AutomapZoomFactor == 25 ){
		if( MiniMapBigX > 0 ) --MiniMapBigX;
	}else{
		--AutomapRow;
		++AutomapCol;
	}
}

//----- (00401EE9) --------------------------------------------------------
void ShiftAutomapRight()
{
	if( AutomapZoomFactor == 15 ){
		if( MiniMapSmallX < ScreenWidth ) ++MiniMapSmallX;
	}else if( AutomapZoomFactor == 25 ){
		if( MiniMapSmallX < ScreenWidth ) ++MiniMapBigX;
	}else{
		++AutomapRow;
		--AutomapCol;
	}
}

//----- (th2) -------------------------------------------------------------
void SetAutoMapZoom()
{
	int automapZoom = AutomapZoomFactor == 15 ? (25 * 64) / 100 / 2: (AutomapZoomFactor * 64) / 100;
	AutomapZoom32 = automapZoom;
	AutomapZoom16 = automapZoom / 2;
	AutomapZoom8 = automapZoom / 4;
	AutomapZoom4 = automapZoom / 8;
	AutomapZoom2 = automapZoom / 16;
}

int MinimapZoom = 15;
//----- (00401EF6) --------------------------------------------------------
void ZoomAutomapPlus()
{
	if( IsShiftPressed && MapBlend && DrawMode ){
		AutomapTransparency += 2;
		if( AutomapTransparency > 255u ) AutomapTransparency = 255u;
		return;
	}
	if( AutomapMode == 1 ){
		if( AutomapZoomFactor < 200 ){
			AutomapZoomFactor += 5;
			SetAutoMapZoom();
		}
	}else{
		if( AutomapZoomFactor < 25 ){
			AutomapZoomFactor = 25;
			MinimapZoom = AutomapZoomFactor;
			SetAutoMapZoom();
		}
	}
}

//----- (00401F35) --------------------------------------------------------
void ZoomAutomapMinus()
{
	if( IsShiftPressed && MapBlend && DrawMode ){
		AutomapTransparency -= 2;
		if( AutomapTransparency < 64u ) AutomapTransparency = 64u;
		return;
	}
	if( AutomapMode == 1 ){
		if( AutomapZoomFactor > 50 ){
			AutomapZoomFactor -= 5;
			SetAutoMapZoom();
		}
	}else{
		if( AutomapZoomFactor > 15 ){
			AutomapZoomFactor = 15;
			MinimapZoom = AutomapZoomFactor;
			SetAutoMapZoom();
		}
	}
}

//----- (th2) -------------------------------------------------------------
void CleanAutoMapGraphics()
{
    AutomapPointsCount = 0;
	AutomapLinePointsCount = 0;
}

static void AutomapDrawBattleMarkers(); // (thmod) BATTLE MARKERS, defined below AutoMapIsometricCalc

//----- (00401F72) --------------------------------------------------------
void DrawAutoMap()
{
	CleanAutoMapGraphics();
	
	bool needDisableAutoMap =
                CurrentDialogIndex
                || Speech_IsPanelVisible
                || IsINVPanelVisible
                || IsSpellBookVisible
                || IsCHARPanelVisible
                || IsQUESTPanelVisible
                || IsStashPanelVisible
                || IsVisualTradePanelVisible
                || IsCraftPanelVisible
				|| IsEnchantPanelVisible
				|| IsQuenchPanelVisible
                || IsPerksPanelVisible
				|| IsInfoWindowVisible
				|| IsChatHistoryVisible
                || SelectCurSpellMode
                || IsGoldSplitPanelVisible
                || IsHELPVisible
                || OnScreenMessage::Head != OnScreenMessage::Tail || OnScreenMessage::NotMainDrawing
                || IsPlayerDead
                || GamePaused
                || CurrentMenuWindowPtr
                || IsPopupScreenOpen
				|| IsXinputGuideVisible;
	
	if( needDisableAutoMap ){
	    DrawLevelInfo();
	    return;
    }
	
	if( DevelopMode || Dungeon->genType || Dungeon->isQuest ){ // (rt) the automap could be drawn in town; for now only the arrow is drawn
		//WorkingSurfaceDrawEnd = (WorkingSurface + WorkingHeight * WorkingWidth);/*512*/

		int playerMapRowOffset = (PlayerRowPos - 16) >> 1;// (rt) default position of the arrow and the map relative to us
		int playerMapColOffset = (PlayerColPos - 16) >> 1;

		int fullMapRowPos = AutomapRow + playerMapRowOffset;// (rt) presumably AutomapXPos is the map's x offset relative to the player, and v3 the player's position on the map
		int fullMapColPos = AutomapCol + playerMapColOffset;

		//(rt) MapRowPos = fullMapRowPos;// Assigned, but never read
		//(rt) MapColPos = fullMapColPos;// Again assigned, but not used

		if( fullMapRowPos < 0 ){ //(rt) south-east clamp: x must not exceed the maximum value
			AutomapRow = -playerMapRowOffset;// (rt) If the player's position plus the offset is negative, make it positive
		}else if( fullMapRowPos >= 40 ){ // (rt) north-west clamp: x must not go below 0
			AutomapRow = 39 - playerMapRowOffset;
		}
		if( fullMapColPos < 0 ){ // (rt) north-east clamp: y must not go below 0
			AutomapCol = -playerMapColOffset;
		}else if( fullMapColPos >= 40 ){ //(rt) south-west clamp: y must not exceed the maximum value
			AutomapCol = 39 - playerMapColOffset;
		}

		fullMapRowPos = AutomapRow + playerMapRowOffset;
		fullMapColPos = AutomapCol + playerMapColOffset;
		//(rt) MapRowPos = fullMapRowPos;// Assigned, but never read
		//(rt) MapColPos = fullMapColPos;// Again assigned, but not used
	
		int automapZoomOffset = AutomapZoomOffset[(AutomapZoomFactor /*-50*/) / 5];
		automapZoomOffset *= 2; // (rt) Done so that the map is shown across the whole screen, not part of it. This costs performance
		if( (Scroll.yOfs + PlayerShiftX) + (Scroll.xOfs + PlayerShiftY) ){// (rt) Offset related to the player's current movement
			automapZoomOffset++;
		}

		int mapRowOnPlayer = fullMapRowPos - automapZoomOffset;// (rt) The map x coordinate currently drawn under the player. 0 means the centre of the map
		int mapColOnPlayer = fullMapColPos - 1; // (rt) The map y coordinate currently drawn under the player. 0 means the edge of the map
		int landX = 0; // (rt) position of the map, not of the hero's arrow
		int landY = 0;

		if( automapZoomOffset & 1 ){
			landX = Xofs - AutomapZoom32 * ((automapZoomOffset - 1) >> 1);
			landY = Yofs - AutomapZoom16 * ((automapZoomOffset + 1) >> 1);
		}else{
			landX = Xofs + AutomapZoom16 - (automapZoomOffset >> 1) * AutomapZoom32;
			landY = Yofs - (automapZoomOffset >> 1) * AutomapZoom16 - AutomapZoom8;
		}

		if( PlayerRowPos & 1 ){
			landX -= AutomapZoom8;
			landY -= AutomapZoom4;
		}

		if( PlayerColPos & 1 ){
			landX += AutomapZoom8;
			landY -= AutomapZoom4;
		}
		int xCenter = (AutomapZoomFactor * (Scroll.xOfs + PlayerShiftY) / 100 >> 1) + landX;
		int yCenter = (AutomapZoomFactor * (Scroll.yOfs + PlayerShiftX) / 100 >> 1) + landY;

		if( ScreenWidth == GUI_Width ){
			if( IsINVPanelVisible || IsSpellBookVisible ){
				xCenter -= 160;
			}
			if( IsCHARPanelVisible || IsQUESTPanelVisible ){
				xCenter += 160;
			}
		}

		if( AutomapMode == 2 ){
			automapZoomOffset = AutomapZoomOffset[AutomapZoomFactor/5] * 2;
			xCenter = (AutomapZoomFactor == 15 ? MiniMapSmallX : MiniMapBigX) + AutomapZoom16 - (automapZoomOffset >> 1) * AutomapZoom32;
			yCenter = (AutomapZoomFactor == 15 ? MiniMapSmallY : MiniMapBigY + 2) + 28 * AutomapZoom16 - (automapZoomOffset >> 1) * AutomapZoom16 - AutomapZoom8;
			mapRowOnPlayer = 20 - automapZoomOffset;
			mapColOnPlayer = 20 - 1;
		}
		StairLabels_Build(); // (thmod) STAIR LABELS
		// AUTOMAP SHADOW: pass 0 draws the black shifted copy, pass 1 the map itself
		const int shadowRow0 = mapRowOnPlayer, shadowCol0 = mapColOnPlayer, shadowY0 = yCenter;
		for( int pass = AutomapShadow ? 0 : 1; pass < 2; ++pass ){
		AutomapShadowPass = pass == 0;
		mapRowOnPlayer = shadowRow0; mapColOnPlayer = shadowCol0; yCenter = shadowY0;
		StairLabelCount = 0; // (thmod) STAIR LABELS: re-collected each pass
		for( int j = 0; j < automapZoomOffset * 2; j++){
			int screenx = xCenter;
			for( int i = 0; i < automapZoomOffset; screenx += AutomapZoom32, i++ ){// (rt) Draw half of the map, in a checkerboard pattern
				int mapX = mapRowOnPlayer + i;
				int mapY = mapColOnPlayer - i;
				short staticObjectFlags = GetStaticObjectFlags(mapX, mapY, IsNotMapOpen); // (rt) 1 - only the explored map, 0 - the whole map
				if( staticObjectFlags ){
					if( In40(mapX, mapY) && QuestEntryAt[ mapX ][ mapY ] ) AutomapColorOverride = QuestEntryColor; // (thmod)
					AutomapDrawStaticObject(screenx, yCenter, staticObjectFlags);
					AutomapColorOverride = 0;
				}
				StairLabels_Queue(mapX, mapY, screenx, yCenter); // (thmod) STAIR LABELS
			}
			mapColOnPlayer++; // (rt) The remaining map cells are drawn using this offset.
			screenx = xCenter - AutomapZoom16;
			for( int i = 0; i <= automapZoomOffset; screenx += AutomapZoom32, i++ ){
				int mapX = mapRowOnPlayer + i;
				int mapY = mapColOnPlayer - i;
				short staticObjectFlags = GetStaticObjectFlags(mapX, mapY, IsNotMapOpen); // (rt) 1 - only the explored map, 0 - the whole map
				if( staticObjectFlags ){
					if( In40(mapX, mapY) && QuestEntryAt[ mapX ][ mapY ] ) AutomapColorOverride = QuestEntryColor; // (thmod)
					AutomapDrawStaticObject(screenx, yCenter + AutomapZoom8, staticObjectFlags);
					AutomapColorOverride = 0;
				}
				StairLabels_Queue(mapX, mapY, screenx, yCenter + AutomapZoom8); // (thmod) STAIR LABELS
			}
			mapRowOnPlayer++;
			yCenter += AutomapZoom16;
		}
		StairLabels_Draw(); // (thmod) STAIR LABELS: on top of this pass's map lines
		}
		AutomapShadowPass = false;
		if( Dungeon == DUN_44_RAVENHOLM ){	// (fixes) RAVENHOLM MAP: its own shadow + lines passes, like the map's above
			for( int pass = AutomapShadow ? 0 : 1; pass < 2; ++pass ){ AutomapShadowPass = pass == 0; AutomapDrawCollisionMap(); }
			AutomapShadowPass = false;
		}
		if( Dungeon->genType || Dungeon->isQuest ){
			AutomapDrawPlayers();
		}
		if( Dungeon->genType || Dungeon->isQuest ){
		    for( int summonIndex = 0; summonIndex < SummonMonsters_Count; ++summonIndex ){
		        if( Monsters[summonIndex].Row != 1 && Monsters[summonIndex].Col != 0 && Monsters[summonIndex].CurrentLife > 64 ){
		            AutomapDrawOneMonster( summonIndex, 183 );
                }
            }
        }
		
		if( AutomapMode && MapItem ){
			AutomapDrawItems();
		}
		if( AutomapMode && (Dungeon->genType || Dungeon->isQuest) ){
			AutomapDrawBattleMarkers(); // (thmod) BATTLE MARKERS (config ShowBattleMarkers), on top of the items
		}
		DrawLevelInfo();
		//AutomapZoomFactor = oldAutomapZoomFactor;
	}else{
		DrawLevelInfo();
	}
}

//----- (004021F6) --------------------------------------------------------
void __fastcall AutomapDrawStaticObject(int x, int y, int staticObjectFlags)
{
	const uchar color1 = AutomapColorOverride ? AutomapColorOverride : 200; // (thmod) QUEST ENTRY COLOR
	const uchar color2 = AutomapColorOverride ? AutomapColorOverride : 144;
	if( staticObjectFlags & BIT(15) ){ // (rt) An empty, inaccessible cell. Shown as dots
		AutomapDrawPoint1(x, y, color1);
		AutomapDrawPoint1(x - AutomapZoom4, y - AutomapZoom2, color1);
		AutomapDrawPoint1(x - AutomapZoom4, y + AutomapZoom2, color1);
		AutomapDrawPoint1(x + AutomapZoom4, y - AutomapZoom2, color1);
		AutomapDrawPoint1(x + AutomapZoom4, y + AutomapZoom2, color1);
		AutomapDrawPoint1(x - AutomapZoom8, y, color1);
		AutomapDrawPoint1(x + AutomapZoom8, y, color1);
		AutomapDrawPoint1(x, y - AutomapZoom4, color1);
		AutomapDrawPoint1(x, y + AutomapZoom4, color1);
		AutomapDrawPoint1(x + AutomapZoom4 - AutomapZoom16, y + AutomapZoom2, color1);
		AutomapDrawPoint1(x + AutomapZoom16 - AutomapZoom4, y + AutomapZoom2, color1);
		AutomapDrawPoint1(x - AutomapZoom8, y + AutomapZoom4, color1);
		AutomapDrawPoint1(x + AutomapZoom8, y + AutomapZoom4, color1);
		AutomapDrawPoint1(x - AutomapZoom4, y + AutomapZoom8 - AutomapZoom2, color1);
		AutomapDrawPoint1(x + AutomapZoom4, y + AutomapZoom8 - AutomapZoom2, color1);
		AutomapDrawPoint1(x, y + AutomapZoom8, color1);
	}
	if( staticObjectFlags & BIT(16) ){// (rt) Stairs are drawn
		AutomapDrawLine(x - AutomapZoom4, y - AutomapZoom4 - AutomapZoom2, AutomapZoom8 + x + AutomapZoom4, y + AutomapZoom2, color2);
		AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x + AutomapZoom8, y + AutomapZoom4, color2);
		AutomapDrawLine(x - AutomapZoom8 - AutomapZoom4, y - AutomapZoom2, x + AutomapZoom4, AutomapZoom4 + y + AutomapZoom2, color2);
		AutomapDrawLine(x - AutomapZoom16, y, x, y + AutomapZoom8, color2);
	}
	bool isPobDiagWall = false;
	bool isMainDiagWall = false;
	bool isMainDiagCaveWall = false;
	bool isPobDiagCaveWall = false;
	switch( (staticObjectFlags & 0xF) - 1 ){// (rt) 1111 lower half-byte
		case 0:
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
			break;
		case 1:
		case 4:		isPobDiagWall = true;		break;
		case 2:
		case 5:		isMainDiagWall = true;		break;
		case 3:
			isPobDiagWall = true;
			isMainDiagWall = true;
			break;
		case 7:
			isPobDiagWall = true;
			isMainDiagCaveWall = true;
			break;
		case 8:
			isMainDiagWall = true;
			isPobDiagCaveWall = true;
			break;
		case 9:			isMainDiagCaveWall = true;		break;
		case 10:		isPobDiagCaveWall = true;		break;
		case 11:
			isMainDiagCaveWall = true;
			isPobDiagCaveWall = true;
			break;
		default:
			break;
	}
	if( isPobDiagWall ){// (rt) wall along the secondary diagonal, and some of the columns
		if( staticObjectFlags & BIT(9) ){// (rt) Door entered along the main diagonal
			AutomapDrawLine(x,					y - AutomapZoom8,	x - AutomapZoom4,					y - AutomapZoom8 + AutomapZoom2,	color1);
			AutomapDrawLine(x - AutomapZoom16,	y,					x - AutomapZoom16 + AutomapZoom4,	y - AutomapZoom2,					color1);
			AutomapDrawLine(x - AutomapZoom8,	y - AutomapZoom8,	x - AutomapZoom16,					y - AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y - AutomapZoom8,	x,									y - AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y,					x - AutomapZoom16,					y - AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y,					x,									y - AutomapZoom4,					color2);
		}
		if( staticObjectFlags & BIT(13) ){ // (rt) lattice walls along the secondary diagonal
			AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x - AutomapZoom16, y, color1);
			staticObjectFlags |= BIT(11);
		}
		if( staticObjectFlags & BIT(11) ){ // (rt) Doorways without a door. Shown as squares. Lattice walls are shown this way too.
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
		}
		if( !(staticObjectFlags & (BIT(9)|BIT(11)|BIT(13))) ){ // (rt) The wall itself
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom16, y, color1);
		}
	}
	if( isMainDiagWall ){ // (rt) wall along the main diagonal, and some of the columns
		if( staticObjectFlags & BIT(10) ){ // (rt) Door entered along the secondary diagonal
			AutomapDrawLine(x,					y - AutomapZoom8,	x + AutomapZoom4,					y - AutomapZoom8 + AutomapZoom2,	color1);
			AutomapDrawLine(x + AutomapZoom16,	y,					x + AutomapZoom16 - AutomapZoom4,	y - AutomapZoom2,					color1);
			AutomapDrawLine(x + AutomapZoom8,	y - AutomapZoom8,	x,									y - AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y - AutomapZoom8,	x + AutomapZoom16,					y - AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y,					x,									y - AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y,					x + AutomapZoom16,					y - AutomapZoom4,					color2);
		}
		if( staticObjectFlags & BIT(14) ){ // (rt) lattice walls along the main diagonal
			AutomapDrawLine(x + AutomapZoom8, y - AutomapZoom4, x + AutomapZoom16, y, color1);
			staticObjectFlags |= BIT(12);
		}
		if( staticObjectFlags & BIT(12) ){ // (rt) Doorways without a door. Shown as squares. Lattice walls are shown this way too.
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8, y - AutomapZoom4, color1);
			AutomapDrawLine(x, y, x - AutomapZoom8 + AutomapZoom16, y - AutomapZoom4, color1);
		}
		if( !(staticObjectFlags & (BIT(10)|BIT(12)|BIT(14))) ){ // (rt) The wall itself
			AutomapDrawLine(x, y - AutomapZoom8, x + AutomapZoom16, y, color1);
		}
	}
	if( isMainDiagCaveWall ){
		if( staticObjectFlags & BIT(9) ){ // (rt) Doorway in the caves for passing along the secondary diagonal
			AutomapDrawLine(x,					y + AutomapZoom8,	x - AutomapZoom4,					y + AutomapZoom8 - AutomapZoom2,	color1);
			AutomapDrawLine(x - AutomapZoom16,	y,					x - AutomapZoom16 + AutomapZoom4,	y + AutomapZoom2,					color1);
			AutomapDrawLine(x - AutomapZoom8,	y + AutomapZoom8,	x - AutomapZoom16,					y + AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y + AutomapZoom8,	x,									y + AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y,					x - AutomapZoom16,					y + AutomapZoom4,					color2);
			AutomapDrawLine(x - AutomapZoom8,	y,					x,									y + AutomapZoom4,					color2);
		}else{
			AutomapDrawLine(x, y + AutomapZoom8, x - AutomapZoom16, y, color1); // (rt) main-diagonal wall in the caves (not every one)
		}
	}
	if( isPobDiagCaveWall ){
		if( staticObjectFlags & BIT(10) ){// (rt) Doorway in the caves for passing along the main diagonal
			AutomapDrawLine(x,					y + AutomapZoom8,	x + AutomapZoom4,					y + AutomapZoom8 - AutomapZoom2,	color1);
			AutomapDrawLine(x + AutomapZoom16,	y,					x + AutomapZoom16 - AutomapZoom4,	y + AutomapZoom2,					color1);
			AutomapDrawLine(x + AutomapZoom8,	y + AutomapZoom8,	x,									y + AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y + AutomapZoom8,	x + AutomapZoom16,					y + AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y,					x,									y + AutomapZoom4,					color2);
			AutomapDrawLine(x + AutomapZoom8,	y,					x + AutomapZoom16,					y + AutomapZoom4,					color2);
		}else{
			AutomapDrawLine(x, y + AutomapZoom8, x + AutomapZoom16, y, color1); // (rt) secondary-diagonal wall in the caves (not every one)
		}
	}
}

//----- (TH4) -------------------------------------------------------------
void AutoMapIsometricCalc(int row, int col, int& x, int& y)
{
	if (AutomapMode == 2) {
		x = (AutomapZoomFactor == 15 ? MiniMapSmallX : MiniMapBigX) + AutomapZoom8 * (row - col);
		y = (AutomapZoomFactor == 15 ? MiniMapSmallY : MiniMapBigY) + AutomapZoom4 * (row + col) - AutomapZoom4;
	}else{
		row = row - 2 * AutomapRow - PlayerRowPos;
		col = col - 2 * AutomapCol - PlayerColPos;
		x = AutomapZoom8 * (row - col) + (AutomapZoomFactor * (Scroll.xOfs + PlayerShiftY) / 100 >> 1) + Xofs;
		y = AutomapZoom4 * (row + col) + (AutomapZoomFactor * (Scroll.yOfs + PlayerShiftX) / 100 >> 1) + Yofs - AutomapZoom4;
		if (ScreenWidth == GUI_Width) {
			if (IsINVPanelVisible || IsSpellBookVisible) {
				x -= 160;
			}
			if (IsCHARPanelVisible || IsQUESTPanelVisible) {
				x += 160;
			}
		}
	}
};

int ColorShifter = 0;

// (thmod) BATTLE MARKERS (below): the monsters that get one -- as MonstersActivated(), minus our side
static bool HasBattleMarker( const Monster& monster )
{
	return !monster.speechIndex && monster.ActivationCounter && !( monster.flag & MF_6_FRIENDLY );
}

// (th4) THE LAST MONSTERS MARKER: a red dot on the map for every monster still alive once the level is down to
// its last few (at most 10). Only in Ironman and Survival, or with the config
// ShowObjectsOnMiniMap on -- on purpose (Mordor: those modes are about clearing levels). Its colour was meant to
// cycle (228 + ColorShifter / 2), but ColorShifter++ is commented out in AutomapDrawItems, so it is a steady red.
// WHERE THE TWO MAPS LOOK (AutomapDrawItems below -- the same rules for items and chests):
//   AutomapMode 1, the big automap over the screen: only cells within 8 of the hero, explored or not.
//   AutomapMode 2, the minimap in the corner: the whole level -- items and chests only in cells the player
//     has explored (AutoMap[][], unless config IsNotMapOpen is "open"); THIS MARKER in every cell: the last
//     monsters hide exactly where the player has not been yet, and the marker is there to find them
//     (a player's report, 2026-10-08: the big map showed the last monster, the minimap did not).
// monstersLeft = GetNumberOfMonstersInDungeon(), worked out once per frame by the caller.
static void AutomapDrawLastMonster( int r, int c, int monstersLeft )
{
	if( !( GameMode == GM_IRONMAN || GameMode == GM_SURVIVAL || ShowObjectsOnMiniMap ) ) return;
	const int monLeftMax = 10;
	const int monsterNum = MonsterMap[ r ][ c ];
	if( ShowBattleMarkers && monsterNum && HasBattleMarker( Monsters[ abs( monsterNum ) - 1 ] ) ) return;	// (thmod) its BATTLE MARKER is drawn instead
	if( monstersLeft <= monLeftMax && monsterNum >= SummonMonsters_Count ){
		int x = 0, y = 0;
		AutoMapIsometricCalc( r, c, x, y );
		AutomapDrawOneItem( x, y, 228 + ( ColorShifter / 2 ) ); //flashing_red
	}
}

// (thmod) BATTLE MARKERS (config ShowBattleMarkers, off by default; local only -- nothing synced or saved):
// a pulsing red square -- the item marker, AutomapDrawOneItem -- on the map for every monster the
// "In battle... N monsters" line counts (MonstersActivated() in thehell2.cpp: not a talking monster,
// ActivationCounter set), anywhere on the level and on both maps: AutomapMode 1 (the big automap over the
// screen; AutomapDrawLine drops what falls off-screen) and AutomapMode 2 (the minimap in the corner),
// explored cells or not. Monsters on our side (MF_6_FRIENDLY: the Dark Campaign escort, berserked monsters)
// get none. The config alone switches it, in every game mode; not tied to MapItem (items on the map).
// THE PULSE: the colour slides smoothly along the palette's red ramp, BattleMarkerBright (the brightest red)
// to BattleMarkerDark and back, one cycle every BattleMarkerPulseMs, worked out from GetTickCount (ColorShifter
// is frozen, see above). The square stays on the map the whole time -- it fades, it does not switch off.
// THE LAST MONSTERS MARKER skips a monster that carries a battle marker, so the two squares do not overlap.
const uchar BattleMarkerBright = 224;	// red ramp 224..239, 224 = brightest; 234 is the monster HP-bar red
const uchar BattleMarkerDark = 238;
const int BattleMarkerPulseMs = 1000;

static void AutomapDrawBattleMarkers()
{
	if( !ShowBattleMarkers ) return;
	const int half = BattleMarkerPulseMs / 2;
	const int phase = int( GetTickCount() % BattleMarkerPulseMs );
	const int t = phase < half ? phase : BattleMarkerPulseMs - phase;	// 0 .. half .. 0, a triangle wave
	const uchar color = uchar( BattleMarkerBright + t * ( BattleMarkerDark - BattleMarkerBright ) / half );
	for( int i = SummonMonsters_Count; i < MonstersCount; i++ ){
		const Monster& monster = Monsters[ MonsterIndexes[ i ] ];
		if( !HasBattleMarker( monster ) ) continue;
		const int r = monster.Row, c = monster.Col;
		if( r < 0 || r >= 112 || c < 0 || c >= 112 ) continue;
		int x = 0, y = 0;
		AutoMapIsometricCalc( r, c, x, y );		// the same cell centre the item squares use
		AutomapDrawOneItem( x, y, color );
	}
}

//----- (004029A7) --------------------------------------------------------
void AutomapDrawItems()
{
	//ColorShifter++;
	if (ColorShifter > 22)
		ColorShifter = 0;

	Player& player = Players[CurrentPlayerIndex];
	int yPos = 0;
	int xPos = 0;

	if( player.CurAction == PCA_3_WALK_HORISONTAL ){
		xPos = player.NextRow;
		yPos = player.NextCol;
		if( player.dir == 2 ){
			++xPos;
		}else{
			++yPos;
		}
	}else{
		xPos = player.Row;
		yPos = player.Col;
	}

	int xMin = xPos - 8;
	int yMin = yPos - 8;
	int xMax = xPos + 8;
	int yMax = yPos + 8;
	LimitToRange(xMin, 0, 112);
	LimitToRange(xMax, 0, 112);
	LimitToRange(yMin, 0, 112);
	LimitToRange(yMax, 0, 112);

	if( AutomapMode == 2 ){ if( Dungeon->genType || Dungeon->isQuest ){ xMin = 16; xMax = 96; yMin = 16; yMax = 96; }else{ xMin = 0; xMax = 112; yMin = 0; yMax = 112; } }
	// (th4) THE LAST MONSTERS MARKER (above): the count, once per frame -- it was counted again for every map cell
	const int monstersLeft = GetNumberOfMonstersInDungeon();
	for( int r = xMin; r < xMax; r++ ){
		for( int c = yMin; c < yMax; c++ ){

			int x = 0, y = 0;

			// (th4) the minimap skips cells the player has not explored (AutoMap[] is the 40 x 40 map of them, hence
			// (r - 16) / 2): no items or chests there -- but THE LAST MONSTERS MARKER is drawn there too (above)
			if( AutomapMode == 2 && IsNotMapOpen && (Dungeon->genType || Dungeon->isQuest) && !AutoMap[(r-16)/2][(c-16)/2] ){
				AutomapDrawLastMonster( r, c, monstersLeft );
				continue;
			}
			if( int itemNum = ItemMap[ r ][ c ]; itemNum > 0 ){ //gets in to chunk only if the item is on the floor
				AutoMapIsometricCalc(r, c, x, y);
				uchar color = 129; // (rt) magic items in blue
				Item& item = Items[itemNum - 1];
				if( item.MagicLevel >= ML_2_UNIQUE ) color = 155; // (rt) uniques and sets in orange
					
				if( item.dropType & D_RARE ){
					color = 137; //pink
				}else if( item.MagicLevel == ML_0_USUAL ){
					if( item.socketsAmount > 0 ){
					    color = 248; // socketed items... grey
					}else{
					    color = 240; // white items... white
                    }
				}
					
				if( item.ItemCode == IC_11_GOLD ) color = 147; // gold yellow
				else if (is(item.MagicCode, MC_2_POTION_OF_FULL_HEALING, MC_3_POTION_OF_HEALING)) color = 139; // red healing pots
				else if (is(item.MagicCode, MC_18_POTION_OF_REJUVENATION, MC_19_POTION_OF_FULL_REJUVENATION)) color = 176; // white holy waters
				else if( is( item.MagicCode, MC_6_POTION_OF_MANA, MC_7_POTION_OF_FULL_MANA ) ) UserPotionB ? color = 132 : color = 246; // mana pots blue or grey
				else if( item.MagicCode >= MC_10_ELIXIR_OF_STRENGTH && item.MagicCode <= MC_13_ELIXIR_OF_VITALITY || item.MagicCode == MC_44_SPECTRAL_ELIXIR ) color = 155; // (rt) elixirs in orange, like uniques
				else if( item.MagicCode >= MC_30_OIL_OF_SOMETHING && item.MagicCode <= MC_40_OIL_OF_HARDENING ) color = 152; // oils beige
				AutomapDrawOneItem(x, y, color);
			}

			if ((/*is(DungeonLevelType[DungeonLevel+1], 
				DT_1_CHURCH_OR_CRYPT, 
				DT_2_CATACOMB,
				DT_3_CAVE_OR_ABYSS,
				DT_4_HELL, 
				DT_5_CRYPT, 
				DT_6_ABYSS)
				&& */(GameMode == GM_IRONMAN || GameMode == GM_SURVIVAL))
				|| ShowObjectsOnMiniMap) {		//copy paste position calculation from items to barrels and chests using the same Row/Col loop
				if (int objectNum = ObjectsMap[r][c]) {		//gets in to chunk only if the item is on the floor
					Object& object2 = Objects[objectNum - 1];
					if (!is(object2.BaseObjectIndex, BO_57_POD_URN_BARREL_WITH_DROP,
						BO_58_POD_URN_BARREL_EXPLOSIVE,
						BO_5_SMALL_CHEST,
						BO_6_CHEST,
						BO_7_LARGE_CHEST,
						BO_68_TRAPED_SMALL_CHEST,
						BO_69_TRAPED_CHEST,
						BO_67_DECAPITATED_BODY,
						BO_70_TRAPED_LARGE_CHEST,
						BO_80_CAULDRON,
						BO_48_SARCOPHAGUS)) {
						continue;			//if it's not a barrel or chest, go for next coordinate
					}

					if (!object2.selectable) {
						continue;			//if it's not selectable, go for next coordinate
					}

					if (Objects[ObjectsMap[r][c + 1] - 1].BaseObjectIndex == BO_48_SARCOPHAGUS) { //Sacrophagus occupies 2 tiles, comment out to show them on minimap for now, watch out for bugs.
						continue;			//if it's sarcophagus overlaping, go for next coordinate
					}

					AutoMapIsometricCalc(r, c, x, y);
					int objLeft = GetNumberOfObjectsInDungeon();
					int obj_left_trk = 10;
					if (objLeft <= obj_left_trk) {
						AutomapDrawOneItem(x, y, 240 + (ColorShifter / 2)); //Leftover objects flashing in white when remaining object count is low.
					} else {
						AutomapDrawOneItem(x, y, 243); //lite_grey
					}

					//uchar color;
					//	if (is(object2.BaseObjectIndex, BO_57_POD_URN_BARREL_WITH_DROP, BO_58_POD_URN_BARREL_EXPLOSIVE)) color = 243; //lite_grey
					//	else if (is(object2.BaseObjectIndex, BO_5_SMALL_CHEST, BO_6_CHEST, BO_7_LARGE_CHEST, BO_68_TRAPED_SMALL_CHEST, BO_69_TRAPED_CHEST, BO_70_TRAPED_LARGE_CHEST)) color = 243; //lite_grey
					//	if (object2.selectable) 
					//		AutomapDrawOneItem(x, y, color); //draw barrels and chests
				}
				AutomapDrawLastMonster( r, c, monstersLeft );	// (th4) THE LAST MONSTERS MARKER (above)
			}
		}
	}
}

struct HighlightName
{
	short itemId, row, col, x, y, x_, y_, width, height;
	char magicLevel;
	char text[64];
	HighlightName( short x, short y, short width, short height, short row, short col, short itemId, char magicLevel, const char* text ):
		itemId(itemId), row(row), col(col), x(x), y(y), x_(-1), y_(-1), width(width), height(height), magicLevel( magicLevel )
	{	// (th4) bounded copy: textOnGround is 256 bytes, a long name with the level prefix overflowed text[64]
		strncpy( this->text, text, sizeof( this->text ) - 1 ); this->text[ sizeof( this->text ) - 1 ] = 0;
	}
};
CObjectUnderCursor HighlightedItem;
//----- (004029A7) --------------------------------------------------------
void HighlightItemsNameOnMap()
{
	if (GamePaused) return;

	// (th4) PERFORMANCE, with the on-screen result kept exactly as before:
	//  - the label list is static (cleared, never reallocated) instead of a new vector per frame;
	//  - the overlap solver below is the original one, step for step, but only compares a label
	//    with the earlier labels close enough vertically to ever overlap it (y never changes while
	//    solving -- only x moves), and its "positions already tried" set is a flat array instead
	//    of a std::map allocated per label per frame;
	//  - the solved layout is CACHED: the solver only uses differences between label positions,
	//    so moving the camera shifts every label by the same amount and the solution does not
	//    change. While the same labels are on screen in the same relative places (standing still,
	//    or walking without items entering / leaving the view), last frame's shifts are reused.
	//  - a hard cap on retries per label keeps a pathological pile from stalling the game (the
	//    original could bounce a label between already-tried positions for a very long time).
	char textOnGround[ 256 ];
	static vector<HighlightName> HighlightNames;
	if( HighlightNames.capacity() < MaxItems_255 ) HighlightNames.reserve( MaxItems_255 );
	HighlightNames.clear();
	short zoomFactor = IsZoomDisable ? 1 : 2;
	int textHeight = 13;
	for( int i = 0; i < ItemsCount; i++ ){
		Item& item = Items[ ItemActive[ i ] ];
		int row = (item.MapRow - PlayerRowPos) * zoomFactor;
		int col = (item.MapCol - PlayerColPos) * zoomFactor;
		// items on ground name highlighting
		if( item.ItemCode == IC_11_GOLD ){
			sprintf( textOnGround, L("%i gold"), item.amount );
		} else{
			const bool identified = item.Identified || item.MagicLevel == ML_0_USUAL;
			// (th4) config ShowItemLevelOnGround: "(clvl) Name" for UNIDENTIFIED MAGIC items only
			// (white items count as identified above; unique ML_2 and set ML_3 items are skipped by
			// request -- their requirement is not what players look at). The number is the REQUIRED
			// CHARACTER LEVEL, Item::RequiredLevel -- not the drop level (Item::quality) nor the base
			// item level (BaseItems[].itemLevel). It is already final while the item is unidentified.
			// 0 = no level requirement: no prefix.
			if( ShowItemLevelOnGround && !identified && item.RequiredLevel > 0
			 && item.MagicLevel != ML_2_UNIQUE && item.MagicLevel != ML_3_SET ){
				sprintf(textOnGround, "(%i) %s", (int)item.RequiredLevel, identified ? item.FullMagicalItemName : item.Name);
			}else{
				sprintf(textOnGround, "%s", identified ? item.FullMagicalItemName : item.Name);
			}
		}
		int x = 32 * (row - col) + (200 * zoomFactor * (Scroll.xOfs + PlayerShiftY) / 100 >> 1) + Xofs - Screen_LeftBorder;
		int y = 16 * (row + col) + (200 * zoomFactor * (Scroll.yOfs + PlayerShiftX) / 100 >> 1) + Yofs - Screen_TopBorder - 30;
		DynZoom_WorldToScreen( x, y );	// (th4) DYNAMIC ZOOM: over the item where it is SHOWN (no-op without it)
		int textWidth = GetTextWidth( textOnGround );
		if( x >= 0 && x < ScreenWidth && y - textHeight > 0 && y < ScreenHeight ){
			HighlightNames.emplace_back( x - textWidth / 2, y, textWidth, textHeight, item.MapRow, item.MapCol, ItemActive[ i ], item.MagicLevel, textOnGround );
		}
	}
	enum { borderX = 5 };
	bool highlightItem = false;

	// ---- layout cache (see the note at the top) ----
	int camX = ( 200 * zoomFactor * ( Scroll.xOfs + PlayerShiftY ) / 100 >> 1 ) + Xofs - Screen_LeftBorder;
	int camY = ( 200 * zoomFactor * ( Scroll.yOfs + PlayerShiftX ) / 100 >> 1 ) + Yofs - Screen_TopBorder;
	DynZoom_WorldToScreen( camX, camY );	// (th4) DYNAMIC ZOOM: in the labels' space (the cache compares label - camera)
	static int cacheCount = -1;
	static short cacheId[ MaxItems_255 ], cacheW[ MaxItems_255 ], cacheDx[ MaxItems_255 ];
	static int cacheRelX[ MaxItems_255 ], cacheRelY[ MaxItems_255 ];
	const uint labelCount = (uint)HighlightNames.size();
	bool cacheHit = (int)labelCount == cacheCount && labelCount <= MaxItems_255;
	for( uint i = 0; cacheHit && i < labelCount; ++i ){
		const HighlightName& n = HighlightNames[ i ];
		cacheHit = n.itemId == cacheId[ i ] && n.width == cacheW[ i ] && n.x - camX == cacheRelX[ i ] && n.y - camY == cacheRelY[ i ];
	}
	if( cacheHit ){
		for( uint i = 0; i < labelCount; ++i ){
			HighlightName& n = HighlightNames[ i ];
			n.x_ = n.x + cacheDx[ i ]; n.y_ = n.y;
		}
	}
	static short tried[ 4096 ];				// positions already tried for the current label
	static uint cand[ MaxItems_255 ];			// earlier labels close enough vertically to overlap
	for( uint i = 0, ie = cacheHit ? 0 : labelCount; i < ie; ++i ){
		if( HighlightNames[ i ].x_ == -1 && HighlightNames[ i ].y_ == -1 ){
			HighlightNames[ i ].x_ = HighlightNames[ i ].x; HighlightNames[ i ].y_ = HighlightNames[ i ].y;
		}
		uint candCount = 0;
		for( uint j = 0; j < i; ++j ){
			if( abs( HighlightNames[ j ].y_ - HighlightNames[ i ].y_ ) < HighlightNames[ i ].height + 2 ) cand[ candCount++ ] = j;
		}
		int triedCount = 0;
		auto wasTried = [&]( short pos ){ for( int t = 0; t < triedCount; ++t ) if( tried[ t ] == pos ) return true; return false; };
		auto markTried = [&]( short pos ){ if( triedCount < 4096 && !wasTried( pos ) ) tried[ triedCount++ ] = pos; };
		int guard = 0;
		bool overlap;
		do{
			overlap = false;
			for( uint c = 0; c < candCount; ++c ){
				const uint j = cand[ c ];
				if( abs( HighlightNames[ j ].y_ - HighlightNames[ i ].y_ ) < HighlightNames[ i ].height + 2 ){
					if( HighlightNames[ j ].x_ >= HighlightNames[ i ].x_ && HighlightNames[ j ].x_ - HighlightNames[ i ].x_ < HighlightNames[ i ].width + borderX ){
						overlap = true;
						int newpos = HighlightNames[ j ].x_ - HighlightNames[ i ].width - borderX;
						if( !wasTried( (short)newpos ) ){
							HighlightNames[ i ].x_ = newpos;
							markTried( (short)newpos );
						} else{
							newpos = HighlightNames[ j ].x_ + HighlightNames[ j ].width + borderX;
							HighlightNames[ i ].x_ = newpos;
							markTried( (short)newpos );
						}
					}else if( HighlightNames[ j ].x_ < HighlightNames[ i ].x_ && HighlightNames[ i ].x_ - HighlightNames[ j ].x_ < HighlightNames[ j ].width + borderX ){
						overlap = true;
						int newpos = HighlightNames[ j ].x_ + HighlightNames[ j ].width + borderX;
						if( !wasTried( (short)newpos ) ){
							HighlightNames[ i ].x_ = newpos;
							markTried( (short)newpos );
						}else{
							newpos = HighlightNames[ j ].x_ - HighlightNames[ i ].width - borderX;
							HighlightNames[ i ].x_ = newpos;
							markTried( (short)newpos );
						}
					}
				}
			}
		}while( overlap && ++guard < 20000 );	// (th4) cap: only a pathological pile ever gets near it
	}
	if( !cacheHit ){	// remember this layout for the next frames
		cacheCount = (int)labelCount;
		for( uint i = 0; i < labelCount && i < MaxItems_255; ++i ){
			const HighlightName& n = HighlightNames[ i ];
			cacheId[ i ] = n.itemId; cacheW[ i ] = n.width; cacheRelX[ i ] = n.x - camX; cacheRelY[ i ] = n.y - camY;
			cacheDx[ i ] = (short)( ( n.x_ == -1 && n.y_ == -1 ? n.x : n.x_ ) - n.x );
		}
	}

	for( HighlightName& name: HighlightNames){
		if( name.x_ == -1 && name.y_ == -1 ){
			name.x_ = name.x; name.y_ = name.y;
		}
		int x = name.x_;
		int y = name.y_;
		int bgcolor = 0;
		if( x + name.width / 2 >= 0 && x - name.width / 2 < ScreenWidth && y - textHeight > 0 && y < ScreenHeight ){
			int bgcolor = 0;
			if( CursorX >= x && CursorX <= x + name.width + 1 && CursorY >= y && CursorY <= y + name.height ){
				bgcolor = 134;
				HighlightedItem.ItemID = name.itemId;
				HighlightedItem.Row = name.row;
				HighlightedItem.Col = name.col;
				highlightItem = true;
			}
			DrawBox( {x, y, name.width + 1, name.height}, bgcolor );
			DrawText( x + 1, y - 2 + textHeight, 0, name.text, ItemColor(Items[ name.itemId ]) );
			// (th4) Stage 2: no rect clear is recorded here — the label ink clears
			// AlphaSurface/SpriteLayerSurface per pixel at draw time, exactly like
			// LightSurface: DrawBox clears every box row (AlphaOverlayClearRow) and
			// DrawLetterPixel clears every glyph pixel (AlphaOverlayClearPixel). A
			// bounding-rect clear over-cleared pixels around the label (2026-09-07).
		}
	}

	if( highlightItem == false ){
		HighlightedItem.ItemID = -1;
	}
}


//----- (00402B4A) --------------------------------------------------------
void __fastcall AutomapDrawOneItem(int x, int y, uchar color)
{
	AutomapDrawLine(x,	y - AutomapZoom4,						x - AutomapZoom8,						y, color);
	AutomapDrawLine(x,	y - AutomapZoom4,						x - AutomapZoom8 + AutomapZoom16,		y, color);
	AutomapDrawLine(x,	y - AutomapZoom4 + AutomapZoom8,		x - AutomapZoom8,						y, color);
	AutomapDrawLine(x,	y - AutomapZoom4 + AutomapZoom8,		x - AutomapZoom8 + AutomapZoom16,		y, color);
}

//----- (00402BD8) --------------------------------------------------------
void __fastcall AutomapDrawOnePlayer(int playerIndex)
{
    int xPos = 0;
    int yPos = 0;
    const uchar playerArrowColor = 153;
    Player& player = Players[playerIndex];
    if (Players[playerIndex].CurAction == PCA_3_WALK_HORISONTAL) {
        xPos = player.NextRow;
        yPos = player.NextCol;
        if (player.dir == 2) {
            ++xPos;
        }
        else {
            ++yPos;
        }
    }
    else {
        xPos = player.Row;
        yPos = player.Col;
    }

    int row, col, x, y;
    if (AutomapMode == 2) {
        row = xPos;
        col = yPos;
        x = (AutomapZoomFactor == 15 ? MiniMapSmallX : MiniMapBigX) + (AutomapZoomFactor * player.xOfs / 100 >> 1) + AutomapZoom8 * (row - col);
        y = (AutomapZoomFactor == 15 ? MiniMapSmallY : MiniMapBigY) + (AutomapZoomFactor * player.yOfs / 100 >> 1) + AutomapZoom4 * (col + row) - AutomapZoom4;
    }
    else {
        row = xPos - 2 * AutomapRow - PlayerRowPos;
        col = yPos - 2 * AutomapCol - PlayerColPos;
        x = (AutomapZoomFactor * player.xOfs / 100 >> 1) + AutomapZoom8 * (row - col) + (AutomapZoomFactor * Scroll.xOfs / 100 >> 1) + Xofs;
        y = (AutomapZoomFactor * player.yOfs / 100 >> 1) + AutomapZoom4 * (col + row) + (AutomapZoomFactor * Scroll.yOfs / 100 >> 1) + Yofs - AutomapZoom4;
        if (ScreenWidth == GUI_Width) {
            if (IsINVPanelVisible || IsSpellBookVisible) {
                x -= 160;
            }
            if (IsCHARPanelVisible || IsQUESTPanelVisible) {
                x += 160;
            }
        }
    }
    switch (player.dir) {
    case 0:
        AutomapDrawLine(x, y, x, y + AutomapZoom8, playerArrowColor);
        AutomapDrawLine(x, y + AutomapZoom8, x + AutomapZoom2, y + AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x, y + AutomapZoom8, x - AutomapZoom2, y + AutomapZoom4, playerArrowColor);
        break;
    case 1:
        AutomapDrawLine(x, y, x - AutomapZoom8, y + AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y + AutomapZoom4, x - AutomapZoom4 - AutomapZoom2, y, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y + AutomapZoom4, x - AutomapZoom4, y + AutomapZoom4, playerArrowColor);
        break;
    case 2:
        AutomapDrawLine(x, y, x - AutomapZoom8, y, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y, x - AutomapZoom4, y - AutomapZoom2, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y, x - AutomapZoom4, y + AutomapZoom2, playerArrowColor);
        break;
    case 3:
        AutomapDrawLine(x, y, x - AutomapZoom8, y - AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x - AutomapZoom4, y - AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x - AutomapZoom4 - AutomapZoom2, y, playerArrowColor);
        break;
    case 4:
        AutomapDrawLine(x, y, x, y - AutomapZoom8, playerArrowColor);
        AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom2, y - AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x, y - AutomapZoom8, x + AutomapZoom2, y - AutomapZoom4, playerArrowColor);
        break;
    case 5:
        AutomapDrawLine(x, y, x + AutomapZoom8, y - AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y - AutomapZoom4, x + AutomapZoom4, y - AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y - AutomapZoom4, AutomapZoom4 + x + AutomapZoom2, y, playerArrowColor);
        break;
    case 6:
        AutomapDrawLine(x, y, x + AutomapZoom8, y, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y, x + AutomapZoom4, y - AutomapZoom2, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y, x + AutomapZoom4, y + AutomapZoom2, playerArrowColor);
        break;
    case 7:
        AutomapDrawLine(x, y, x + AutomapZoom8, y + AutomapZoom4, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y + AutomapZoom4, AutomapZoom4 + x + AutomapZoom2, y, playerArrowColor);
        AutomapDrawLine(x + AutomapZoom8, y + AutomapZoom4, x + AutomapZoom4, y + AutomapZoom4, playerArrowColor);
        break;
    }
}

void AutomapDrawOneMonster( int monsterIndex, int color )
{
    Monster& monster = Monsters[monsterIndex];
    int xPos = 0;
    int yPos = 0;
    if (monster.CurAction == A_3_WALK_HORIZ) {
        xPos = monster.NextRow;
        yPos = monster.NextCol;
        if (monster.Orientation == 2) {
            ++xPos;
        }
        else {
            ++yPos;
        }
    }
    else {
        xPos = monster.Row;
        yPos = monster.Col;
    }

    int row, col, x, y;
    if (AutomapMode == 2) {
        row = xPos;
        col = yPos;
        x = (AutomapZoomFactor == 15 ? MiniMapSmallX : MiniMapBigX) + (AutomapZoomFactor * 0 / 100 >> 1) + AutomapZoom8 * (row - col);
        y = (AutomapZoomFactor == 15 ? MiniMapSmallY : MiniMapBigY) + (AutomapZoomFactor * 0 / 100 >> 1) + AutomapZoom4 * (col + row) - AutomapZoom4;
    }
    else {
        row = xPos - 2 * AutomapRow - PlayerRowPos;
        col = yPos - 2 * AutomapCol - PlayerColPos;
        x = (AutomapZoomFactor * 0 / 100 >> 1) + AutomapZoom8 * (row - col) + (AutomapZoomFactor * Scroll.xOfs / 100 >> 1) + Xofs;
        y = (AutomapZoomFactor * 0 / 100 >> 1) + AutomapZoom4 * (col + row) + (AutomapZoomFactor * Scroll.yOfs / 100 >> 1) + Yofs - AutomapZoom4;
        if (ScreenWidth == GUI_Width) {
            if (IsINVPanelVisible || IsSpellBookVisible) {
                x -= 160;
            }
            if (IsCHARPanelVisible || IsQUESTPanelVisible) {
                x += 160;
            }
        }
    }
    switch (monster.Orientation) {
    case 0:
        AutomapDrawLine(x, y, x, y + AutomapZoom8, color);
        AutomapDrawLine(x, y + AutomapZoom8, x + AutomapZoom2, y + AutomapZoom4, color);
        AutomapDrawLine(x, y + AutomapZoom8, x - AutomapZoom2, y + AutomapZoom4, color);
        break;
    case 1:
        AutomapDrawLine(x, y, x - AutomapZoom8, y + AutomapZoom4, color);
        AutomapDrawLine(x - AutomapZoom8, y + AutomapZoom4, x - AutomapZoom4 - AutomapZoom2, y, color);
        AutomapDrawLine(x - AutomapZoom8, y + AutomapZoom4, x - AutomapZoom4, y + AutomapZoom4, color);
        break;
    case 2:
        AutomapDrawLine(x, y, x - AutomapZoom8, y, color);
        AutomapDrawLine(x - AutomapZoom8, y, x - AutomapZoom4, y - AutomapZoom2, color);
        AutomapDrawLine(x - AutomapZoom8, y, x - AutomapZoom4, y + AutomapZoom2, color);
        break;
    case 3:
        AutomapDrawLine(x, y, x - AutomapZoom8, y - AutomapZoom4, color);
        AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x - AutomapZoom4, y - AutomapZoom4, color);
        AutomapDrawLine(x - AutomapZoom8, y - AutomapZoom4, x - AutomapZoom4 - AutomapZoom2, y, color);
        break;
    case 4:
        AutomapDrawLine(x, y, x, y - AutomapZoom8, color);
        AutomapDrawLine(x, y - AutomapZoom8, x - AutomapZoom2, y - AutomapZoom4, color);
        AutomapDrawLine(x, y - AutomapZoom8, x + AutomapZoom2, y - AutomapZoom4, color);
        break;
    case 5:
        AutomapDrawLine(x, y, x + AutomapZoom8, y - AutomapZoom4, color);
        AutomapDrawLine(x + AutomapZoom8, y - AutomapZoom4, x + AutomapZoom4, y - AutomapZoom4, color);
        AutomapDrawLine(x + AutomapZoom8, y - AutomapZoom4, AutomapZoom4 + x + AutomapZoom2, y, color);
        break;
    case 6:
        AutomapDrawLine(x, y, x + AutomapZoom8, y, color);
        AutomapDrawLine(x + AutomapZoom8, y, x + AutomapZoom4, y - AutomapZoom2, color);
        AutomapDrawLine(x + AutomapZoom8, y, x + AutomapZoom4, y + AutomapZoom2, color);
        break;
    case 7:
        AutomapDrawLine(x, y, x + AutomapZoom8, y + AutomapZoom4, color);
        AutomapDrawLine(x + AutomapZoom8, y + AutomapZoom4, AutomapZoom4 + x + AutomapZoom2, y, color);
        AutomapDrawLine(x + AutomapZoom8, y + AutomapZoom4, x + AutomapZoom4, y + AutomapZoom4, color);
        break;
    }
}

//----- (00402FAC) --------------------------------------------------------
ushort __fastcall GetStaticObjectFlags(int row, int col, bool getForAutomap)
{
	// (fixes) RAVENHOLM MAP: no .AMP there (LevelAutomapData is all 0), so nothing of the usual map -- but the
	// row/col -1 rule below still drew a field of dirt dots (BIT(15)) along the explored top edge of the 40x40
	// map (fine rows 14-15: right over the village's top fence), on top of AutomapDrawCollisionMap's border.
	// (thmod) The town has no .AMP either, and only a DevelopMode build draws its map: the same rule drew two dotted strips
	// over Tristram there, along whatever AutoMap still held from the last dungeon (InitDungeonAutomapData leaves early).
	if( Dungeon == DUN_44_RAVENHOLM || Dungeon == DUN_0_TOWN ) return 0;
	if( getForAutomap ){
		if( row == -1 && In40(col) && AutoMap[ 0 ][ col ] ){
			return ~GetStaticObjectFlags(0, col, 0) & BIT(15);
		}
		if( getForAutomap && col == -1 ){
			if( In40(row) && AutoMap[ row ][ 0 ] ){
				return ~GetStaticObjectFlags(row, 0, 0) & BIT(15);
			}
		}
	}
	if( ! In40(row, col) || !AutoMap[ row ][ col ] && getForAutomap ){
		return 0;
	}
	ushort result = LevelAutomapData[Map[ row ][ col ]];
	if( result == 7 ){
		if( (GetStaticObjectFlags(row - 1, col, 0) >> 8) & 8 ){
			if( (GetStaticObjectFlags(row, col - 1, 0) >> 8) & 4 ){
				result = 1;
			}
		}
	}
	return result;
}

//----- (00403080) --------------------------------------------------------
void DrawLevelInfo()
{
	char buffer[ 256 ];
	int yPos = 18;
	int xPos = 8;
	const char levelInfoColor = 3;
	if( MaxCountOfPlayersInGame > 1u ){
		sprintf( buffer, "game: %s", szPlayerName);
		xPos += DrawLevelInfoText( xPos, yPos, buffer, levelInfoColor, OnScreenTextOutline );
		if( szPlayerDescript[0] ){
			sprintf( buffer, ", password: %s", szPlayerDescript);
			xPos += DrawLevelInfoText( xPos, yPos, buffer, levelInfoColor, OnScreenTextOutline );
		}
	}
	if( DevelopMode ){
		sprintf( buffer, "%s, Level: %i", LocalizedWarpName( Dungeon->name ), Dungeon->level ); // (th4) localize dungeon label
	}else if( Dungeon > DUN_0_TOWN ){
		if( Dungeon->isQuest ){
			sprintf( buffer, "%s", LocalizedWarpName( Dungeon->name ) ); // (th4) localize dungeon label
		}else{
			sprintf( buffer, L("Level: %i"), Dungeon->level ); // (th4) localize
		}
	}else return;
	if(  MaxCountOfPlayersInGame > 1u ){
		xPos += DrawLevelInfoText( xPos, yPos, ", ", levelInfoColor, OnScreenTextOutline );
	}
	DrawLevelInfoText( xPos, yPos, buffer, levelInfoColor, OnScreenTextOutline );
}

//----- (00403189) --------------------------------------------------------
void __fastcall SetAutomapView(int row112, int col112)
{
	int row40 = (row112 - 16) >> 1;
	int col40 = (col112 - 16) >> 1;
	if( row40 < 0 || row40 >= 40 || col40 < 0 || col40 >= 40 ){
		return;
	}
	AutoMap[row40][col40] = true;
	int cellParams = GetStaticObjectFlags(row40, col40, false);
	bool isRoof = (cellParams & AM_B_15_Roof) != 0;
	bool chPlusCol = false;
	bool chPlusRow = false;
	bool chMinusCol = false;
	bool chMinusRow = false;
	bool chMinusRowCol = false;
	switch (cellParams & AM_F_Mask ){
	case AM_2_WestWall:
		{
			if( isRoof ){
				chPlusCol = true;
			}else{
				chMinusRow = true;
			}
			break;
		}
	case AM_3_NorthWall:
		{
			if( isRoof ){
				chPlusRow = true;
			}else{
				chMinusCol = true;
			}
			break;
		}
	case AM_4_NorthWestCorner:
		{
			if( isRoof ){
				chPlusCol = true;
				chPlusRow = true;
			}else{
				chMinusCol = true;
				chMinusRow = true;
				chMinusRowCol = true;
			}
			break;
		}
	case AM_5_WestEdge:
		{
			if( isRoof ){
				chPlusCol = true;
				chMinusCol = true;
			}else{
				chMinusRow = true;
			}
			break;
		}
	case AM_6_NorthEdge:
		{
			if( isRoof ){
				chPlusRow = true;
				chMinusRow = true;
			}else{
				chMinusCol = true;
			}
			break;
		}
	}
	if( chPlusCol && (GetStaticObjectFlags(row40, col40 + 1, false) == (AM_B_15_Roof | AM_7_SouthEastEdge))){
		AutoMap[row40][col40 + 1] = true;
	}
	if( chPlusRow && (GetStaticObjectFlags(row40 + 1, col40, false) == (AM_B_15_Roof | AM_7_SouthEastEdge))){
		AutoMap[row40 + 1][col40] = true;
	}
	if( chMinusCol && (GetStaticObjectFlags(row40, col40 - 1, false) & AM_B_15_Roof)){
		AutoMap[row40][col40 - 1] = true;
	}
	if( chMinusRow && (GetStaticObjectFlags(row40 - 1, col40, false) & AM_B_15_Roof)){
		AutoMap[row40 - 1][col40] = true;
	}
	if( chMinusRowCol && (GetStaticObjectFlags(row40 - 1, col40 - 1, false) & AM_B_15_Roof)){
		AutoMap[row40 - 1][col40 - 1] = true;
	}
}

//----- (0040332A) --------------------------------------------------------
void SyncAutomap()
{
	AutomapRow = 0;
	AutomapCol = 0;
	SetAutoMapZoom();
}

//----- (0040506E) --------------------------------------------------------
void ToggleAutomap()
{
	if ((Players[CurrentPlayerIndex].gameChanger & BIT(GC_19_NO_MAP))) {
		AddOnScreenMessage(OM_77_NO_MAP_GC);
	}
	else if( Dungeon != DUN_0_TOWN || MaxCountOfPlayersInGame != 1) {
		if( AutomapMode ){
			if( IsCtrlPressed && AutomapMode == 2 ){
				if( AutomapZoomFactor == 25 ){
					MiniMapBigX = Default_MiniMapBigX + 64;
					MiniMapBigY = Default_MiniMapBigY;
				}else{
					MiniMapSmallX = Default_MiniMapSmallX + 64;
					MiniMapSmallY = Default_MiniMapSmallY;
				}
			}else{
				if( ++AutomapMode > 2 ) AutomapMode = 0;
				if( AutomapMode == 2 ){
					AutomapZoomFactor = 25; //set to MinimapZoom for default, small minimap size
					SetAutoMapZoom();
				}
			}
		}else{
			AutomapRow = 0;
			AutomapCol = 0;
			AutomapMode = 1;
			AutomapZoomFactor = 50;
			SetAutoMapZoom();
		}
	}else{
		AddOnScreenMessage( OM_1_No_automap ); // no automap available in town
	}
	PlayGlobalSound(75);
}

bool isPointInPanel( int x, int y )
{
    int xS = x - Screen_LeftBorder;
    int yS = y - Screen_TopBorder;


    if( IsINVPanelVisible && yS <= InventoryPanelRect.Down && x >= WorkingWidth - Screen_LeftBorder - GUI_PanelWidth )
    {
        return true;
    }
    if( IsSpellBookVisible && yS <= GUI_PanelHeight && x >= WorkingWidth - Screen_LeftBorder - GUI_PanelWidth )
    {
        return true;
    }
    if( (IsCHARPanelVisible || IsQUESTPanelVisible) && yS <= GUI_PanelHeight && x <= Screen_LeftBorder + GUI_PanelWidth )
    {
        return  true;
    }
    if( IsHudCompact() ? HudCompact_HidesMap( xS, yS ) : yS >= HudScreenY(Hud->art.y - 8) && x >= HudScreenX(Hud->art.x) + Screen_LeftBorder && x <= HudScreenX(Hud->art.x + Hud->art.w) + Screen_LeftBorder )
    {
        return true;
    }
    if( IsPerksPanelVisible )
        if( yS >= PerksPanelPos.Top && yS <= PerksPanelPos.Down )
            if( xS >= PerksPanelPos.Left && xS <= PerksPanelPos.Right )
                return true;

    return false;
}

//----- (004199E7) --------------------------------------------------------
void __fastcall AutomapDrawPoint1( int xPos, int yPos, uchar color )
{
	if( AutomapShadowPass ){ ++xPos; ++yPos; color = 0; }	// (th4) AUTOMAP SHADOW (entry 0 = black)
	if( yPos >= Screen_TopBorder && yPos < Screen_TopBorder + ScreenHeight && xPos >= Screen_LeftBorder && xPos < WorkingWidth - Screen_LeftBorder ){
		//if( curPixel < WorkingSurfaceEnd ){
		if( MapBlend && DrawMode ){
			if( AutomapPointsCount >= (countof( AutomapPoints ) - 1)
                || isPointInPanel( xPos, yPos ) )
            {
                return;
            }
			line_vertex& a = AutomapPoints[ AutomapPointsCount ];
			PALETTEENTRY p = ScreenPalette[ color ];
		if( AutomapShadowPass ){ p.peRed = p.peGreen = p.peBlue = 0; }	// (th4) AUTOMAP SHADOW: true black whatever entry 0 is
			a.pos.x = (float)(xPos - Screen_LeftBorder);
			a.pos.y = (float)(yPos - Screen_TopBorder);
			// (rt) with filtering it scales correctly automatically; without filtering the minimap looks better unscaled
			//if( !FilteringMode ){ a.pos.x *= AspectX; a.pos.y *= AspectY; }
			a.pos.z = 0.0;
			a.pos.w = 1.0;
			a.color = (AutomapTransparency << 24) + p.peBlue + ((uint) p.peGreen << 8) + ((uint) p.peRed << 16); // 127 - 50% transparency 
			++AutomapPointsCount;
			return;
		}
		uchar* curPixel = WorkingSurface + xPos + YOffsetHashTable[ yPos ];
		*curPixel = color;
		//}

	}
}

//----- (00419A2C) --------------------------------------------------------
void __fastcall AutomapDrawPoint( int xPos, int yPos )
{
	//if( AutomapRotated ){
	//	if( xPos >= 0 && xPos < ScreenWidth && yPos >= 64 && yPos < WorkingWidth - 64 ){
	//		uchar* curPixel = WorkingSurface + yPos + YOffsetHashTable[ xPos ];
	//		/*if( curPixel < WorkingSurfaceEnd ){*/
	//		*curPixel = AutomapCurrentDrawColor;
	//		/*}*/
	//	}
	//}else{
		if( yPos >= 0 && yPos < /*ScreenWidth*/WorkingHeight && xPos >= 64 && xPos < WorkingWidth - 64 ){
			uchar* curPixel = WorkingSurface + xPos + YOffsetHashTable[ yPos ];
			/*if( curPixel < WorkingSurfaceEnd ){*/
			*curPixel = AutomapCurrentDrawColor;
			/*}*/
		}
	//}
}

static void AutomapDrawLinePart( int x1, int y1, int x2, int y2, uchar color );

//----- (thmod) -----------------------------------------------------------
// The blended map is drawn over the finished frame, so nothing of it may lie on the panel. A line with
// an end on the classic panel is left out. The compact panel is not a rectangle and has the world right
// next to it: there the line is cut at the edge of the panel, pixel by pixel.
void __fastcall AutomapDrawLine( int x1, int y1, int x2, int y2, uchar color )
{
	const int shift = AutomapShadowPass ? 1 : 0; // the shadow is drawn one pixel lower and to the right
	if( ! MapBlend || ! DrawMode || ! IsHudCompact()
	 || ! HudCompact_IsNear( min( x1, x2 ) - Screen_LeftBorder, min( y1, y2 ) - Screen_TopBorder, max( x1, x2 ) - Screen_LeftBorder + 1, max( y1, y2 ) - Screen_TopBorder + 1 ) ){
		AutomapDrawLinePart( x1, y1, x2, y2, color );
		return;
	}
	const int dx = x2 - x1, dy = y2 - y1, steps = max( abs( dx ), abs( dy ) );
	auto at = [ steps ]( int from, int delta, int i ){ return from + ( steps ? (int) floor( double( delta ) * i / steps + 0.5 ) : 0 ); };
	int first = -1; // start of the visible part
	for( int i = 0; i <= steps + 1; ++i ){
		const bool isSeen = i <= steps && ! HudCompact_HidesMap( at( x1, dx, i ) + shift - Screen_LeftBorder, at( y1, dy, i ) + shift - Screen_TopBorder );
		if( isSeen ){ if( first < 0 ) first = i; continue; }
		if( first >= 0 ) AutomapDrawLinePart( at( x1, dx, first ), at( y1, dy, first ), at( x1, dx, i - 1 ), at( y1, dy, i - 1 ), color );
		first = -1;
	}
}

// (rt) the function is completely rewritten, following Bresenham's algorithm.
//----- (00419AAF) --------------------------------------------------------
static void AutomapDrawLinePart( int x1, int y1, int x2, int y2, uchar color )
{
	if( AutomapShadowPass ){ ++x1; ++y1; ++x2; ++y2; color = 0; }	// (th4) AUTOMAP SHADOW (entry 0 = black)
	AutomapCurrentDrawColor = color;
	if( x1 < Screen_LeftBorder || x1 >= WorkingWidth - Screen_RightBorder ){
		return;
	}
	if( x2 < Screen_LeftBorder || x2 >= WorkingWidth - Screen_RightBorder ){
		return;
	}
	if( y1 < Screen_TopBorder || y1 >= WorkingHeight - Screen_BottomBorder ){
		return;
	}
	if( y2 < Screen_TopBorder || y2 >= WorkingHeight - Screen_BottomBorder ){
		return;
	}
	if( MapBlend && DrawMode ){
		if( isPointInPanel( x1, y1 ) || isPointInPanel( x2, y2 ) ){
			return;
		}
		if( AutomapLinePointsCount >= countof(AutomapLines) - 2 ) return;
		line_vertex& a1 = AutomapLines[ AutomapLinePointsCount ];
		line_vertex& a2 = AutomapLines[ AutomapLinePointsCount + 1 ];
		PALETTEENTRY p = ScreenPalette[ color ];
		if( AutomapShadowPass ){ p.peRed = p.peGreen = p.peBlue = 0; }	// (th4) AUTOMAP SHADOW: true black whatever entry 0 is
		a1.pos.x = (float) (x1 - Screen_LeftBorder);
		a1.pos.y = (float) (y1 - Screen_TopBorder);
		a1.pos.z = 0;
		a1.pos.w = 1.0;
		a1.color = (AutomapTransparency<<24) + p.peBlue + ((uint)p.peGreen << 8) + ((uint)p.peRed << 16); // 127 - 50% transparency 
		a2.pos.x = (float) (x2 - Screen_LeftBorder);
		a2.pos.y = (float) (y2 - Screen_TopBorder);
		//float dx = abs(a2.pos.x - a1.pos.x);
		//float dy = abs(a2.pos.y - a1.pos.y);
		//float aspect = dx > dy ? dy / dx : dx / dy;
		//a2.pos.x += a2.pos.x > a1.pos.x ? -1.0f * aspect : 1.0f * aspect;
		//a2.pos.y += a2.pos.y > a1.pos.y ? -1.0f * aspect : 1.0f * aspect;
		a2.pos.z = 0;
		a2.pos.w = 1.0;
		a2.color = a1.color;
		// (rt) with filtering it scales correctly automatically; without filtering the minimap looks better unscaled
		//if( !FilteringMode ){ a1.pos.x *= AspectX; a1.pos.y *= AspectY; a2.pos.x *= AspectX; a2.pos.y *= AspectY; }
		AutomapLinePointsCount += 2;
		return;
	}

	bool alt = false;
	int dx;
	int dy;
	if( x1 > x2 && y1 > y2 ){
		int tmp = x2;
		x2 = x1;
		x1 = tmp;
		tmp = y2;
		y2 = y1;
		y1 = tmp;
		dx = x2 - x1;
		dy = y2 - y1;
	}else{
		dx = x2 - x1;
		dy = y2 - y1;
		if( dy < 0 ){
			dy = -dy;
			int tmp = y2;
			y2 = y1;
			y1 = tmp;
			alt = true;
		}else if( dx < 0 ){
			dx = -dx;
			int tmp = x2;
			x2 = x1;
			x1 = tmp;
			alt = true;
		}
	}
	if( alt ){
		if( dx >= dy ){
			int y = y2;
			int err = 0;
			for( int x = x1; x <= x2; x++ ){
				AutomapDrawPoint( x, y );
				err += dy;
				if( err >= dx ){
					y--;
					err -= dx;
				}
			}
		}else{
			int x = x2;
			int err = 0;
			for( int y = y1; y <= y2; y++ ){
				AutomapDrawPoint( x, y );
				err += dx;
				if( err >= dy ){
					x--;
					err -= dy;
				}
			}
		}
	}else{
		if( dx >= dy ){
			int y = y1;
			int err = 0;
			for( int x = x1; x <= x2; x++ ){
				AutomapDrawPoint( x, y );
				err += dy;
				if( err >= dx ){
					y++;
					err -= dx;
				}
			}
		}else{
			int x = x1;
			int err = 0;
			for( int y = y1; y <= y2; y++ ){
				AutomapDrawPoint( x, y );
				err += dx;
				if( err >= dy ){
					x++;
					err -= dy;
				}
			}
		}
	}
}

//----- (0042C121) --------------------------------------------------------
void __fastcall DoVision( int row, int col, int lightRadius, int someFlag1, int someFlag2 )
{
	if( In112(row, col) ){
		if( someFlag1 ){
			if( (FlagMap[ row ][ col ] & CF_128_DISCOVERED) == 0 ){
				SetAutomapView( row, col );
			}
			FlagMap[ row ][ col ] |= CF_128_DISCOVERED;
		}
		if( someFlag2 ){
			FlagMap[ row ][ col ] |= CF_64_VISIBLE_BY_CURSOR;
		}
		FlagMap[ row ][ col ] |= CF_2_VISIBLE_BY_PLAYER;
	}

	if( Lovecraft ){
		LovecraftDoVision(row, col, lightRadius,someFlag1,someFlag2);
	}else
	for( int i = 0; i < 4; i++ ){
		for( int j = 0; j < 23; j++ ){
			uchar* novaCircleDeltas = &NovaCircleDeltas[ j ][ 1 ];
			uchar cellBlockSight = 0;
			int v28 = 2 * (lightRadius - RadiusAdj[ j ]);
			for( int k = 0; k < v28 && cellBlockSight == 0; k += 2 ){
				int rowOffset1 = 0;
				int rowOffset2 = 0;
				int colOffset1 = 0;
				int colOffset2 = 0;
				int novaCircleRow = novaCircleDeltas[ k - 1 ];
				int novaCircleCol = novaCircleDeltas[ k ];
				int row2 = 0;
				int col2 = 0;
				switch( i ){
				case 0:
					row2 = row + novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = -1;
					}
					break;
				case 1:
					row2 = row - novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = 1;
						rowOffset2 = 1;
					}
					break;
				case 2:
					row2 = row + novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = 1;
					}
					break;
				case 3:
					row2 = row - novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = -1;
						rowOffset2 = 1;
					}
					break;
				}
				if( To112(row2, col2) ){
					int cell = col2 + 112 * row2;
					cellBlockSight = TileBlockSight[ FineMap[ row2 ][ col2 ] ];
					if( !TileBlockSight[ FineMap[ row2 + rowOffset1 ][ col2 + colOffset1 ] ] || !TileBlockSight[ FineMap[ row2 + rowOffset2 ][ col2 + colOffset2 ] ] ){
						if( someFlag1 ){
							if( (FlagMap[ 0 ][ cell ] & CF_128_DISCOVERED) == 0 ){
								SetAutomapView( row2, col2 );
							}
							FlagMap[ 0 ][ cell ] |= CF_128_DISCOVERED;
						}
						if( someFlag2 ){
							FlagMap[ 0 ][ cell ] |= CF_64_VISIBLE_BY_CURSOR;
						}
						FlagMap[ 0 ][ cell ] |= CF_2_VISIBLE_BY_PLAYER;
						if( !cellBlockSight ){
							int transparentWallsMap = TransMap[ 0 ][ cell ];
							if( transparentWallsMap ){
								TransList[ transparentWallsMap ] = 1;
							}
						}
					}
				}
			}
		}
	}
}

//----- (th3) -------------------------------------------------------------
void __fastcall LovecraftDoVision( int row, int col, int lightRadius, int someFlag1, int someFlag2 )
{
	int LovecraftRadius = 3;     // Gribnik

	for( int i = 0; i < 4; i++ ){
		for( int j = 0; j < 23; j++ ){
			uchar* novaCircleDeltas = &NovaCircleDeltas[ j ][ 1 ];
			uchar cellBlockSight = 0;
			int v28 = 2 * (lightRadius - RadiusAdj[ j ]);
			for( int k = 0; k < v28 && cellBlockSight == 0; k += 2 ){
				int rowOffset1 = 0;
				int rowOffset2 = 0;
				int colOffset1 = 0;
				int colOffset2 = 0;
				int novaCircleRow = novaCircleDeltas[ k - 1 ];
				int novaCircleCol = novaCircleDeltas[ k ];
				int row2 = 0;
				int col2 = 0;
				switch( i ){
				case 0:
					row2 = row + novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = -1;
					}
					break;
				case 1:
					row2 = row - novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = 1;
						rowOffset2 = 1;
					}
					break;
				case 2:
					row2 = row + novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = 1;
					}
					break;
				case 3:
					row2 = row - novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = -1;
						rowOffset2 = 1;
					}
					break;
				}
				if( To112(row2, col2) ){
					int cell = col2 + 112 * row2;
					cellBlockSight = TileBlockSight[ FineMap[ row2 ][ col2 ] ];
					if( !TileBlockSight[ FineMap[ row2 + rowOffset1 ][ col2 + colOffset1 ] ] || !TileBlockSight[ FineMap[ row2 + rowOffset2 ][ col2 + colOffset2 ] ] ){
						if( someFlag1 ){
							if( (FlagMap[ 0 ][ cell ] & CF_128_DISCOVERED) == 0 ){
								SetAutomapView( row2, col2 );
							}
							FlagMap[ 0 ][ cell ] |= CF_128_DISCOVERED;
						}
						//if( someFlag2 ){
						//	(rt) FlagMap[ 0 ][ cell ] |= CF_64_VISIBLE_BY_CURSOR;   // monsters are not shown
						//}
						FlagMap[ 0 ][ cell ] |= CF_2_VISIBLE_BY_PLAYER;     // (rt) monsters don't see
						if( !cellBlockSight ){
							int transparentWallsMap = TransMap[ 0 ][ cell ];
							if( transparentWallsMap ){
								TransList[ transparentWallsMap ] = 1;
							}
						}
					}
				}
			}
		}
	}

	for( int i = 0; i < 4; i++ ){
		for( int j = 0; j < 23; j++ ){
			uchar* novaCircleDeltas = &NovaCircleDeltas[ j ][ 1 ];
			uchar cellBlockSight = 0;
			int v28 = 2 * (LovecraftRadius - RadiusAdj[ j ]);
			for( int k = 0; k < v28 && cellBlockSight == 0; k += 2 ){
				int rowOffset1 = 0;
				int rowOffset2 = 0;
				int colOffset1 = 0;
				int colOffset2 = 0;
				int novaCircleRow = novaCircleDeltas[ k - 1 ];
				int novaCircleCol = novaCircleDeltas[ k ];
				int row2 = 0;
				int col2 = 0;
				switch( i ){
				case 0:
					row2 = row + novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = -1;
					}
					break;
				case 1:
					row2 = row - novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = 1;
						rowOffset2 = 1;
					}
					break;
				case 2:
					row2 = row + novaCircleRow;
					col2 = col - novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						rowOffset1 = -1;
						colOffset2 = 1;
					}
					break;
				case 3:
					row2 = row - novaCircleRow;
					col2 = col + novaCircleCol;
					if( novaCircleRow && novaCircleCol ){
						colOffset1 = -1;
						rowOffset2 = 1;
					}
					break;
				}
				if( To112(row2, col2) ){
					int cell = col2 + 112 * row2;
					cellBlockSight = TileBlockSight[ FineMap[ row2 ][ col2 ] ];
					if( !TileBlockSight[ FineMap[ row2 + rowOffset1 ][ col2 + colOffset1 ] ] || !TileBlockSight[ FineMap[ row2 + rowOffset2 ][ col2 + colOffset2 ] ] ){
						//if( someFlag1 ){
						//	if( (FlagMap[ 0 ][ cell ] & CF_128_DISCOVERED) == 0 ){
						//		SetAutomapView( row2, col2 );
						//	}
						//	FlagMap[ 0 ][ cell ] |= CF_128_DISCOVERED;
						//}
						if( someFlag2 ){
							FlagMap[ 0 ][ cell ] |= CF_64_VISIBLE_BY_CURSOR;   // (rt) monsters are not shown
						}
						//(rt) FlagMap[ 0 ][ cell ] |= CF_2_VISIBLE_BY_PLAYER;     // monsters don't see
						if( !cellBlockSight ){
							int transparentWallsMap = TransMap[ 0 ][ cell ];
							if( transparentWallsMap ){
								TransList[ transparentWallsMap ] = 1;
							}
						}
					}
				}
			}
		}
	}
}

//----- (00706FF0) --------------------------------------------------------
void AutomapDrawPlayers()
{
	for( int playerIndex = 0; playerIndex < 4; playerIndex++ ){
		if( Players[playerIndex].IsExists != 0 && Players[playerIndex].dungeon == Dungeon ){
			AutomapDrawOnePlayer( playerIndex );
		}
	}
}
