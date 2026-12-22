#include "stdafx.h"

extern ConfigLine ConfigStructure[];

namespace {

	// Keys of older versions. A key is removed only if it is on this list AND the game no longer knows it;
	// any other unknown key is left alone (it may belong to another build, or be a typo the player can still fix).
	const char* const ObsoleteKeys[] = { "render", "stash", "arguments", "startpoint", "exevalidating", "Doom_Music" };

	// Renamed options: the player's value moves to the new name. Example: { "OldName", "NewName" }
	struct RenamedKey { const char* oldName; const char* newName; };
	const RenamedKey RenamedKeys[] = { { nullptr, nullptr } };

	enum { MAX_CONFIG_SIZE = 1024 * 1024 };

	// one "set <key> <value>"; positions in the text
	struct Setting {
		size_t lineBegin, lineEnd; // the line, lineEnd is after its line end
		size_t set, key, keyEnd, value, valueEnd; // value == valueEnd: no value
	};

	bool SameName( const string& a, const char* b ){ return _stricmp( a.c_str(), b ) == 0; }

	bool IsKnownKey( const string& key )
	{
		for( int i = 0; ConfigStructure[i].type; ++i )
			if( ConfigStructure[i].type == cfgString && SameName( key, ConfigStructure[i].name ) ) return true;
		return false;
	}

	size_t NextLine( const string& text, size_t pos )
	{
		pos = text.find( '\n', pos );
		return pos == string::npos ? text.size() : pos + 1;
	}

	size_t FirstNonSpace( const string& text, size_t pos, size_t end )
	{
		while( pos < end && strchr( " \t\r\n\v\f", text[pos] ) ) ++pos;
		return pos;
	}

	size_t WordEnd( const string& text, size_t pos, size_t end )
	{
		while( pos < end && ! strchr( " \t\r\n\v\f", text[pos] ) ) ++pos;
		return pos;
	}

	// Reads the text the way ConfigLoad does: words, where a word that starts with // hides the rest of the line
	vector<Setting> ParseSettings( const string& text )
	{
		vector<Setting> settings;
		size_t begin = text.compare( 0, 3, "\xEF\xBB\xBF" ) == 0 ? 3 : 0;
		for( size_t end; begin < text.size(); begin = end ){
			end = NextLine( text, begin );
			Setting s;
			enum { WANT_SET, WANT_KEY, WANT_VALUE } state = WANT_SET;
			for( size_t word = FirstNonSpace( text, begin, end ), wordEnd; word < end; word = FirstNonSpace( text, wordEnd, end ) ){
				wordEnd = WordEnd( text, word, end );
				if( text.compare( word, 2, "//" ) == 0 ) break;
				switch( state ){
				case WANT_SET:
					if( SameName( text.substr( word, wordEnd - word ), "set" ) ){ s.set = word; state = WANT_KEY; }
					break;
				case WANT_KEY:
					s = { begin, end, s.set, word, wordEnd, wordEnd, wordEnd };
					state = WANT_VALUE;
					break;
				case WANT_VALUE:
					s.value = word;
					s.valueEnd = wordEnd;
					settings.push_back( s );
					state = WANT_SET;
					break;
				}
			}
			if( state == WANT_VALUE ) settings.push_back( s );
		}
		return settings;
	}

	string KeyOf( const string& text, const Setting& s ){ return text.substr( s.key, s.keyEnd - s.key ); }

	// The last one: it wins in ConfigLoad when a key is there twice
	bool FindSetting( const string& text, const char* key, Setting& found, size_t limit = string::npos )
	{
		bool isFound = false;
		for( const Setting& s : ParseSettings( text ) )
			if( s.lineBegin < limit && SameName( KeyOf( text, s ), key ) ){ found = s; isFound = true; }
		return isFound;
	}

	// Beginning of the comment lines right above the line
	size_t CommentBegin( const string& text, size_t lineBegin )
	{
		while( lineBegin > 0 ){
			const size_t prevEnd = lineBegin - 1; // its '\n'
			const size_t newline = prevEnd ? text.rfind( '\n', prevEnd - 1 ) : string::npos;
			const size_t prev = newline == string::npos ? 0 : newline + 1;
			const size_t word = FirstNonSpace( text, prev, prevEnd );
			if( text.compare( word, 2, "//" ) != 0 ) break;
			lineBegin = prev;
		}
		return lineBegin;
	}

