// The hit boxes that are kept are those that would be worked out (engine-h9-studiocache.patch). engine/common/mod_studio.c itself, built as a library
// with what it needs of the engine stood in for here; test_studiocache.py builds it and calls it with the game's models. No program is started.
#include "common.h"
#include "server.h"
#include "studio.h"

convar_t mod_studiocache, h9_studiocache;
static byte pool[64];
static model_t models[2048];
svgame_static_t svgame;
fs_globals_t *FI;
static edict_t people[2]; // one with a shield, one without

void Con_Reportf( const char *fmt, ... ) {}
void Con_Printf( const char *fmt, ... ) {}
void Con_DPrintf( const char *fmt, ... ) {}
void *_Mem_Alloc( poolhandle_t p, size_t size, qboolean clear, const char *filename, int fileline ) { return calloc( 1, size ); }

typedef struct { int model, seq, shield; float frame; vec3_t angles, origin, size; byte controller[4], blending[2]; } ask_t;

static uint rnd = 1;
static uint R( uint n ) { rnd = rnd * 1664525u + 1013904223u; return ( rnd >> 8 ) % n; }

__declspec(dllexport) void model( int i, void *data ) { models[i].type = mod_studio; models[i].cache.data = data; sprintf( models[i].name, "m%d", i ); }
__declspec(dllexport) void clear( void ) { Mod_ClearStudioCache(); }

static int Ask( ask_t *a, hull_t **h, float store )
{
	int n = -1;
	mod_studiocache.value = store >= 0.0f;
	h9_studiocache.value = store;
	*h = Mod_HullForStudio( &models[a->model], a->frame, a->seq, a->angles, a->origin, a->size, a->controller, a->blending, &n, a->shield ? &people[0] : a->seq & 1 ? NULL : &people[1] );
	return n;
}

// "asks" times one of "crowd" men, who change now and then, is asked for with the big store and right after without any: the same boxes, the same groups
__declspec(dllexport) int run( int nummodels, int crowd, int asks, uint seed, int *found, float *spent )
{
	static mplane_t was[MAXSTUDIOBONES * 6];
	static uint groups[MAXSTUDIOBONES];
	ask_t *men = calloc( crowd, sizeof( ask_t ));
	int bad = 0;

	rnd = seed | 1;
	Mod_ResetStudioAPI();
	Mod_InitStudioHull();
	{
		static fs_globals_t fi;
		static gameinfo_t gi;

		gi.max_edicts = 2;
		fi.GameInfo = &gi;
		FI = &fi;
	}
	svgame.edicts = people;
	people[0].v.gamestate = 1;

	for( int k = 0; k < asks; k++ )
	{
		int i = R( crowd ), n, m;
		ask_t *a = &men[i];
		hull_t *h;
		const studiohdr_t *hdr;

		if( k < crowd ) i = k, a = &men[i];
		if( k < crowd || R( 6 ) == 0 )
		{
			mstudioseqdesc_t *s;

			if( k < crowd || R( 4 ) == 0 )
				a->model = R( nummodels );
			hdr = models[a->model].cache.data;
			s = (mstudioseqdesc_t *)((byte *)hdr + hdr->seqindex );
			switch( k < crowd ? 0 : R( 6 ))
			{
			case 0:
				do a->seq = R( hdr->numseq ); while( s[a->seq].seqgroup );
				a->frame = R( 2560 ) / 10.0f;
				for( int j = 0; j < 3; j++ ) a->angles[j] = R( 3600 ) / 10.0f - 180.0f, a->origin[j] = R( 80000 ) / 10.0f - 4000.0f;
				a->size[0] = a->size[1] = a->size[2] = R( 2 ) * 0.5f;
				break;
			case 1: a->frame = R( 256 ); break;
			case 2: a->origin[R( 3 )] += 0.125f; break;
			case 3: a->angles[R( 3 )] += 0.5f; break;
			case 4: a->controller[R( 4 )] = R( 256 ); a->blending[R( 2 )] = R( 256 ); break;
			case 5: a->shield ^= 1; break;
			}
			if( a->seq >= hdr->numseq || s[a->seq].seqgroup ) a->seq = 0;
		}
		hdr = models[a->model].cache.data;

		n = Ask( a, &h, 1.0f );
		if( !h ) { bad++; continue; }
		for( int j = 0; j < n; j++ )
		{
			memcpy( &was[j * 6], h[j].planes, sizeof( mplane_t ) * 6 );
			groups[j] = Mod_HitgroupForStudioHull( j );
		}
		// other boxes lie where the answer is worked out before it is worked out anew
		{ ask_t other = men[R( crowd )]; Ask( &other, &h, -1.0f ); }
		m = Ask( a, &h, -1.0f );
		if( m != n ) { bad++; continue; }
		for( int j = 0; j < n; j++ )
		{
			if( a->shield && j == 21 ) continue; // left out: nobody writes it
			if( memcmp( &was[j * 6], h[j].planes, sizeof( mplane_t ) * 6 ) || groups[j] != (uint)Mod_HitgroupForStudioHull( j )) { bad++; break; }
		}
	}
	*found = h9_store.last; // so many were worked out, the rest was kept
	*spent = (float)h9_store.boxes;
	free( men );
	return bad;
}

// the time of "asks" looks at a crowd that stands, for each kind of store
__declspec(dllexport) double timing( int nummodels, int crowd, int asks, float store )
{
	ask_t *men = calloc( crowd, sizeof( ask_t ));
	LARGE_INTEGER a, b, f;
	hull_t *h;

	rnd = 77;
	for( int i = 0; i < crowd; i++ )
	{
		men[i].model = R( nummodels );
		for( int j = 0; j < 3; j++ ) men[i].origin[j] = R( 8000 );
		men[i].size[0] = men[i].size[1] = men[i].size[2] = 0.5f;
	}
	Mod_ClearStudioCache();
	QueryPerformanceFrequency( &f ); QueryPerformanceCounter( &a );
	for( int k = 0; k < asks; k++ ) Ask( &men[R( crowd )], &h, store );
	QueryPerformanceCounter( &b );
	free( men );
	return ( b.QuadPart - a.QuadPart ) * 1.0e6 / f.QuadPart / asks;
}
