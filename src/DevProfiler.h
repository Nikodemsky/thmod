#pragma once
// ============================================================================================
// (thmod) SAMPLING PROFILER -- where does the main thread really spend its time?
// ============================================================================================
// A developer tool, included by Main.cpp only. OFF unless a file "profiler_on.flag" lies next to the exe when the first
// game starts ("profiler_on.txt" / "profiler_on.flag.txt" work too: Windows likes to hide extensions). Without the file
// no thread is started and nothing is written.
// HOW: a thread stops the main thread about 1000 times a second for a few microseconds, notes where it was and who
// called it, and lets it go. Every PROF_SEGMENT_MS the notes are written to "profiler.log" next to the exe, with what
// was on screen (level, FPS, monsters, missiles, lights). The addresses become function names with the linker's map of
// the SAME build (Sanctuary.map): python tools/profile_report.py profiler.log Sanctuary.map
// RULE: between SuspendThread and ResumeThread nothing may allocate, lock or call the CRT -- the main thread may be
// stopped while it holds the heap's lock. Sample() below only reads memory and writes into its own fixed buffers.
#include <intrin.h>

namespace DevProfiler {

const int   PROF_DEPTH      = 24;			// callers kept per sample
const int   PROF_SLOTS      = 1 << 15;		// different call stacks per segment (more: counted as lost)
const DWORD PROF_SEGMENT_MS = 10000;
const long  PROF_LOG_MAX    = 96 << 20;		// bytes; then the profiler stops writing

struct Stack { uint hash; int hits; int n; int scanned; uint pc[ PROF_DEPTH + 1 ]; };	// pc[0] = where it was, then the callers
static Stack* Slots = 0;
static HANDLE MainThread = 0;
static uint StackBase = 0;				// the main thread's highest stack address
static uint ImageBase = 0, TextLo = 0, TextHi = 0;	// the exe's code
static char Dir[ MAX_PATH ] = "";

static bool IsCode( uint a ){ return a >= TextLo + 8 && a < TextHi; }
// a return address: inside the exe's code, right after a call instruction
static bool IsReturn( uint a )
{
	if( !IsCode( a ) ) return false;
	const uchar* p = (const uchar*)a;
	return p[ -5 ] == 0xE8
	    || ( p[ -2 ] == 0xFF && ( p[ -1 ] & 0x38 ) == 0x10 ) || ( p[ -3 ] == 0xFF && ( p[ -2 ] & 0x38 ) == 0x10 )
	    || ( p[ -4 ] == 0xFF && ( p[ -3 ] & 0x38 ) == 0x10 ) || ( p[ -6 ] == 0xFF && ( p[ -5 ] & 0x38 ) == 0x10 )
	    || ( p[ -7 ] == 0xFF && ( p[ -6 ] & 0x38 ) == 0x10 );
}

// The main thread is stopped here: see RULE above.
static bool Sample( const CONTEXT& c, Stack& s )
{
	s.n = 0; s.scanned = 0;
	s.pc[ s.n++ ] = c.Eip;
	const uint sp = c.Esp & ~3u;
	if( sp >= StackBase || StackBase - sp > ( 16u << 20 ) ) return false;
	uint fp = c.Ebp;
	const bool frameOk = !( fp & 3 ) && fp >= sp && fp + 8 <= StackBase;
	// A function without a frame of its own (memcpy, a driver) hides its direct caller from the frame chain: the first
	// return address between the stack pointer and the frame is that caller. Kept apart (slot 1, 0 = none): the report
	// uses it only when pc[0] is such a function.
	uint direct = 0;
	const uint scanEnd = frameOk ? min( fp, sp + 4096 ) : min( StackBase, sp + 4096 );
	for( uint a = sp; a + 4 <= scanEnd; a += 4 ) if( IsReturn( *(const uint*)a ) ){ direct = *(const uint*)a; break; }
	s.pc[ s.n++ ] = direct;
	int found = 0;
	if( frameOk ){
		for( int guard = 0; guard < 200 && s.n <= PROF_DEPTH; ++guard ){
			const uint ret = ( (const uint*)fp )[ 1 ], next = ( (const uint*)fp )[ 0 ];
			if( IsReturn( ret ) ){ s.pc[ s.n++ ] = ret; ++found; }
			if( ( next & 3 ) || next <= fp || next + 8 > StackBase ) break;
			fp = next;
		}
	}
	if( !found ){	// no usable chain (inside a driver): whatever looks like a return address, nearest first
		s.scanned = 1;
		const uint end = min( StackBase, sp + 65536 );
		for( uint a = sp; a + 4 <= end && s.n <= PROF_DEPTH; a += 4 ) if( IsReturn( *(const uint*)a ) ) s.pc[ s.n++ ] = *(const uint*)a;
	}
	return true;
}

static void Count( const Stack& s, int& lost )
{
	uint h = 2166136261u;
	for( int i = 0; i < s.n; ++i ) h = ( h ^ s.pc[ i ] ) * 16777619u;
	if( !h ) h = 1;
	for( int k = 0; k < 64; ++k ){
		Stack& t = Slots[ ( h + k ) & ( PROF_SLOTS - 1 ) ];
		if( t.hits && t.hash == h && t.n == s.n && !memcmp( t.pc, s.pc, s.n * sizeof( uint ) ) ){ ++t.hits; return; }
		if( !t.hits ){ t = s; t.hash = h; t.hits = 1; return; }
	}
	++lost;
}

// What the game showed at the last sample. Kept with the samples: a segment also ends because the level has changed, and
// read at that moment these would describe the new level.
static char Game[ 256 ] = "";
static void DescribeGame()
{
	sprintf( Game, "level=%d quest=%d %dx%d monsters=%d missiles=%d lights=%d ultra=%d tree=%d sun=%d grass=%d map=%d",
		(int)(DUNGEON)Dungeon, (int)Dungeon->isQuest, ScreenWidth, ScreenHeight,
		MonstersCount, MissileAmount, LightsCount, (int)g_ARGBLighting, TreeSway, SunRays, GrassBlades, AutomapMode );
}

static void WriteSegment( FILE* f, int samples, int lost, DWORD ms, int fpsSum, int fpsN )
{
	fprintf( f, "SEG ms=%lu samples=%d lost=%d fps=%d %s\n", (unsigned long)ms, samples, lost, fpsN ? fpsSum / fpsN : 0, Game );
	for( int i = 0; i < PROF_SLOTS; ++i ){
		const Stack& s = Slots[ i ];
		if( !s.hits ) continue;
		fprintf( f, "%d %d", s.hits, s.scanned );
		if( s.pc[ 0 ] >= TextLo && s.pc[ 0 ] < TextHi ) fprintf( f, " %x", s.pc[ 0 ] );
		else{	// outside the exe's code: module+offset
			HMODULE m = 0; char path[ MAX_PATH ] = "?";
			if( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)s.pc[ 0 ], &m ) && m ) GetModuleFileNameA( m, path, MAX_PATH );
			path[ MAX_PATH - 1 ] = 0;
			char* name = strrchr( path, '\\' ); name = name ? name + 1 : path;
			for( char* q = name; *q; ++q ) if( *q == ' ' ) *q = '_';
			fprintf( f, " @%s+%x", name, s.pc[ 0 ] - (uint)m );
		}
		for( int k = 1; k < s.n; ++k ) fprintf( f, " %x", s.pc[ k ] );
		fputc( '\n', f );
	}
	fflush( f );
}