	// Beginning of the [hotkey] sections, or the end of the text. Nothing may be added below it: CustomKeysLoad
	// (Main.cpp) takes every spell name there for a hotkey, in comments too ("... on top of your Reflect icon").
	size_t HotkeysBegin( const string& text )
	{
		for( size_t line = 0; line < text.size(); line = NextLine( text, line ) ){
			const size_t word = FirstNonSpace( text, line, NextLine( text, line ) );
			if( word < text.size() && text[word] == '[' && word < NextLine( text, line ) ) return CommentBegin( text, line );
		}
		return text.size();
	}

	string JoinTemplate( const char* const* pieces )
	{
		string text;
		for( ; *pieces; ++pieces ) text += *pieces;
		return text;
	}

	// Line ends of the template (\n) -> of the file
	string WithLineEnds( const string& text, const char* lineEnd )
	{
		string out;
		for( char c : text ){ if( c == '\n' ) out += lineEnd; else out += c; }
		return out;
	}

	const char* LineEndOf( const string& text )
	{
		const size_t pos = text.find( '\n' );
		return pos == string::npos || ( pos > 0 && text[pos - 1] == '\r' ) ? "\r\n" : "\n";
	}

	void ReplaceValue( string& text, const Setting& s, const string& value )
	{
		if( s.value == s.valueEnd ){ text.insert( s.keyEnd, " " + value ); return; }
		if( text.compare( s.value, s.valueEnd - s.value, value ) == 0 ) return;
		// "on//comment" is one word for ConfigLoad: keep the comment, but separate it
		const size_t comment = text.find( "//", s.value );
		const bool isGlued = comment != string::npos && comment < s.valueEnd;
		text.replace( s.value, ( isGlued ? comment : s.valueEnd ) - s.value, isGlued ? value + " " : value );
	}

	// Adds the option next to its neighbours from the template, with its description
	void AddSetting( string& text, const string& pattern, const vector<Setting>& options, size_t index )
	{
		const Setting& option = options[index];
		const size_t blockBegin = CommentBegin( pattern, option.lineBegin );
		const char* lineEnd = LineEndOf( text );
		const string block = WithLineEnds( pattern.substr( blockBegin, option.lineEnd - blockBegin ), lineEnd );

		const size_t limit = HotkeysBegin( text );
		size_t place = limit;
		Setting neighbour;
		bool isPlaced = false;
		for( size_t i = index; ! isPlaced && i-- > 0; )
			if( FindSetting( text, KeyOf( pattern, options[i] ).c_str(), neighbour, limit ) ){ place = neighbour.lineEnd; isPlaced = true; }
		for( size_t i = index + 1; ! isPlaced && i < options.size(); ++i )
			if( FindSetting( text, KeyOf( pattern, options[i] ).c_str(), neighbour, limit ) ){ place = CommentBegin( text, neighbour.lineBegin ); isPlaced = true; }
		if( place == 0 && text.compare( 0, 3, "\xEF\xBB\xBF" ) == 0 ) place = 3;
		const bool isLineOpen = place > 0 && place == text.size() && text[place - 1] != '\n';
		text.insert( place, ( isLineOpen ? lineEnd : "" ) + block );
	}

	void RemoveSetting( string& text, const Setting& s )
	{
		const vector<Setting> settings = ParseSettings( text );
		int sameLine = 0;
		for( const Setting& other : settings ) if( other.lineBegin == s.lineBegin ) ++sameLine;
		if( sameLine == 1 ) text.erase( s.lineBegin, s.lineEnd - s.lineBegin );
		else text.erase( s.set, s.valueEnd - s.set );
	}

	string NewConfigText()
	{
		string text;
		for( const char* const* pieces : { ConfigTemplatePlayer, ConfigTemplateTechnical } )
			for( ; *pieces; ++pieces ){
				string piece = *pieces;
				const vector<Setting> settings = ParseSettings( piece );
				size_t left = settings.size();
				for( size_t i = settings.size(); i-- > 0; ) // options this build does not have
					if( ! IsKnownKey( KeyOf( piece, settings[i] ) ) ){
						const size_t begin = CommentBegin( piece, settings[i].lineBegin );
						piece.erase( begin, settings[i].lineEnd - begin );
						--left;
					}
				if( left || settings.empty() ) text += piece; // no heading without options
			}
		return WithLineEnds( text, "\r\n" );
	}

