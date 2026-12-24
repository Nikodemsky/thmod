#include "stdafx.h"

// (thmod) Character data, "~" key. Replaces the one-line version / difficulty / mode message.
//
// Plain text on the screen, in the place of the player status messages (chat, errors) and below
// them, as the old message was: no frame, no background, no input handling, panels cover it.
// It goes away by itself after ShowTime or with the second "~". Showing it also appends the same
// text to player_data_output.txt next to the exe, one entry closed with a "====" line.
//
// INTENTIONALLY NEVER TRANSLATED, like the message before it: it is a diagnostic text, and the
// translated mode and trait names are encoded for the menu font, which neither the in-game font nor
// a text file can show. Only raw English names are used here.

static const char* const OutputFileName = "player_data_output.txt";

static constexpr i64 ShowTime = 20000_ms;
static constexpr int LineHeight = 14;
static constexpr int LeftMargin = 10;	// as the player status messages
static constexpr int ColumnGap = 24;
static constexpr int MinColumnWidth = 150;

static vector<string> Lines;	// empty: nothing is shown
static i64 ShowStart = 0;

//----- (thmod) -----------------------------------------------------------
static string Format( const char* format, ... )
{
	char buffer[256];
	va_list args;
	va_start( args, format );
	vsnprintf( buffer, sizeof(buffer), format, args );
	va_end( args );
	buffer[sizeof(buffer) - 1] = 0;
	return buffer;
}

//----- (thmod) -----------------------------------------------------------
// Perks[first..last) with points in them, one per line, sorted by name
static void AddPerks( vector<string>& lines, int first, int last )
{
	extern Perk Perks[PERKS_COUNT];
	const Player& player = Players[CurrentPlayerIndex];
	vector<string> perks;
	for( int i = first; i < last; ++i ){
		const int points = (uchar)player.perk[i];
		if( points && Perks[i].id != -1 && Perks[i].name ) perks.push_back( Format( "%s: %i", Perks[i].name, points ) );
	}
	std::sort( perks.begin(), perks.end() );
	if( perks.empty() ) perks.push_back( "-" );
	lines.insert( lines.end(), perks.begin(), perks.end() );
}

//----- (thmod) -----------------------------------------------------------
static void AddToList( string& list, const char* name )
{
	if( ! list.empty() ) list += ", ";
	list += name;
}

//----- (thmod) -----------------------------------------------------------
static vector<string> CollectLines()
{
	const Player& player = Players[CurrentPlayerIndex];
	const CharCounters counters = CharStats_GetCounters();
	char total[32], session[32];
	FormatPlaytime( total, counters.playtimeUs );
	FormatPlaytime( session, counters.sessionPlaytimeUs );

	// As on the Select Hero screen: the trait / game changer an Outlander gets with its class is the
	// class itself, not a choice of the player
	string traits, gameChangers;
	for( TraitId trait : player.traits ){
		if( trait != TraitId::NoTrait ) AddToList( traits, GetTraitNameEnglish( trait ) );
	}
	for( int gc = GC_1_AUTO_SAVE; gc < GC_COUNT; ++gc ){
		if( ( player.gameChanger & BIT( gc ) ) && gc != (int)OutlanderGcOf( player.specializationID ) ) AddToList( gameChangers, GC_Names_InfoWindow[gc] );
	}

	vector<string> lines;
	lines.push_back( SANCTUARY_VERSION_HUMAN_STRING );
	lines.push_back( Format( "%s, level %i, %s", player.playerName, (int)player.CharLevel, GetFullClassName( CurrentPlayerIndex ) ) );
	lines.push_back( getGameModeNameEnglish( player.gameMode ) );
	lines.push_back( Format( "playtime total: %s", total ) );
	lines.push_back( Format( "playtime current: %s", session ) );
	lines.push_back( Format( "sessions: %u", counters.sessions ) );
	lines.push_back( Format( "deaths: %u", counters.deaths ) );
	lines.push_back( "" );
	lines.push_back( Format( "STR/DEX/MAG/VIT: %i / %i / %i / %i", player.CurStrength, player.CurDexterity, player.CurMagic, player.CurVitality ) );
	lines.push_back( "" );
	lines.push_back( "Perks" );
	AddPerks( lines, 0, PERKS_ONLY );
	lines.push_back( "" );
	lines.push_back( "Synergies" );
	AddPerks( lines, PERKS_ONLY_MAX_400, PERKS_SYNERGY );
	lines.push_back( "" );
	lines.push_back( "Traits:" );
	lines.push_back( traits.empty() ? "-" : traits );
	lines.push_back( "" );
	lines.push_back( "Game changers:" );
	lines.push_back( gameChangers.empty() ? "-" : gameChangers );
	lines.push_back( "" );
	lines.push_back( "Kills" );
	lines.push_back( Format( "Total: %u / Bosses: %u / Champions: %u / Normal: %u",
		player.totalKills, counters.bossKills, counters.championKills, counters.normalKills ) );
	return lines;
}