static DWORD WINAPI Thread( LPVOID )
{
	// 1 ms sleeps: winmm is loaded by hand, the project does not link it
	typedef UINT( WINAPI* PeriodFn )( UINT );
	if( HMODULE mm = LoadLibraryA( "winmm.dll" ) ) if( PeriodFn period = (PeriodFn)GetProcAddress( mm, "timeBeginPeriod" ) ) period( 1 );
	char path[ MAX_PATH + 32 ];
	sprintf( path, "%sprofiler.log", Dir );
	FILE* f = fopen( path, "w" );
	if( !f ) return 0;
	fprintf( f, "PROFILER 1 base=%x text=%x-%x\n", ImageBase, TextLo, TextHi );
	int samples = 0, lost = 0, fpsSum = 0, fpsN = 0;
	DWORD start = GetTickCount();
	int level = -1;
	for( ;; ){
		Sleep( 1 );
		const DWORD now = GetTickCount();
		if( gbRunGame != 1 ){	// menus and loading screens are not measured
			if( samples ){ memset( Slots, 0, sizeof( Stack ) * PROF_SLOTS ); samples = lost = fpsSum = fpsN = 0; }
			start = now; level = -1;
			continue;
		}
		const int lvl = (int)(DUNGEON)Dungeon;
		const bool newLevel = lvl != level;
		if( samples && ( newLevel || now - start >= PROF_SEGMENT_MS ) ){
			if( ftell( f ) < PROF_LOG_MAX ) WriteSegment( f, samples, lost, now - start, fpsSum, fpsN );
			memset( Slots, 0, sizeof( Stack ) * PROF_SLOTS );
			samples = lost = fpsSum = fpsN = 0; start = GetTickCount();
		}
		level = lvl;
		Stack s; CONTEXT c;
		c.ContextFlags = CONTEXT_CONTROL;	// Eip, Esp, Ebp
		if( SuspendThread( MainThread ) == (DWORD)-1 ) continue;
		const bool ok = GetThreadContext( MainThread, &c ) && Sample( c, s );
		ResumeThread( MainThread );
		if( !ok ) continue;
		++samples; fpsSum += FPS; ++fpsN;
		Count( s, lost );
		DescribeGame();
	}
}

