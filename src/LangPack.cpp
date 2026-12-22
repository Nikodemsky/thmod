#include "stdafx.h"
#include "LangPack.h"

namespace {

	enum { KIND_TEXT = 0, KIND_NUMBER = 1 };
	enum { MAX_SECTIONS = 64, MAX_TEXT_TABLES = 32, MAX_NUMBER = 4096, MAX_FILE_SIZE = 16 * 1024 * 1024 };

	struct Header  { char magic[4]; unsigned int format, language, sections, textSize; };
	struct Section { unsigned int kind, id, count; };
	struct Row     { unsigned int key, text; };

	struct TextRow { const char* en; const char* tr; };

	std::vector<char>        Texts;                         // the strings all pointers below lead to
	std::vector<TextRow>     TextTables[ MAX_TEXT_TABLES ];
	std::vector<const char*> NumberTables[ LPN_COUNT ];

	void Clear()
	{
		for( auto& t : TextTables ) t.clear();
		for( auto& t : NumberTables ) t.clear();
		Texts.clear();
	}

	// Next printf argument that s takes: 'i' number, 'f' real, 's' text, 'n' written to, +1 for a 64-bit number,
	// 0 at the end. Same rule as arguments() in tools/build_lang.py: "50% damage" is prose, not a format.
	int NextArgument( const char*& s, int& pendingStars )
	{
		if( pendingStars ){ --pendingStars; return 'i'; }
		while( *s ){
			if( *s++ != '%' ) continue;
			if( *s == '%' ){ ++s; continue; }
			const char* p = s;
			int stars = 0;
			while( *p == '-' || *p == '+' || *p == '#' || *p == '0' ) ++p;
			if( *p == '*' ){ ++stars; ++p; }else while( *p >= '0' && *p <= '9' ) ++p;
			if( *p == '.' ){
				++p;
				if( *p == '*' ){ ++stars; ++p; }else while( *p >= '0' && *p <= '9' ) ++p;
			}
			bool wide = false;
			if( p[0] == 'I' && p[1] == '6' && p[2] == '4' ){ wide = true; p += 3; }
			else if( p[0] == 'I' && p[1] == '3' && p[2] == '2' ) p += 3;
			else if( p[0] == 'l' && p[1] == 'l' ){ wide = true; p += 2; }
			else if( p[0] == 'h' && p[1] == 'h' ) p += 2;
			else if( *p == 'h' || *p == 'l' || *p == 'z' || *p == 'j' || *p == 't' ) ++p;
			if( !*p || !strchr( "diouxXeEfFgGaAcCsSpn", *p ) ) continue; // not a format after all
			int kind = strchr( "sS", *p ) ? 's' : strchr( "eEfFgGaA", *p ) ? 'f' : *p == 'n' ? 'n' : 'i';
			s = p + 1;
			if( wide ) ++kind;
			if( stars ){
				// the '*' arguments come first; the conversion itself is compared as part of the last one
				pendingStars = stars - 1;
				return kind + 256;
			}
			return kind;
		}
		return 0;
	}

	// Many texts are used as printf formats. One that reads other arguments than the English text passes would
	// crash the game, so such a row is left out. Fewer arguments are harmless.
	bool SameArguments( const char* en, const char* tr )
	{
		int starsEn = 0, starsTr = 0;
		while( int have = NextArgument( tr, starsTr ) ){
			if( have != NextArgument( en, starsEn ) ) return false;
		}
		return true;
	}
}

//----- (thmod) -----------------------------------------------------------
bool LangPack_Parse( const char* data, unsigned int size, int language )
{
	Clear();
	Header head;
	if( size < sizeof( head ) ) return false;
	memcpy( &head, data, sizeof( head ) );
	if( memcmp( head.magic, "THLG", 4 ) || head.format != LANGPACK_FORMAT || head.language != (unsigned int) language ) return false;
	if( !head.sections || head.sections > MAX_SECTIONS || !head.textSize ) return false;

	unsigned int left = size - sizeof( head );
	const char* pos = data + sizeof( head );
	if( left < head.sections * sizeof( Section ) ) return false;
	std::vector<Section> sections( head.sections );
	memcpy( sections.data(), pos, head.sections * sizeof( Section ) );
	pos  += head.sections * sizeof( Section );
	left -= head.sections * sizeof( Section );

	if( left < head.textSize ) return false;
	left -= head.textSize; // what is left now are the rows
	const char* text = pos + left;
	if( text[ head.textSize - 1 ] ) return false;
	Texts.assign( text, text + head.textSize );

	for( const Section& s : sections ){
		if( s.count > left / sizeof( Row ) ){ Clear(); return false; }
		left -= s.count * sizeof( Row );
		const bool byText   = s.kind == KIND_TEXT   && s.id < MAX_TEXT_TABLES;
		const bool byNumber = s.kind == KIND_NUMBER && s.id < LPN_COUNT;
		if( byText ) TextTables[ s.id ].reserve( s.count );
		for( unsigned int i = 0; i < s.count; i++, pos += sizeof( Row ) ){
			Row row;
			memcpy( &row, pos, sizeof( row ) );
			if( row.text >= head.textSize || byText && row.key >= head.textSize || byNumber && row.key >= MAX_NUMBER ){ Clear(); return false; }
			const char* tr = &Texts[ row.text ];
			if( byText ){
				const char* en = &Texts[ row.key ];
				if( SameArguments( en, tr ) ) TextTables[ s.id ].push_back( { en, tr } );
			}else if( byNumber ){
				std::vector<const char*>& table = NumberTables[ s.id ];
				if( table.size() <= row.key ) table.resize( row.key + 1, nullptr );
				if( !table[ row.key ] ) table[ row.key ] = tr; // the first one wins, as in the text tables
			}
		}
	}
	if( left ){ Clear(); return false; }
	return true;
}

//----- (thmod) -----------------------------------------------------------
bool LangPack_Load( const char* languageName, int language )
{
	char name[ 64 ];
	sprintf_s( name, "lang\\%s.dat", languageName );
	HANDLE file;
	if( !File_Open( name, &file, ONE_TRY ) ) return false;
	bool loaded = false;
	const DWORD size = File_GetSize( file, 0 );
	if( size >= sizeof( Header ) && size <= MAX_FILE_SIZE ){
		std::vector<char> data( size );
		loaded = File_Read( file, data.data(), size ) && LangPack_Parse( data.data(), size, language );
	}
	File_Close( file );
	return loaded;
}

//----- (thmod) -----------------------------------------------------------
const char* LangPack_ByText( int table, const char* en )
{
	if( uint( table ) >= MAX_TEXT_TABLES || !en ) return nullptr;
	for( const TextRow& row : TextTables[ table ] )
		if( row.en[0] == en[0] && !strcmp( row.en, en ) ) return row.tr;
	return nullptr;
}

//----- (thmod) -----------------------------------------------------------
const char* LangPack_ByNumber( int table, int number )
{
	if( uint( table ) >= LPN_COUNT || uint( number ) >= NumberTables[ table ].size() ) return nullptr;
	return NumberTables[ table ][ number ];
}