	void UpgradeText( string& text )
	{
		Setting s, other;
		for( const RenamedKey& renamed : RenamedKeys ){
			if( ! renamed.oldName || IsKnownKey( renamed.oldName ) || ! IsKnownKey( renamed.newName ) ) continue;
			while( FindSetting( text, renamed.oldName, s ) ){
				if( FindSetting( text, renamed.newName, other ) ) RemoveSetting( text, s );
				else text.replace( s.key, s.keyEnd - s.key, renamed.newName );
			}
		}
		for( const char* key : ObsoleteKeys )
			if( ! IsKnownKey( key ) )
				while( FindSetting( text, key, s ) ) RemoveSetting( text, s );

		const string pattern = JoinTemplate( ConfigTemplatePlayer );
		const vector<Setting> options = ParseSettings( pattern );
		for( size_t i = 0; i < options.size(); ++i ){
			const string key = KeyOf( pattern, options[i] );
			if( IsKnownKey( key ) && ! FindSetting( text, key.c_str(), s ) ) AddSetting( text, pattern, options, i );
		}
	}

	enum ReadResult { READ_OK, READ_NO_FILE, READ_ERROR };

	ReadResult ReadConfig( const char* path, string& text )
	{
		const DWORD attributes = GetFileAttributesA( path );
		if( attributes == INVALID_FILE_ATTRIBUTES ) return GetLastError() == ERROR_FILE_NOT_FOUND ? READ_NO_FILE : READ_ERROR;
		if( attributes & ( FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY ) ) return READ_ERROR; // read-only: the player's wish
		FILE* file = fopen( path, "rb" );
		if( ! file ) return READ_ERROR;
		text.clear();
		char buffer[4096];
		for( size_t size; ( size = fread( buffer, 1, sizeof(buffer), file ) ) > 0 && text.size() <= MAX_CONFIG_SIZE; ) text.append( buffer, size );
		const bool isRead = ! ferror( file );
		fclose( file );
		// too big or with zeros (UTF-16): not a file this code understands
		if( ! isRead || text.size() > MAX_CONFIG_SIZE || text.find( '\0' ) != string::npos ) return READ_ERROR;
		const size_t begin = text.compare( 0, 3, "\xEF\xBB\xBF" ) == 0 ? 3 : 0;
		return FirstNonSpace( text, begin, text.size() ) == text.size() ? READ_NO_FILE : READ_OK; // empty: the same as none
	}

	// Through a temporary file, so that the config is never left half written
	bool WriteConfig( const char* path, const string& text )
	{
		const string tempPath = string( path ) + ".tmp";
		FILE* file = fopen( tempPath.c_str(), "wb" );
		bool isWritten = file && fwrite( text.data(), 1, text.size(), file ) == text.size();
		if( file ) isWritten = fclose( file ) == 0 && isWritten;
		if( isWritten && MoveFileExA( tempPath.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) ) return true;
		if( file ) DeleteFileA( tempPath.c_str() );
		return false;
	}
}

//----- (thmod) -----------------------------------------------------------
bool ConfigFile_SetValue( const char* key, const char* value, const char* path /*= "config.ini"*/ )
{
	if( ! *value || strpbrk( value, " \t\r\n\v\f" ) || strstr( value, "//" ) || ! IsKnownKey( key ) ) return false;
	string text;
	const ReadResult result = ReadConfig( path, text );
	if( result == READ_ERROR ) return false;
	if( result == READ_NO_FILE ) text = NewConfigText();
	const string oldText = text;

	Setting s;
	if( ! FindSetting( text, key, s ) ){
		const string pattern = JoinTemplate( ConfigTemplatePlayer );
		const vector<Setting> options = ParseSettings( pattern );
		for( size_t i = 0; i < options.size(); ++i )
			if( SameName( KeyOf( pattern, options[i] ), key ) ){ AddSetting( text, pattern, options, i ); break; }
		if( ! FindSetting( text, key, s ) ){ // not in the template
			const string line = string( "set " ) + key + " " + value + LineEndOf( text );
			const size_t place = HotkeysBegin( text );
			const bool isLineOpen = place > 0 && place == text.size() && text[place - 1] != '\n';
			text.insert( place, ( isLineOpen ? LineEndOf( text ) : "" ) + line );
			FindSetting( text, key, s );
		}
	}
	ReplaceValue( text, s, value );
	return ( result == READ_OK && text == oldText ) || WriteConfig( path, text );
}

//----- (thmod) -----------------------------------------------------------
bool ConfigFile_Upgrade( const char* path /*= "config.ini"*/ )
{
	string text;
	switch( ReadConfig( path, text ) ){
	case READ_NO_FILE: return WriteConfig( path, NewConfigText() );
	case READ_ERROR:   return false;
	case READ_OK:      break;
	}
	const string oldText = text;
	UpgradeText( text );
	if( text == oldText ) return true;
	// the player's file from before the upgrade
	return CopyFileA( path, ( string( path ) + ".bak" ).c_str(), FALSE ) && WriteConfig( path, text );
}