// Called by the main thread when a game starts (Main.cpp RunGameLoop); does something only the first time.
static void Start()
{
	static bool tried = false;
	if( tried ) return;
	tried = true;
	if( !GetModuleFileNameA( 0, Dir, MAX_PATH ) ) return;
	Dir[ MAX_PATH - 1 ] = 0;
	char* slash = strrchr( Dir, '\\' );
	if( !slash ) return;
	slash[ 1 ] = 0;
	bool on = false;
	const char* const flags[] = { "profiler_on.flag", "profiler_on.txt", "profiler_on.flag.txt" };
	for( const char* name : flags ){
		char path[ MAX_PATH + 32 ];
		sprintf( path, "%s%s", Dir, name );
		if( GetFileAttributesA( path ) != INVALID_FILE_ATTRIBUTES ) on = true;
	}
	if( !on ) return;
	// the exe's code: its largest executable section (an incremental build also has a big empty .textbss)
	ImageBase = (uint)GetModuleHandleA( 0 );
	const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*)( ImageBase + ( (const IMAGE_DOS_HEADER*)ImageBase )->e_lfanew );
	const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION( nt );
	for( int i = 0; i < nt->FileHeader.NumberOfSections; ++i ){
		if( ( sec[ i ].Characteristics & IMAGE_SCN_MEM_EXECUTE ) && sec[ i ].SizeOfRawData > TextHi - TextLo ){
			TextLo = ImageBase + sec[ i ].VirtualAddress; TextHi = TextLo + min( (uint)sec[ i ].SizeOfRawData, (uint)sec[ i ].Misc.VirtualSize );
		}
	}
	if( !TextLo ) return;
	StackBase = __readfsdword( 4 );	// the thread block: the stack's upper end
	Slots = (Stack*)calloc( PROF_SLOTS, sizeof( Stack ) );
	if( !Slots ) return;
	if( !DuplicateHandle( GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &MainThread, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0 ) ) return;
	HANDLE t = CreateThread( 0, 0, Thread, 0, 0, 0 );
	if( t ){ SetThreadPriority( t, THREAD_PRIORITY_TIME_CRITICAL ); CloseHandle( t ); }
}

}