//----- (thmod) -----------------------------------------------------------
static bool AppendToFile( const vector<string>& lines )
{
	string text;
	for( const string& line : lines ) text += line + "\n";
	text += "\n===================\n\n";

	char path[MAX_PATH];
	const DWORD length = GetModuleFileNameA( HInstance, path, MAX_PATH );
	if( ! length || length >= MAX_PATH ) return false;
	char* nameBegin = strrchr( path, '\\' );
	if( ! nameBegin ) return false;
	const string filePath = string( path, nameBegin + 1 ) + OutputFileName;
	FILE* file = fopen( filePath.c_str(), "a" ); // text mode: CRLF line ends
	if( ! file ) return false;
	const bool isWritten = fwrite( text.data(), 1, text.size(), file ) == text.size();
	return fclose( file ) == 0 && isWritten;
}

//----- (thmod) -----------------------------------------------------------
void PlayerData_Clear()
{
	Lines.clear();
}

//----- (thmod) -----------------------------------------------------------
void PlayerData_Toggle()
{
	if( ! Lines.empty() ){
		PlayerData_Clear();
		return;
	}
	Lines = CollectLines();
	ShowStart = GetTickCountTh();
	if( ! AppendToFile( Lines ) ) AddNewPlayerStatusFormattedMessage( "Could not write %s", OutputFileName );
}

//----- (thmod) -----------------------------------------------------------
// Length of the beginning of the text that fits in the width, cut at a space (at least one word)
static size_t FittingLength( const string& text, int width )
{
	if( GetTextWidth( text.c_str() ) <= width ) return text.size();
	size_t fitting = text.find( ' ' );
	if( fitting == string::npos ) return text.size();
	for( size_t space = fitting; space != string::npos; space = text.find( ' ', space + 1 ) ){
		if( GetTextWidth( text.substr( 0, space ).c_str() ) > width ) break;
		fitting = space;
	}
	return fitting;
}

//----- (thmod) -----------------------------------------------------------
// Called from DrawPlayerStatusMessages; top = where the next status message would be (bottom row of
// its first line). Lines that do not fit above the main panel go on in the next column.
void PlayerData_Draw( int top )
{
	if( Lines.empty() ) return;
	if( GetTickCountTh() - ShowStart > ShowTime ){
		PlayerData_Clear();
		return;
	}
	const int bottom = ScreenHeight - GUI_MainPanelHeight - 4;
	const int right = ScreenWidth - LeftMargin;
	int x = LeftMargin, y = top, columnWidth = 0;
	for( const string& line : Lines ){
		string rest = line;
		do{
			if( y > bottom ){
				x += columnWidth + ColumnGap;
				y = top;
				columnWidth = 0;
				if( right - x < MinColumnWidth ) return; // no room for more, the file has it all
			}
			if( rest.empty() && y == top ) break; // no empty line at the top of a column
			const size_t length = FittingLength( rest, right - x );
			const string part = rest.substr( 0, length );
			DrawLevelInfoText( x, y, part.c_str(), C_0_White );
			columnWidth = std::max( columnWidth, GetTextWidth( part.c_str() ) );
			y += LineHeight;
			rest.erase( 0, length + 1 );
		}while( ! rest.empty() );
	}
}
