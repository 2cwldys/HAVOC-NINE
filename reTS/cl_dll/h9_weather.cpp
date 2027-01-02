// H9: weather under the open sky, the client's half. h9_weather.h is the outline; h9_weather.sma says what the weather is.
//
// Once a map, when the server has weather on it, the map's file is walked in slices (h9_weather_sky.h): with no place under the sky there is none of this.
// Each frame, from the camera:
//   1. a few columns of the ground round it are asked how far down the rain falls (wx::Field: traces, at most COLUMNS a frame);
//   2. the drops and flakes are where the seed and the time say, and drawn where their column is open;
//   3. the sounds go by how near the open air is: outside, through a door, through a roof, or not at all deep inside;
//   4. clouds over the map's sky, the fog, the breath of people out in the cold;
//   5. the new renderer is told how much snow and water lies, and feet leave prints in it (h9_weather_ground.inl);
//   6. ... and how much of both is on each body (h9_weather_body.inl);
//   7. ... and on each pane of glass, and what falls through when it breaks (h9_weather_glass.inl);
//   8. what lands on the lens of the view while it is out in it: water that bends the picture behind it, flakes, dust (h9_weather_screen.inl,
//      h9_screencopy.cpp, from the HUD's redraw).
// Every array is fixed, nothing is allocated in a frame. The fog is the same for every player whatever his settings: only the particles can be turned down.
#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "triangleapi.h"
#include "com_model.h"
#include "studio.h"
#include "event_api.h"
#include "pm_defs.h"
extern playermove_t* pmove; // pm_shared.cpp: the client's player move, the engine's
#include "pm_movevars.h"
#include "pmtrace.h"
#include "ref_params.h"
#include "Exports.h"
#include "parsemsg.h" // H9Blast
#include "r_studioint.h"
#include "h9_rallycar.h" // H9RallyCam_LocalIsCar
#include "h9_farspot.h"
#include "ms/ms_charsel.h"

#include "h9_chatbubble.h" // H9_IsCloaked
#include "h9_weather.h"
#include "ts_emitter.h" // TSEmitter_FallsHere: where the map's own rain is
#include "h9_vehdust.h" // H9VehDust_GroundLum
#include "h9_gore.h" // H9Gore_BloodySteps: blood's prints come first
#include "h9_weather_body_calc.h"
#include "h9_weather_calc.h"
#include "h9_weather_glass_calc.h"
#include "h9_weather_ground_calc.h"
#include "h9_feet_calc.h" // whose model leaves prints
#include "h9_weather_sand_calc.h"
#include "h9_weather_screen_calc.h"
#include "h9_screencopy.h"
#include "h9_implantfx.h" // H9ImplantFx_SoundSlow
#include "h9_weather_sky.h"
#include "h9_strategy_hud.h" // H9Strategy_TopDown
#include "ms/eventlog.h" // MSEventLog_Line

#include <ctype.h>
#include <string.h>
#include <math.h>
#include <memory>

extern engine_studio_api_t IEngineStudio;
extern float g_flClientSlow;        // ts_powerup_hud.cpp: 1, less in slow motion
extern bool EV_ShooterIsMech(int idx); // ev_ts.cpp

using namespace wx;

namespace
{

// ---- the budgets ----------------------------------------------------------------------------------------------------------------------------------

const int COLUMNS = 8;         // columns found a frame while something falls
const int COLUMNS_IDLE = 3;    // ... while nothing does
const int MAX_RAIN = RAIN_MAX; // 650 as it was, more only in a storm out of a match (RainShare)
const int MAX_FLAKES = 900;
const int MAX_SHEETS = 150;    // far away: pictures of many drops
const int FAR_SQUARES = 2;     // squares of the furthest rain found a frame, five columns each
const int MAX_SPLASHES = 640; // a foot's splash is up to 10 of them, and a crowd runs through a puddle
const int SPLASH_BIRTHS = 4;   // a frame, one trace each
const int MAX_PUFFS = 96;
const int MAX_PEOPLE = 64;
const int WALK_LIMIT = 20000;  // places of the map looked at
const int WALK_SLICE = 500;    // ... a frame
const float BREATH_DIST = 1000.0f;
const float MATCH_SNOW = 0.6f; // in a match the flakes are fewer, so that they hide nobody

const Fall RAIN = {420, 260, 380, 1150, 0.25f, 0};
const Fall FLAKES = {360, 220, 300, 70, 0.5f, 9};
const Fall RAIN_FAR = {900, 350, 550, 900, 0.2f, 0};
const float FAR_RAIN_ALPHA = 0.16f, FURTHEST_RAIN_ALPHA = 0.15f; // the sheets of far rain, times RainSheets
const Fall SNOW_FAR = {900, 350, 550, 75, 0.3f, 0};

#define SND_STOP_ (1 << 5)
#define SND_CHANGE_VOL_ (1 << 6)
#define SND_CHANGE_PITCH_ (1 << 7)

// ---- cvars ----------------------------------------------------------------------------------------------------------------------------------------

cvar_t* s_cvOn;     // cl_h9_weather: 0 no particles, 1 a third of them, 2 all
cvar_t* s_cvVolume; // cl_h9_weather_volume
cvar_t* s_cvRainBright; // cl_h9_weather_rain: how bright and thick the rain's streaks are, 0.5 to 1.5 (1)
cvar_t* s_cvBreath; // cl_h9_breath
cvar_t* s_cvPrints; // cl_h9_footprints: prints in snow and sand, wet ones from puddles (h9_weather_ground.inl)
cvar_t* s_cvSplash; // cl_h9_splashes: a foot in a puddle (or in a pool of blood, h9_gore_blood.h) splashes
cvar_t* s_cvNotice; // cl_h9_weather_notice: 1 a line and a flash as the weather turns, 2 the line alone, 0 neither
float s_tintAt = -100; // when the flash began
int s_tintHow = 0;     // its colour: 0 rain or snow, 1 sand, 2 acid rain
cvar_t* s_cvRace;   // cl_h9_raceweather (h9_racefx.cpp): the race's own snow or rain

// ---- what is known of the weather and the map -------------------------------------------------------------------------------------------------------

bool s_have = false; // the server has weather on this map
Message s_msg;
State s_from, s_now;
float s_since = 0;   // the time the last message came
float s_time = -1, s_dt = 0;
double s_rainT = 0, s_snowT = 0, s_windX = 0, s_windY = 0; // seconds of falling, units of wind

enum Walk
{
	WALK_NOT,
	WALK_ON,
	WALK_DONE
};
Walk s_walk = WALK_NOT;
byte* s_file = nullptr;
std::unique_ptr<wxsky::Map> s_map;
bool s_sky = false;  // a player can stand under the sky here
float s_share = 0;   // of the places, so many are under it

Field s_field;
FarField s_far;
Brushes s_brushes;    // the solid brush entities in view: doors, trains, walls, ships (CollectBrushes)
float s_fogOpen = -1; // how much of the weather's fog is seen, blended (FogOpen); -1: not yet
V3 s_eye, s_fwd, s_right, s_up;
float s_zmax = 4096;
bool s_wet = false;       // the camera is under water
float s_exposed = 0;      // 1 under the sky, 0 inside
float s_through = 0;      // how much comes through the roof or the wall, 0 to 1
float s_exposedTo = 0, s_throughTo = 0, s_nextEar = 0;

char s_skyName[32] = "";
char s_level[64] = ""; // the map all of this is about
float s_horizon[3] = {120, 126, 134}, s_high[3] = {120, 126, 134}; // the sky picture's colours, at the horizon and over it

struct
{
	bool on;
	float color[3], start, end;
	int how;
} s_fog; // as it was last given to the engine

float Lum(const float c[3]) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }
float Rnd(float lo, float hi) { return gEngfuncs.pfnRandomFloat(lo, hi); }
int Level() { return s_cvOn != nullptr ? (int)Clamp(s_cvOn->value + 0.5f, 0.0f, 2.0f) : 2; }

// The race's own weather or the map's own rain is there: no second set of drops.
// The map's rain is "here" where enough of it is in the air (TSEmitter_FallsHere); s_mapHere is worked out once a frame, at the eye.
const float MAP_RAIN_RANGE = 640.0f;
bool s_mapHere = false;
bool OthersFall() { return s_mapHere || (s_cvRace != nullptr && s_cvRace->value >= 0.5f); }

// ---- the sprites (modelling/make-weather-art.py) ----------------------------------------------------------------------------------------------------

enum SprId
{
	SPR_WHITE,
	SPR_STREAK,
	SPR_RAIN,
	SPR_SNOW,
	SPR_FLAKE,
	SPR_SPLASH,
	SPR_RING,
	SPR_BREATH,
	SPR_PRINT,
	SPR_SAND,
	SPR_LENS, // on the screen: a drop's body, its light, a running drop's trail, grit
	SPR_N
};
const char* const SPR_PATH[SPR_N] = {"sprites/h9/wx_white.spr", "sprites/h9/wx_streak.spr", "sprites/h9/wx_rain.spr", "sprites/h9/wx_snow.spr",
	"sprites/h9/wx_flake.spr", "sprites/h9/wx_splash.spr", "sprites/h9/wx_ring.spr", "sprites/h9/wx_breath.spr", "sprites/h9/wx_print.spr", "sprites/h9/wx_sand.spr",
	"sprites/h9/wx_lens.spr"};
struct
{
	int handle;
	model_t* model;
	float nextTry;
} s_spr[SPR_N];

bool Bind(int id, int frame)
{
	auto& s = s_spr[id];
	if (s.handle == 0)
	{
		if (s_time < s.nextTry)
			return false;
		s.handle = SPR_Load(SPR_PATH[id]);
		if (s.handle == 0)
		{
			s.nextTry = s_time + 10.0f;
			return false;
		}
	}
	if (s.model == nullptr)
		s.model = (model_t*)gEngfuncs.GetSpritePointer((HSPRITE)s.handle);
	return s.model != nullptr && 0 != gEngfuncs.pTriAPI->SpriteTexture(s.model, frame < s.model->numframes ? frame : 0);
}

void Vtx(const V3& p, float s, float t)
{
	gEngfuncs.pTriAPI->TexCoord2f(s, t);
	gEngfuncs.pTriAPI->Vertex3f(p.x, p.y, p.z);
}

void Quad(const V3& c, const V3& right, const V3& up)
{
	Vtx(c - right + up, 0, 0);
	Vtx(c + right + up, 1, 0);
	Vtx(c + right - up, 1, 1);
	Vtx(c - right - up, 0, 1);
}

// Colours 0 to 1, real alpha: kRenderTransAlpha is the one mode of the engine's in which a vertex has its own.
void Color(const float c[3], float a)
{
	gEngfuncs.pTriAPI->Color4f(Clamp(c[0], 0, 1), Clamp(c[1], 0, 1), Clamp(c[2], 0, 1), Clamp(a, 0, 1));
}

// ---- traces ------------------------------------------------------------------------------------------------------------------------------------------

float s_skyZ = 0; // the height of the sky last found

// Against the map and whatever of brushes stands in it (doors, ships), not against people. Only between Push and Pop; the trace
// hull is given back as it was (EV_PopPMStates keeps the physics entities, not the hull)
struct EngineTracer : Tracer
{
	int hull;
	// players: the other players' boxes are solid (the engine's SetSolidPlayers(-1) adds every active player but this one, as a box, wherever his
	// model is not the physent's studio model that PM_STUDIO_IGNORE skips). A foot's trace leaves them out: it starts inside the box of the player
	// whose foot it is, and a line that starts in the solid finds no ground, so everybody's prints but this player's were lost
	explicit EngineTracer(bool players = true)
	{
		hull = pmove != nullptr ? pmove->usehull : 0;
		gEngfuncs.pEventAPI->EV_PushPMStates();
		if (players)
			gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	}
	~EngineTracer() override
	{
		gEngfuncs.pEventAPI->EV_PopPMStates();
		gEngfuncs.pEventAPI->EV_SetTraceHull(hull);
	}

	void Line(const V3& a, const V3& b, pmtrace_t& tr)
	{
		Vector s(a.x, a.y, a.z), e(b.x, b.y, b.z);
		memset(&tr, 0, sizeof(tr));
		tr.fraction = 1.0f;
		tr.ent = -1;
		gEngfuncs.pEventAPI->EV_PlayerTrace((float*)&s, (float*)&e, PM_STUDIO_IGNORE, -1, &tr);
		// and the brush entities the engine's physents may have left out: a closed roof door is a roof (Brushes, h9_weather_calc.h)
		if (pmove == nullptr || pmove->PM_TraceModel == nullptr || tr.startsolid || tr.allsolid)
			return;
		float frac = tr.fraction;
		bool inside = false;
		pmtrace_t nearest;
		memset(&nearest, 0, sizeof(nearest));
		const int which = NearestBrush(s_brushes.List(), a, b, frac, inside, [&](const Brush& br, float& f, bool& in) {
			cl_entity_t* ent = gEngfuncs.GetEntityByIndex(br.index);
			if (ent == nullptr || ent->model == nullptr || ent->model->type != mod_brush)
				return;
			physent_t pe;
			memset(&pe, 0, sizeof(pe));
			pe.model = ent->model;
			pe.origin = ent->curstate.origin;
			pe.angles = ent->curstate.angles;
			pe.solid = SOLID_BSP;
			pe.info = br.index;
			pmtrace_t t; // the engine fills it as a trace_t, the same fields up to `ent`
			memset(&t, 0, sizeof(t));
			t.fraction = 1.0f;
			f = pmove->PM_TraceModel(&pe, (float*)&s, (float*)&e, (trace_t*)&t);
			in = t.startsolid != 0 || t.allsolid != 0;
			if (!in && f < frac)
				nearest = t;
		});
		if (which < 0)
			return;
		if (inside)
		{
			tr.startsolid = tr.allsolid = 1;
			tr.fraction = 0;
			tr.endpos = s;
		}
		else
		{
			tr.fraction = frac;
			tr.endpos = s + (e - s) * frac;
			tr.plane = nearest.plane;
		}
		tr.ent = -2; // no physent of the engine's
	}

	bool Trace(const V3& a, const V3& b, V3& hit, bool& sky, bool& inside) override
	{
		pmtrace_t tr;
		Line(a, b, tr);
		inside = tr.startsolid != 0 || tr.allsolid != 0;
		sky = false;
		hit = V3(tr.endpos[0], tr.endpos[1], tr.endpos[2]);
		if (inside)
			return true;
		// A line goes through the sky and ends at the solid somewhere behind it, so the sky is the first of the map's faces on the way. Of a door or a ship
		// the line ends at, only what is before it counts; of the map itself, the face it ends at too.
		const V3 d = b - a;
		const float whole = d.Len();
		const V3 dir = d * (1.0f / (whole + 0.001f));
		float far = (hit - a).Len() + (tr.fraction < 1.0f && tr.ent == 0 ? 2.0f : 0.0f);
		if (!SkyWithin(a, dir, far))
			return tr.fraction < 1.0f;
		sky = true;
		// where it begins: most often as high as the last one
		float near = 0;
		const float guess = dir.z != 0 ? (s_skyZ - a.z) / dir.z : -1.0f;
		if (guess > 1.0f && guess + 1.0f < far)
		{
			if (SkyWithin(a, dir, guess + 1.0f))
				far = guess + 1.0f;
			else
				near = guess + 1.0f;
			if (near == 0 && !SkyWithin(a, dir, guess - 1.0f))
				near = guess - 1.0f;
		}
		while (far - near > 2.5f)
		{
			const float mid = (near + far) * 0.5f;
			(SkyWithin(a, dir, mid) ? far : near) = mid;
		}
		hit = a + dir * near;
		s_skyZ = a.z + dir.z * (near + far) * 0.5f;
		return true;
	}

	// The first face of the map on the way from `a`, up to this far, is the sky's.
	static bool SkyWithin(const V3& a, const V3& dir, float dist)
	{
		Vector s(a.x, a.y, a.z), e(a.x + dir.x * dist, a.y + dir.y * dist, a.z + dir.z * dist);
		const char* tex = gEngfuncs.pEventAPI->EV_TraceTexture(0, (float*)&s, (float*)&e);
		return tex != nullptr && strnicmp(tex, "sky", 3) == 0;
	}

	bool Water(const V3& p) override
	{
		Vector v(p.x, p.y, p.z);
		const int c = gEngfuncs.PM_PointContents((float*)&v, nullptr);
		return c <= CONTENTS_WATER && c >= CONTENTS_LAVA;
	}
};

// ---- the map: whether it has a sky to stand under ------------------------------------------------------------------------------------------------------

void DropFile()
{
	s_map.reset();
	if (s_file != nullptr)
		gEngfuncs.COM_FreeFile(s_file);
	s_file = nullptr;
}

void StepWalk()
{
	if (s_walk == WALK_DONE)
		return;
	if (s_walk == WALK_NOT)
	{
		const char* level = gEngfuncs.pfnGetLevelName();
		if (level == nullptr || level[0] == 0)
			return;
		int len = 0;
		s_file = gEngfuncs.COM_LoadFile((char*)level, 5, &len);
		s_map.reset(new wxsky::Map);
		if (s_file == nullptr || len <= 0 || !s_map->Load(s_file, (size_t)len))
		{
			DropFile(); // not a file this can read: taken as open
			s_walk = WALK_DONE;
			s_sky = true;
			s_share = 1.0f;
			return;
		}
		s_map->Begin(WALK_LIMIT);
		s_walk = WALK_ON;
		return;
	}
	if (!s_map->Step(WALK_SLICE))
		return;
	const wxsky::Result& r = s_map->Found();
	s_sky = r.AnySky();
	s_share = r.places > 0 ? r.Share() : 1.0f;
	s_walk = WALK_DONE;
	gEngfuncs.Con_DPrintf("weather: %d of %d places of this map are under the sky%s\n", r.open, r.places, s_sky ? "" : ", it has no weather");
	DropFile();
}

// The colours of the map's own sky, so that a night stays a night under the clouds and in the fog.
void ReadSky(const char* name)
{
	if (name == nullptr || name[0] == 0 || 0 == strncmp(s_skyName, name, sizeof(s_skyName) - 1))
		return;
	strncpy(s_skyName, name, sizeof(s_skyName) - 1);
	s_skyName[sizeof(s_skyName) - 1] = 0;
	float low[3] = {0, 0, 0}, high[3] = {0, 0, 0};
	int n = 0;
	for (const char* side : {"ft", "bk", "lf", "rt"})
	{
		char path[96];
		snprintf(path, sizeof(path), "gfx/env/%s%s.tga", s_skyName, side);
		int len = 0;
		byte* d = gEngfuncs.COM_LoadFile(path, 5, &len);
		if (d == nullptr)
			continue;
		float a[3], b[3];
		if (TgaBand(d, (size_t)len, 0.38f, 0.5f, a) && TgaBand(d, (size_t)len, 0.0f, 0.35f, b))
		{
			for (int k = 0; k < 3; k++)
			{
				low[k] += a[k];
				high[k] += b[k];
			}
			n++;
		}
		gEngfuncs.COM_FreeFile(d);
	}
	for (int k = 0; k < 3 && n > 0; k++)
	{
		s_horizon[k] = low[k] / n;
		s_high[k] = high[k] / n;
	}
}

// The fog's colour: the horizon's, greyer, or the one the map gives.
void FogColor(float c[3])
{
	const float l = Lum(s_horizon);
	for (int k = 0; k < 3; k++)
		c[k] = Lerp(s_horizon[k], l, 0.6f) * Lerp(1.0f, 0.85f, s_now.rain);
	RainFog(s_now.rain, s_now.acid, c); // a cool grey-blue in rain
	Tint(s_now, l, c);
}

// What drops, flakes and breath are lit with, 0 to 1: the sky's light, never quite black.
void AirColor(float c[3], float gain)
{
	const float l = Lum(s_horizon);
	for (int k = 0; k < 3; k++)
		c[k] = Clamp((Lerp(s_horizon[k], l, 0.7f) * gain + 22.0f) / 255.0f, 0.0f, 1.0f);
}

// The same for rain: a light grey-blue under a dark sky and a darker one under a bright sky, so the streaks show on both (RainTone); green as far as it is
// acid rain.
void RainColor(float c[3], float gain)
{
	AirColor(c, gain);
	float tone[3];
	RainTone(Lum(s_horizon), s_now.acid, tone);
	for (int k = 0; k < 3; k++)
		c[k] = Lerp(c[k], tone[k], RainMix(s_now.rain, s_now.acid));
}

// How bright the ground under the eye is, 0 to 255 (-1: not known), asked four times a second; snow that lies makes it paler. What falls is seen against it.
float s_groundLum = -1, s_groundNext = 0;

// The colour of rain and of a flake before what is behind them, `up` as in Behind (h9_weather_calc.h).
void RainColorBefore(float c[3], float gain, float up)
{
	AirColor(c, gain);
	float tone[3];
	const float behind = Behind(Lum(s_horizon), s_groundLum, up), mix = RainMixBehind(RainMix(s_now.rain, s_now.acid), behind, up);
	RainTone(behind, s_now.acid, tone);
	for (int k = 0; k < 3; k++)
		c[k] = Lerp(c[k], tone[k], mix);
}

void FlakeColorBefore(float c[3], float up)
{
	const float l = Lum(s_horizon), want = FlakeLum(Behind(l, s_groundLum, up));
	for (int k = 0; k < 3; k++)
		c[k] = Clamp((want + (s_horizon[k] - l) * 0.3f) / 255.0f, 0.0f, 1.0f);
}

float RainBright() { return s_cvRainBright != nullptr ? Clamp(s_cvRainBright->value, 0.5f, 1.5f) : 1.0f; }

// ---- the sounds ------------------------------------------------------------------------------------------------------------------------------------------

enum LoopId
{
	LOOP_RAIN,
	LOOP_HEAVY,
	LOOP_RAIN_IN,
	LOOP_WIND,
	LOOP_WIND_IN,
	LOOP_SAND,
	LOOP_SAND_IN,
	LOOP_N
};
const char* const LOOP_PATH[LOOP_N] = {"h9/weather/rain.wav", "h9/weather/rain_heavy.wav", "h9/weather/rain_inside.wav", "h9/weather/wind.wav", "h9/weather/wind_inside.wav",
	"h9/weather/sand.wav", "h9/weather/sand_inside.wav"};
struct
{
	float vol;  // as the engine last had it; 0: not playing
	int pitch;
	float when;
} s_loop[LOOP_N];

void SetLoop(int id, float vol, int pitch)
{
	auto& l = s_loop[id];
	vol = Clamp(vol, 0.0f, 1.0f);
	if (vol < 0.01f)
		vol = 0;
	if (vol == 0 && l.vol == 0)
		return;
	float at[3] = {s_eye.x, s_eye.y, s_eye.z};
	if (vol == 0)
		gEngfuncs.pEventAPI->EV_PlaySound(0, at, CHAN_STATIC, LOOP_PATH[id], 0, 0, SND_STOP_, 100);
	else if (fabsf(vol - l.vol) > 0.015f || pitch != l.pitch || s_time - l.when > 2.0f || l.vol == 0) // again every 2 seconds: a stopsound ends it
		gEngfuncs.pEventAPI->EV_PlaySound(0, at, CHAN_STATIC, LOOP_PATH[id], vol, 0, SND_CHANGE_VOL_ | SND_CHANGE_PITCH_, pitch);
	else
		return;
	l.vol = vol;
	l.pitch = pitch;
	l.when = s_time;
}

void StopSounds()
{
	for (int i = 0; i < LOOP_N; i++)
		SetLoop(i, 0, 100);
}

// The solid brush entities of this frame near the eye, for the traces; the columns under one that moved, came or went are found again.
void CollectBrushes()
{
	s_brushes.Begin(s_eye);
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me == nullptr)
		return;
	for (int i = 1; i < 32768; i++)
	{
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (e == nullptr)
			break;
		if (e->model == nullptr || e->model->type != mod_brush || e->curstate.solid != SOLID_BSP || e->curstate.messagenum != me->curstate.messagenum)
			continue;
		const Vector o = e->curstate.origin, g = e->curstate.angles;
		const Vector mn = e->model->mins, mx = e->model->maxs;
		V3 lo, hi;
		if (g[0] == 0 && g[1] == 0 && g[2] == 0)
		{
			lo = V3(o[0] + mn[0], o[1] + mn[1], o[2] + mn[2]);
			hi = V3(o[0] + mx[0], o[1] + mx[1], o[2] + mx[2]);
		}
		else
		{
			const float r = fmaxf(V3(mn[0], mn[1], mn[2]).Len(), V3(mx[0], mx[1], mx[2]).Len());
			lo = V3(o[0] - r, o[1] - r, o[2] - r);
			hi = V3(o[0] + r, o[1] + r, o[2] + r);
		}
		s_brushes.Note(i, lo, hi, V3(o[0], o[1], o[2]), V3(g[0], g[1], g[2]));
	}
	s_brushes.Moved(s_time, [](const V3& lo, const V3& hi) {
		s_field.Again(lo, hi);
		s_far.Again(lo, hi);
	});
}

// Five times a second: how near the open air is. Out in the rain, 1; a line of sight to it, less with the distance; else what comes through roof and walls.
void Listen(EngineTracer& tr)
{
	if (s_time >= s_nextEar || s_nextEar > s_time + 1.0f)
	{
		s_nextEar = s_time + 0.2f;
		Field::Near n[24];
		const int got = s_field.Nearest(s_eye, n, 24);
		s_exposedTo = s_field.Falls(s_eye) ? 1.0f : 0.0f;
		s_throughTo = 0;
		for (int i = 0; i < got; i++)
			s_throughTo = fmaxf(s_throughTo, (1.0f - Smooth(64, 800, n[i].dist)) * (1.0f - Smooth(160, 700, n[i].under)));
		for (int i = 0; i < got && s_exposedTo < 1.0f; i += 6) // four looks, spread over the nearest ones
		{
			const float near = 0.85f * (1.0f - Smooth(0, 900, n[i].dist + n[i].under));
			if (near <= s_exposedTo)
				continue;
			pmtrace_t t;
			tr.Line(s_eye, n[i].at, t);
			if (t.fraction >= 0.98f && !t.startsolid)
				s_exposedTo = near;
		}
	}
	const float k = Clamp(s_dt * 3.0f, 0.0f, 1.0f);
	s_exposed += (s_exposedTo - s_exposed) * k;
	s_through += (s_throughTo - s_through) * k;
}

void SandSounds(float vol, float out, float in, int pitch); // h9_weather_sand.inl

double s_flashAt = -100, s_thunderDone = -1, s_flashDone = -1;

void Sounds()
{
	const float vol = s_cvVolume != nullptr ? Clamp(s_cvVolume->value, 0.0f, 1.0f) : 1.0f;
	const int pitch = (int)Clamp(25.0f + 75.0f * H9ImplantFx_SoundSlow(0), 10.0f, 100.0f); // the world's: lower under the Sandevistan (h9_implantfx.cpp)
	const float water = s_wet ? 0.25f : 1.0f;
	const float out = s_exposed * water, in = fmaxf(0.0f, s_through * (1.0f - s_exposed)) * water;
	const bool rainHeard = (s_msg.flags & F_MAPSOUND) == 0;
	const float rain = rainHeard ? s_now.rain : 0.0f;
	const float heavy = Smooth(0.45f, 0.95f, rain);
	const float light = RainLight(rain);
	const float start = Smooth(0.0f, 0.08f, rain); // the first drops come in softly
	SetLoop(LOOP_RAIN, vol * out * light * start * (1.0f - 0.5f * heavy), pitch);
	SetLoop(LOOP_HEAVY, vol * out * heavy * RainHeavyGain(rain), pitch);
	SetLoop(LOOP_RAIN_IN, vol * in * start * (light + 0.25f * heavy) * 0.8f, pitch);
	const float speed = sqrtf(s_now.windX * s_now.windX + s_now.windY * s_now.windY);
	const float gust = 0.75f + 0.25f * sinf(s_time * 0.31f) * sinf(s_time * 0.127f + 1.0f);
	const float wind = Smooth(70, 300, speed) * 0.55f * gust;
	SetLoop(LOOP_WIND, vol * out * wind, pitch);
	SetLoop(LOOP_WIND_IN, vol * in * wind * 0.7f, pitch);
	SandSounds(vol, out, in, pitch);

	double flash;
	float delay, loud;
	int which;
	if (s_now.thunder < 0.5f)
		return;
	for (double back : {0.0, 24.0}) // the thunder of the last stretch may come in this one
	{
		if (!Thunder(s_msg.seed, (double)s_time - back, flash, delay, loud, which))
			continue;
		if (s_time >= flash && s_time < flash + 1.0 && flash > s_flashDone)
		{
			s_flashDone = flash;
			s_flashAt = flash;
		}
		if (s_time >= flash + delay && s_time < flash + delay + 1.0 && flash > s_thunderDone)
		{
			s_thunderDone = flash;
			char name[40];
			snprintf(name, sizeof(name), "h9/weather/thunder%d.wav", which);
			float at[3] = {s_eye.x, s_eye.y, s_eye.z};
			const float v = vol * loud * fmaxf(s_exposed, 0.55f * s_through) * water;
			if (v > 0.02f)
				gEngfuncs.pEventAPI->EV_PlaySound(0, at, CHAN_STATIC, name, v, 0, 0, pitch);
		}
	}
}

// The light of far lightning in the clouds, 0 to 1: a soft swell and a weaker second one, no hard flicker.
float Flash()
{
	const float t = (float)((double)s_time - s_flashAt);
	if (t < 0 || t > 1.6f)
		return 0;
	const float a = Smooth(0, 0.12f, t) * (1.0f - Smooth(0.12f, 0.6f, t)), b = Smooth(0.5f, 0.7f, t) * (1.0f - Smooth(0.7f, 1.5f, t));
	return fmaxf(a, 0.5f * b);
}

// ---- splashes and breath ------------------------------------------------------------------------------------------------------------------------------------

struct Splash
{
	V3 pos;
	float born = -10;
	bool ring = false;
	float size = 1;
	bool drop = false; // a droplet a foot threw out of a puddle: from pos at vel, falling back
	V3 vel;
};
Splash s_splash[MAX_SPLASHES];
int s_splashNext = 0;
const float SPLASH_FALL = 800.0f; // units a second each second, the droplets' gravity
float s_splashDue = 0;

void BearSplashes(EngineTracer& tr)
{
	const int level = Level();
	if (level <= 0 || s_now.rain <= 0.02f || OthersFall())
		return;
	s_splashDue = fminf(s_splashDue + s_dt * g_flClientSlow * RainSplashRate(s_now.rain, level), (float)SPLASH_BIRTHS);
	for (; s_splashDue >= 1.0f; s_splashDue -= 1.0f)
	{
		const float ahead = Rnd(20.0f - RainSplashBack(s_now.rain), 420), side = Rnd(-0.8f, 0.8f) * fabsf(ahead); // in a storm some behind him too
		const float len = sqrtf(s_fwd.x * s_fwd.x + s_fwd.y * s_fwd.y) + 0.001f;
		const float fx = s_fwd.x / len, fy = s_fwd.y / len;
		const float x = s_eye.x + fx * ahead - fy * side, y = s_eye.y + fy * ahead + fx * side;
		const Cell* c = s_field.At(x, y);
		if (c == nullptr || !c->open || fabsf(c->floor - s_eye.z) > 500.0f)
			continue;
		if (c->water)
		{
			Splash& s = s_splash[s_splashNext++ % MAX_SPLASHES];
			s = Splash();
			s.pos = V3(x, y, c->floor + 0.5f);
			s.born = s_time;
			s.ring = true;
			s.size = 1;
			continue;
		}
		const V3 from(x, y, fminf(c->floor + 96.0f, c->top - 1.0f));
		if (!s_field.Shows(from))
			continue;
		pmtrace_t t;
		tr.Line(from, V3(x, y, c->floor - 96.0f), t);
		if (t.startsolid || t.fraction >= 1.0f || t.plane.normal[2] < 0.6f)
			continue;
		Splash& s = s_splash[s_splashNext++ % MAX_SPLASHES];
		s = Splash();
		s.pos = V3(t.endpos[0], t.endpos[1], t.endpos[2] + 0.5f);
		s.born = s_time;
		s.ring = false;
		s.size = 1;
	}
}

struct Puff
{
	V3 pos, vel;
	float born = -10, life = 0, size = 0, alpha = 0;
	int frame = 0;
};
Puff s_puff[MAX_PUFFS];
int s_puffNext = 0;

struct Person
{
	int index = 0;
	float seen = -10, next = 0, until = 0, puffAt = 0;
	V3 last;
	float speed = 0;
};
Person s_people[MAX_PEOPLE]; // 0 is this player's own breath in first person

struct Skeleton
{
	const void* header;
	int head; // -1: no human's
};
Skeleton s_skeleton[64];
int s_skeletons = 0;

float BreathNow()
{
	if (!s_have || !s_sky || (s_msg.flags & F_BREATH) == 0 || s_cvBreath == nullptr || s_cvBreath->value < 0.5f)
		return 0;
	return BreathAt(s_now.temp);
}

// One person, once a frame: breathes out for half a second, then waits for the next breath.
void Breathe(Person& p, const V3& mouth, const V3& out, float show, bool own)
{
	const float gone = s_time - p.seen;
	if (gone > 1.0f || gone < 0)
	{
		p.next = s_time + Rnd(0.2f, 2.5f);
		p.until = 0;
		p.speed = 0;
	}
	else if (gone > 0.001f)
	{
		const V3 d = mouth - p.last;
		p.speed = Lerp(p.speed, fminf(d.Len() / gone, 400.0f), 0.1f);
	}
	const V3 vel = gone > 0.001f && gone <= 1.0f ? (mouth - p.last) * (1.0f / gone) : V3();
	p.last = mouth;
	p.seen = s_time;
	if (s_time >= p.next || p.next > s_time + 10.0f)
	{
		p.until = s_time + 0.45f;
		p.puffAt = s_time;
		p.next = s_time + BreathEvery(p.speed) * Rnd(0.85f, 1.15f);
	}
	if (s_time > p.until || s_time < p.puffAt || !s_field.Falls(mouth))
		return;
	p.puffAt = s_time + 0.09f;
	Puff& f = s_puff[s_puffNext++ % MAX_PUFFS];
	f.pos = mouth;
	const float carry = vel.Len() < 500.0f ? 0.7f : 0.0f; // the breath of a runner goes with him a little; not over a teleport
	f.vel = out * Rnd(16, 26) + vel * carry + V3(Rnd(-3, 3), Rnd(-3, 3), Rnd(1, 5));
	f.born = s_time;
	f.life = Rnd(0.9f, 1.5f);
	f.size = Rnd(1.6f, 2.4f);
	f.alpha = show * (own ? 0.16f : 0.30f);
	f.frame = gEngfuncs.pfnRandomLong(0, 2);
}

// This player's own in first person, from the view.
void OwnBreath()
{
	const float show = BreathNow();
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (show <= 0 || me == nullptr || s_wet || g_iUser1 != 0 || gHUD.m_Health.m_iHealth <= 0 || CL_IsThirdPerson() != 0 || EV_ShooterIsMech(me->index))
		return;
	Breathe(s_people[0], s_eye + s_fwd * 13.0f - s_up * 7.0f, s_fwd, show, true);
}

void UpdatePuffs()
{
	for (Puff& f : s_puff)
	{
		if (s_time - f.born > f.life || s_time < f.born)
			continue;
		const float dt = s_dt * g_flClientSlow, drag = expf(-2.2f * dt);
		f.vel = f.vel * drag + V3(s_now.windX, s_now.windY, 14) * (0.25f * (1.0f - drag));
		f.pos = f.pos + f.vel * dt;
	}
}

// `start`: only where a word begins, so that "die" is not in "soldier".
bool HasWord(const char* name, const char* word, bool start)
{
	const size_t n = strlen(word);
	for (const char* p = name; *p; p++)
		if (0 == strnicmp(p, word, n) && (!start || p == name || !isalpha((unsigned char)p[-1])))
			return true;
	return false;
}

int FindHead(const studiohdr_t* h)
{
	for (int i = 0; i < s_skeletons; i++)
		if (s_skeleton[i].header == h)
			return s_skeleton[i].head;
	if (s_skeletons >= 64)
		s_skeletons = 0;
	Skeleton& s = s_skeleton[s_skeletons++];
	s.header = h;
	s.head = -1;
	for (const char* word : {"mech", "droid", "robot", "turret", "zombie", "skel", "ghost"})
		if (HasWord(h->name, word, false))
			return -1;
	int head = -1, hands = 0;
	const mstudiobone_t* b = (const mstudiobone_t*)((const byte*)h + h->boneindex);
	for (int i = 0; i < h->numbones; i++)
	{
		if (0 == stricmp(b[i].name, "Bip01 Head"))
			head = i;
		else if (0 == stricmp(b[i].name, "Bip01 L Hand") || 0 == stricmp(b[i].name, "Bip01 R Hand"))
			hands++;
	}
	s.head = hands == 2 ? head : -1;
	return s.head;
}

// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------------------

float EdgeFade(const V3& p, float half)
{
	const float d = fmaxf(fabsf(p.x - s_eye.x), fabsf(p.y - s_eye.y));
	return 1.0f - Smooth(half * 0.7f, half, d);
}

void DrawRain(int level)
{
	const bool match = (s_msg.flags & F_MATCH) != 0;
	const int n = Count(MAX_RAIN, RainShare(s_now.rain, match), s_now.rain > 0.01f ? level : 0);
	if (n <= 0 || !Bind(SPR_STREAK, 0))
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	const float amount = Smooth(0, 0.15f, s_now.rain) * RainAlpha(s_now.rain, match, RainBright()), len = RainLength(s_now.rain, match), bright = RainBright();
	tri->Begin(TRI_QUADS);
	for (int i = 0; i < n; i++)
	{
		const Drop d = DropAt(RAIN, s_msg.seed, (uint32_t)i, s_rainT, s_windX, s_windY, s_eye);
		const V3 to = d.pos - s_eye;
		if (to.Dot(s_fwd) < 8.0f || !s_field.Shows(d.pos))
			continue;
		const V3 half = V3(s_now.windX, s_now.windY, -d.speed) * (len * 0.5f);
		V3 side(half.y * to.z - half.z * to.y, half.z * to.x - half.x * to.z, half.x * to.y - half.y * to.x);
		const float sl = side.Len();
		if (sl < 0.001f)
			continue;
		const float dist = to.Len();
		const float up = to.z / fmaxf(dist, 1.0f), behind = Behind(Lum(s_horizon), s_groundLum, up);
		side = side * (RainWidth(dist, s_now.rain, match, bright) * RainWidthBehind(behind, up) / sl);
		RainColorBefore(col, 1.05f, up);
		Color(col, RainAlphaBehind(amount, behind, up) * EdgeFade(d.pos, RAIN.half) * Smooth(10, 70, dist));
		Quad(d.pos, side, half * -1.0f);
	}
	tri->End();
}

void DrawFlakes(int level)
{
	const float most = (s_msg.flags & F_MATCH) ? MATCH_SNOW : 1.0f;
	const int n = Count(MAX_FLAKES, (0.1f + 0.9f * s_now.snow) * most, s_now.snow > 0.01f ? level : 0);
	if (n <= 0)
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	const float amount = Smooth(0, 0.12f, s_now.snow);
	for (int f = 0; f < 4; f++)
	{
		if (!Bind(SPR_FLAKE, f))
			return;
		tri->Begin(TRI_QUADS);
		for (int i = f; i < n; i += 4)
		{
			const Drop d = DropAt(FLAKES, s_msg.seed, (uint32_t)i, s_snowT, s_windX, s_windY, s_eye);
			const V3 to = d.pos - s_eye;
			if (to.Dot(s_fwd) < 6.0f || !s_field.Shows(d.pos))
				continue;
			const float dist = to.Len(), size = 0.55f + 0.75f * (float)(d.rnd & 255) / 255.0f + 0.0015f * dist; // a far flake is no thinner than a pixel or two
			FlakeColorBefore(col, to.z / fmaxf(dist, 1.0f));
			Color(col, 0.85f * amount * EdgeFade(d.pos, FLAKES.half) * Smooth(8, 50, dist));
			Quad(d.pos, s_right * size, s_up * size);
		}
		tri->End();
	}
}

// An upright picture from `from` to `to` of its width (-1 to 1) and `high` up and down, cut off at the heights `lo` and `hi`.
void Strip(const V3& c, const V3& side, float from, float to, float high, float lo, float hi)
{
	lo = fmaxf(lo, c.z - high);
	hi = fminf(hi, c.z + high);
	if (hi - lo < 4.0f)
		return;
	const V3 l = c + side * from, r = c + side * to;
	const float s0 = from * 0.5f + 0.5f, s1 = to * 0.5f + 0.5f, t0 = (c.z + high - hi) / (2.0f * high), t1 = (c.z + high - lo) / (2.0f * high);
	Vtx(V3(l.x, l.y, hi), s0, t0);
	Vtx(V3(r.x, r.y, hi), s1, t0);
	Vtx(V3(r.x, r.y, lo), s1, t1);
	Vtx(V3(l.x, l.y, lo), s0, t1);
}

// Beyond the single drops: upright pictures of many.
void DrawFar(int spr, const Fall& fall, double t, float amount, float alpha, int level)
{
	const int n = Count(MAX_SHEETS, amount, amount > 0.05f ? level : 0);
	if (n <= 0)
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	if (spr == SPR_RAIN)
		RainColor(col, 1.1f);
	else
		AirColor(col, 1.1f);
	for (int f = 0; f < 3; f++)
	{
		if (!Bind(spr, f))
			return;
		tri->Begin(TRI_QUADS);
		for (int i = f; i < n; i += 3)
		{
			const Drop d = DropAt(fall, s_msg.seed ^ 0x3c, (uint32_t)i, t, s_windX, s_windY, s_eye);
			const V3 to = d.pos - s_eye;
			const float dist = sqrtf(to.x * to.x + to.y * to.y);
			if (dist < 260.0f || to.Dot(s_fwd) < 0)
				continue;
			Color(col, alpha * EdgeFade(d.pos, fall.half) * Smooth(260, 450, dist));
			// in strips, each only where the rain is in the air: a whole one would reach through a wall or a roof beside it
			const V3 side(-to.y / dist * 70.0f, to.x / dist * 70.0f, 0);
			float lo[5], hi[5];
			bool open[5];
			for (int k = 0; k < 5; k++)
				open[k] = s_field.Span(d.pos.x + side.x * (k * 0.5f - 1.0f), d.pos.y + side.y * (k * 0.5f - 1.0f), lo[k], hi[k]);
			for (int k = 0; k < 4; k++)
				if (open[k] && open[k + 1])
					Strip(d.pos, side, k * 0.5f - 1.0f, k * 0.5f - 0.5f, 90.0f, fmaxf(lo[k], lo[k + 1]), fminf(hi[k], hi[k + 1]));
		}
		tri->End();
	}
}

// Further still, as it is seen over a square or through a window: two tall pictures in each square of s_far, falling past the height of the eye.
void DrawFurthest(int spr, double fallen, float amount, float alpha, int level)
{
	if (level <= 0 || amount <= 0.05f)
		return;
	const float HIGH = 210.0f, BELOW = 900.0f, ROOM = 2100.0f;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	if (spr == SPR_RAIN)
		RainColor(col, 1.1f);
	else
		AirColor(col, 1.1f);
	for (int f = 0; f < 3; f++)
	{
		if (!Bind(spr, f))
			return;
		tri->Begin(TRI_QUADS);
		for (int i = f; i < FarField::N * FarField::N; i += level == 1 ? 9 : 3)
		{
			V3 at;
			float lo, hi;
			if (!s_far.Place(i, s_eye, s_field, at, lo, hi))
				continue;
			const float x = at.x - s_eye.x, y = at.y - s_eye.y, dist = sqrtf(x * x + y * y);
			if (dist < 620.0f || x * s_fwd.x + y * s_fwd.y < 0)
				continue;
			const float a = alpha * Smooth(0.05f, 0.5f, amount) * Smooth(620, 900, dist) * (1.0f - Smooth(2200, 2950, dist));
			if (a < 0.004f)
				continue;
			Color(col, a);
			const V3 side(-y / dist * FAR_WIDE, x / dist * FAR_WIDE, 0);
			const uint32_t h = Hash(0x2fu, (uint32_t)(int)at.x, (uint32_t)(int)at.y);
			for (int k = 0; k < 2; k++)
			{
				const double z = (h & 1023) / 1023.0 * ROOM + k * ROOM * 0.5 - fallen * (0.9 + 0.2 * ((h >> 10) & 255) / 255.0);
				const double from = (double)s_eye.z - BELOW;
				at.z = (float)(z - ROOM * floor((z - from) / ROOM));
				Strip(at, side, -1.0f, 1.0f, HIGH, lo, hi);
			}
		}
		tri->End();
	}
}

void DrawSplashes()
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	RainColor(col, 1.1f);
	for (int kind = 0; kind < 2; kind++)
		for (int f = 0; f < 4; f++)
		{
			const float life = kind ? 0.6f : 0.22f;
			bool begun = false;
			for (const Splash& s : s_splash)
			{
				const float t = (s_time - s.born) / life;
				if (s.drop || s.ring != (kind == 1) || t < 0 || t >= 1.0f || (int)(t * 4.0f) != f)
					continue;
				if (!begun)
				{
					if (!Bind(kind ? SPR_RING : SPR_SPLASH, f))
						return;
					tri->Begin(TRI_QUADS);
					begun = true;
				}
				if (kind)
				{
					const float r = (2.0f + 7.0f * t) * s.size;
					Color(col, (0.4f + RainSplashAlpha(s_now.rain)) * (1.0f - t));
					Quad(s.pos, V3(r, 0, 0), V3(0, r, 0));
				}
				else
				{
					Color(col, (0.5f + RainSplashAlpha(s_now.rain)) * (1.0f - 0.6f * t));
					Quad(s.pos + V3(0, 0, 2.2f * s.size), s_right * (2.6f * s.size), V3(0, 0, 2.2f * s.size));
				}
			}
			if (begun)
				tri->End();
		}
	// the droplets a foot threw: up and out, and back down to where they came from
	bool begun = false;
	for (const Splash& s : s_splash)
	{
		const float t = s_time - s.born, up = s.vel.z;
		if (!s.drop || t < 0 || t > 2.0f * up / SPLASH_FALL || t > 0.8f)
			continue;
		if (!begun)
		{
			if (!Bind(SPR_SPLASH, 0))
				return;
			tri->Begin(TRI_QUADS);
			begun = true;
		}
		const V3 p = s.pos + V3(s.vel.x * t, s.vel.y * t, up * t - 0.5f * SPLASH_FALL * t * t);
		Color(col, 0.55f);
		Quad(p, s_right * (0.45f * s.size), s_up * (0.6f * s.size));
	}
	if (begun)
		tri->End();
}

void DrawPuffs()
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	AirColor(col, 1.25f);
	for (int f = 0; f < 3; f++)
	{
		bool begun = false;
		for (const Puff& p : s_puff)
		{
			const float t = p.life > 0 ? (s_time - p.born) / p.life : 1.0f;
			if (p.frame != f || t < 0 || t >= 1.0f)
				continue;
			if (!begun)
			{
				if (!Bind(SPR_BREATH, f))
					return;
				tri->Begin(TRI_QUADS);
				begun = true;
			}
			const float size = p.size * (1.0f + 3.6f * sqrtf(t));
			Color(col, p.alpha * Smooth(0, 0.1f, t) * (1.0f - t) * (1.0f - t));
			Quad(p.pos, s_right * size, s_up * size);
		}
		if (begun)
			tri->End();
	}
}

#include "h9_weather_ground.inl"
#include "h9_weather_blast.inl"
#include "h9_weather_sand.inl"
#include "h9_weather_body.inl"
#include "h9_weather_glass.inl"

// Nothing to draw: no weather, the character screen, or a spectator's map from above (g_iUser1 5 and 6).
// Strategy's commander looks down from the sky: nothing of the weather between him and the ground; what lies on it stays
bool FromAbove() { return H9Strategy_TopDown(); }

bool Hidden() { return !s_have || !s_sky || MSCharSel_IsUp() || g_iUser1 >= 5; }

#include "h9_weather_screen.inl"

void SetFog(int how)
{
	if (!s_fog.on)
		return;
	if (how == 0)
		gEngfuncs.pTriAPI->Fog(s_fog.color, 0, 1, 0); // off for a moment; with no end the engine would take the frame as one without fog
	else
		gEngfuncs.pTriAPI->Fog(s_fog.color, s_fog.start, s_fog.end, how);
}

void Forget()
{
	s_have = false;
	s_msg = Message();
	s_mapHere = false;
	s_from = s_now = State();
	s_since = 0;
	s_time = -1;
	s_dt = 0;
	DropFile();
	s_walk = WALK_NOT;
	s_sky = false;
	s_share = 0;
	s_field.Clear();
	s_far.Clear();
	s_brushes.Clear();
	s_fogOpen = -1;
	s_exposed = s_through = s_exposedTo = s_throughTo = s_nextEar = 0;
	s_skyName[0] = 0;
	s_level[0] = 0;
	s_fog.on = false;
	s_flashAt = -100;
	s_tintAt = -100;
	s_flashDone = s_thunderDone = -1;
	for (Splash& s : s_splash)
		s = Splash();
	for (Puff& p : s_puff)
		p = Puff();
	for (Person& p : s_people)
		p = Person();
	s_skeletons = 0;
	ForgetGround();
	ForgetBodies();
	ForgetGlass();
	ForgetSand();
	ForgetScreen();
	memset(s_spr, 0, sizeof(s_spr));
	memset(s_loop, 0, sizeof(s_loop));
}

// The weather turns: a line in the event log, and a short flash of the screen as something begins to fall. Not in the match modes, nor where no sky is.
void Tell(const Message& was, const Message& is)
{
	const int how = s_cvNotice != nullptr ? (int)s_cvNotice->value : 0;
	if (how <= 0 || !s_sky || ((was.flags | is.flags) & (F_OFF | F_MATCH)) != 0 || MSCharSel_IsUp())
		return;
	const char* acid = AcidNotice(was.flags, is.flags);
	const char* text = acid != nullptr ? acid : Notice(was.kind, is.kind);
	if (text == nullptr)
		return;
	MSEventLog_Line(text);
	const bool acidBegins = acid != nullptr && (is.flags & F_ACID) != 0;
	if (how == 1 && (Flashes(was.kind, is.kind) || acidBegins))
	{
		s_tintAt = gEngfuncs.GetClientTime();
		s_tintHow = (is.flags & F_ACID) != 0 ? 2 : is.kind == SANDSTORM ? 1 : 0;
	}
}

// H9Blast: coord x, y, z of the ground under the muzzle, byte the gun's heading (x 360 / 256), byte the strength (hundredths)
int MsgFunc_H9Blast(const char* name, int size, void* buf)
{
	BEGIN_READ(buf, size);
	V3 at;
	at.x = READ_COORD(), at.y = READ_COORD(), at.z = READ_COORD();
	const int yaw = READ_BYTE(), strength = READ_BYTE();
	h9far4k::Fix(&at.x, buf, size, 8);
	if (READ_OK() && strength > 0)
		GroundBlast(at, yaw * 6.2831853f / 256.0f, strength / 100.0f);
	return 1;
}

int MsgFunc_H9Weather(const char* name, int size, void* buf)
{
	if (size < MSG_BYTES)
		return 1;
	const Message m = Decode((const unsigned char*)buf, size);
	if ((m.flags & F_OFF) && !s_have)
		return 1;
	if (s_have && m.seconds > 0)
		Tell(s_msg, m);
	s_from = s_now;
	if (!s_have)
		s_from = m.to;
	s_have = true;
	s_msg = m;
	s_mapHere = MapFallsHere(m.flags, s_mapHere); // the frame asks at the eye
	if (m.flags & F_OFF)
		s_msg.seconds = 5.0f;
	s_since = gEngfuncs.GetClientTime();
	return 1;
}

} // namespace

// ---- from the rest of the client ----------------------------------------------------------------------------------------------------------------------------

void H9Weather_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_weather", "2", FCVAR_ARCHIVE);
	s_cvVolume = CVAR_CREATE("cl_h9_weather_volume", "0.8", FCVAR_ARCHIVE);
	s_cvRainBright = CVAR_CREATE("cl_h9_weather_rain", "1", FCVAR_ARCHIVE);
	s_cvBreath = CVAR_CREATE("cl_h9_breath", "1", FCVAR_ARCHIVE);
	s_cvPrints = CVAR_CREATE("cl_h9_footprints", "1", FCVAR_ARCHIVE);
	s_cvSplash = CVAR_CREATE("cl_h9_splashes", "1", FCVAR_ARCHIVE);
	s_cvPrintDebug = CVAR_CREATE("cl_h9_footprints_debug", "0", 0); // 1: why steps leave no print, every 2 seconds; 2: every step (h9_weather_ground.inl)
	s_cvNotice = CVAR_CREATE("cl_h9_weather_notice", "1", FCVAR_ARCHIVE);
	s_cvScreen = CVAR_CREATE("cl_h9_weather_screen", "1", FCVAR_ARCHIVE);
	CVAR_CREATE("_h9wx", "1", 0); // the server sends H9Weather only to a game that says it knows it
	gEngfuncs.pfnHookUserMsg("H9Weather", MsgFunc_H9Weather);
	gEngfuncs.pfnHookUserMsg("H9Blast", MsgFunc_H9Blast);
	Forget();
}

void H9Weather_VidInit()
{
	H9ScreenCopy_Reset();
	FindGround();
	ForgetSoles();
	FindBodies();
	// the window has another size: the same map goes on, only what the engine gave is given anew
	const char* level = gEngfuncs.pfnGetLevelName();
	const float now = gEngfuncs.GetClientTime();
	if (s_have && s_time > 0 && now >= s_time && now < s_time + 15.0f && level != nullptr && s_level[0] != 0 && 0 == strcmp(level, s_level))
	{
		s_skeletons = 0;
		memset(s_spr, 0, sizeof(s_spr));
		memset(s_loop, 0, sizeof(s_loop));
	}
	else
		Forget();
	s_cvRace = gEngfuncs.pfnGetCvarPointer("cl_h9_raceweather");
}

void H9Weather_View(struct ref_params_s* pparams)
{
	if (!s_have || pparams->onlyClientDraw != 0)
		return;
	const float now = gEngfuncs.GetClientTime();
	if (s_time > now + 0.5f) // a demo gone back
	{
		s_time = now;
		s_since = fminf(s_since, now);
		s_flashDone = s_thunderDone = -1;
	}
	s_dt = s_time < 0 ? 0.0f : Clamp(now - s_time, 0.0f, 0.1f);
	s_time = now;
	if (s_level[0] == 0 && gEngfuncs.pfnGetLevelName() != nullptr)
	{
		strncpy(s_level, gEngfuncs.pfnGetLevelName(), sizeof(s_level) - 1);
		s_level[sizeof(s_level) - 1] = 0;
	}

	s_eye = V3(pparams->vieworg[0], pparams->vieworg[1], pparams->vieworg[2]);
	s_mapHere = MapFallsHere(s_msg.flags, (s_msg.flags & (F_MAPFALLS | F_MAPNEAR)) == (F_MAPFALLS | F_MAPNEAR) && TSEmitter_FallsHere(&s_eye.x, MAP_RAIN_RANGE));
	Vector f, r, u;
	AngleVectors(pparams->viewangles, f, r, u);
	s_fwd = V3(f.x, f.y, f.z);
	s_right = V3(r.x, r.y, r.z);
	s_up = V3(u.x, u.y, u.z);
	if (pparams->movevars != nullptr)
	{
		s_zmax = pparams->movevars->zmax > 0 ? pparams->movevars->zmax : 4096.0f;
		ReadSky(pparams->movevars->skyName);
	}

	const float t = s_msg.seconds > 0 ? (s_time - s_since) / s_msg.seconds : 1.0f;
	s_now = Blend(s_from, s_msg.to, t);
	if ((s_msg.flags & F_OFF) && t >= 1.0f)
	{
		StopSounds();
		ForgetGround();
		ForgetBodies();
		ForgetGlass();
		s_have = false;
		return;
	}
	StepWalk();
	if (!s_sky)
		return;

	const float dt = s_dt * g_flClientSlow;
	s_rainT += dt;
	s_snowT += dt * (1.0f + 1.2f * s_now.snow);
	s_windX += s_now.windX * dt;
	s_windY += s_now.windY * dt;

	CollectBrushes();
	{
		EngineTracer tr;
		s_wet = tr.Water(s_eye);
		const bool falls = (s_now.rain > 0.01f || s_now.snow > 0.01f || s_now.sand > 0.01f) && !OthersFall();
		s_field.Update(s_eye, s_time, falls ? COLUMNS : COLUMNS_IDLE, tr);
		if (falls && (s_now.rain > 0.01f || s_now.snow > 0.01f))
			s_far.Update(s_eye, s_time, FAR_SQUARES, s_field, tr);
		Listen(tr);
		if (falls && (s_time >= s_groundNext || s_groundNext > s_time + 1.0f))
		{
			s_groundNext = s_time + 0.25f;
			const float at[3] = {s_eye.x, s_eye.y, s_eye.z};
			float l = -1;
			if (!H9VehDust_GroundLum(at, l))
				s_groundLum = -1;
			else
			{
				l = Lerp(l, fmaxf(l, 2.2f * Lum(s_horizon)), 0.7f * Clamp(s_lieSnow, 0.0f, 1.0f));
				s_groundLum = s_groundLum < 0 ? l : Lerp(s_groundLum, l, 0.4f);
			}
		}
		s_fogOpen = s_fogOpen < 0 ? FogOpen(s_exposedTo) : Toward(s_fogOpen, FogOpen(s_exposed), s_dt, FOG_SECONDS);
		BearSplashes(tr);
		SandFrame(dt, tr);
	}
	{
		EngineTracer feet(false); // the feet of everybody in view: no player's box in the way of the line down to the ground
		GroundFrame(pparams, feet);
	}
	EngineTracer tr;
	BodiesFrame(pparams, tr);
	GlassFrame(tr);
	Sounds();
	UpdatePuffs();
	OwnBreath();
}

// H9 (client.dll item 340): the colour of a fog the view distance brings where the map has none: the sky's horizon, greyer, as the
// weather's own fog takes it (FogColor) without the weather's tint
void H9Weather_SkyFogColor(const char* skyName, float color[3])
{
	ReadSky(skyName);
	const float l = Lum(s_horizon);
	for (int k = 0; k < 3; k++)
		color[k] = Lerp(s_horizon[k], l, 0.6f);
}

// H9 (client.dll item 340): the fog as TS_ApplyFog gave it at last, after the view distance, for SetFog's "on again"
void H9Weather_FogGiven(const float color[3], float start, float end, int how)
{
	if (!s_fog.on)
		return;
	for (int k = 0; k < 3; k++)
		s_fog.color[k] = color[k];
	s_fog.start = start;
	s_fog.end = end;
	s_fog.how = how;
}

void H9Weather_NoFog() { s_fog.on = false; }

float H9Weather_FogBefore(float dist)
{
	if (!s_fog.on || s_fog.end <= s_fog.start)
		return 0.0f;
	const float f = (dist - s_fog.start) / (s_fog.end - s_fog.start);
	return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}

int H9Weather_Fog(bool on, float color[3], float& start, float& end)
{
	s_fog.on = false;
	FogLine own, both;
	if (on)
	{
		own.start = start;
		own.end = end;
		for (int k = 0; k < 3; k++)
			own.color[k] = color[k];
	}
	both = own;
	if (s_have && s_sky && !s_wet)
	{
		float c[3];
		FogColor(c);
		// a light haze at most indoors, under a roof or a closed door: the fog comes in as the doors open or a step goes out (FogOpen)
		both = Both(own, WeatherFog(s_now.fog * FogShare(s_share) * (s_fogOpen < 0 ? FogOpen(s_exposed) : s_fogOpen), (s_msg.flags & F_MATCH) != 0, c, s_now.sand,
			(s_msg.flags & F_STORMY) != 0));
	}
	if (!both.On())
		return on ? 1 : 0;
	start = both.start;
	end = both.end;
	for (int k = 0; k < 3; k++)
		s_fog.color[k] = color[k] = both.color[k];
	s_fog.on = true;
	s_fog.start = start;
	s_fog.end = end;
	s_fog.how = on ? 1 : 2;
	return s_fog.how;
}

void H9Weather_DrawHud()
{
	if (FromAbove())
		return;
	DrawScreen(); // what has landed on the screen
	const float now = gEngfuncs.GetClientTime();
	if (s_tintAt < 0 || Hidden() || gEngfuncs.pfnFillRGBABlend == nullptr)
		return;
	const int a = (int)(72.0f * FlashAt(now - s_tintAt));
	if (a <= 0)
		return;
	if (s_tintHow == 1)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 200, 150, 80, a);
	else if (s_tintHow == 2)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 110, 220, 70, a);
	else
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 60, 110, 255, a);
}

void H9Weather_DrawClouds()
{
	if (Hidden() || FromAbove())
		return;
	const bool match = (s_msg.flags & F_MATCH) != 0;
	const float haze = Clamp(s_now.fog * FogShare(s_share), 0.0f, 1.0f) * (match ? 0.4f : 0.9f);
	if (s_now.cover < 0.02f && haze < 0.02f)
		return;
	if (!Bind(SPR_WHITE, 0))
		return;

	// the renderer blends the colours between the corners (gl_rmain.c, before HUD_DrawNormalTriangles)
	const int ROWS = 18, COLS = 96;
	static const float EL[ROWS] = {-30, -8, 1, 3.5f, 6, 9, 13, 17, 22, 27, 33, 40, 47, 56, 66, 74, 82, 90};
	struct P
	{
		V3 p;
		float c[3], a;
	};
	static P g[ROWS][COLS + 1];
	float low[3], high[3];
	FogColor(low);
	const float l = Lum(s_high), dark = Lerp(1.0f, 0.62f, fmaxf(s_now.rain, 0.35f * s_now.cover)), flash = Flash();
	for (int k = 0; k < 3; k++)
	{
		low[k] = (low[k] + 14.0f * flash) / 255.0f;
		high[k] = (Lerp(s_high[k], l, 0.8f) * dark + 4.0f) / 255.0f;
	}
	const float radius = s_zmax * 1.7f; // behind everything: the renderer draws as far as 1.73 times zmax
	for (int y = 0; y < ROWS; y++)
	{
		const float el = EL[y] * 0.0174533f, ce = cosf(el), se = sinf(el);
		const float hz = fmaxf(haze * (1.0f - Smooth(3, 30, EL[y])), SandVeil(EL[y]));
		for (int x = 0; x <= COLS; x++)
		{
			P& p = g[y][x];
			const float az = (float)(x % COLS) * (6.2831853f / COLS), dx = cosf(az) * ce, dy = sinf(az) * ce;
			p.p = s_eye + V3(dx, dy, se) * radius;
			float a = 0, shade = 1;
			if (EL[y] > 0)
			{
				const float k = 2.4f / (se + 0.22f);
				const float u = dx * k - (float)(s_windX * 0.00022) - s_time * 0.004f, v = dy * k - (float)(s_windY * 0.00022);
				a = Cloud(u, v, s_now.cover, s_msg.seed) * 0.93f * Smooth(0, 9, EL[y]);
				shade = 0.82f + 0.36f * Noise(u * 1.7f + 11.0f, v * 1.7f, s_msg.seed + 5);
				shade += flash * 0.5f * Noise(u * 0.8f, v * 0.8f + 4.0f, (uint32_t)(int64_t)s_flashAt);
			}
			p.a = 1.0f - (1.0f - a) * (1.0f - hz);
			const float w = p.a > 0.001f ? hz / p.a : 0.0f; // the haze lies in front of the clouds
			for (int k = 0; k < 3; k++)
				p.c[k] = Lerp(high[k] * shade, low[k], Clamp(w, 0, 1));
		}
	}

	triangleapi_t* tri = gEngfuncs.pTriAPI;
	tri->RenderMode(kRenderTransAlpha);
	SetFog(0); // it is farther than any fog
	tri->CullFace(TRI_NONE);
	for (int y = 0; y + 1 < ROWS; y++)
	{
		tri->Begin(TRI_QUAD_STRIP);
		for (int x = 0; x <= COLS; x++)
			for (int k = 1; k >= 0; k--)
			{
				const P& p = g[y + k][x];
				Color(p.c, p.a);
				Vtx(p.p, 0.5f, 0.5f);
			}
		tri->End();
	}
	SetFog(s_fog.how);
	tri->CullFace(TRI_FRONT);
	tri->RenderMode(kRenderNormal);
}

void H9Weather_Draw()
{
	if (Hidden())
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	tri->RenderMode(kRenderTransAlpha);
	tri->CullFace(TRI_NONE);
	const int level = Level();
	DrawPrints();
	if (level > 0 && !s_wet && (OthersFall() || FromAbove()))
		DrawSplashes(); // a foot's, in a puddle
	if (level > 0 && !s_wet && !OthersFall() && !FromAbove())
	{
		const float most = (s_msg.flags & F_MATCH) ? MATCH_SNOW : 1.0f;
		DrawFurthest(SPR_RAIN, s_rainT * RAIN_FAR.speed, s_now.rain, FURTHEST_RAIN_ALPHA * RainBright() * RainSheets(s_now.rain, (s_msg.flags & F_MATCH) != 0), level);
		DrawFurthest(SPR_SNOW, s_snowT * SNOW_FAR.speed, s_now.snow * most, 0.24f, level);
		DrawFar(SPR_RAIN, RAIN_FAR, s_rainT, s_now.rain, FAR_RAIN_ALPHA * RainBright() * RainSheets(s_now.rain, (s_msg.flags & F_MATCH) != 0), level);
		DrawFar(SPR_SNOW, SNOW_FAR, s_snowT, s_now.snow * most, 0.30f, level);
		DrawSplashes();
		DrawRain(level);
		DrawFlakes(level);
		DrawSand(level);
		DrawHoles();
	}
	if (level > 0 && !s_wet)
	{
		DrawFlecks();
		DrawFallen();
	}
	if (s_cvBreath != nullptr && s_cvBreath->value >= 0.5f)
		DrawPuffs();
	tri->Color4f(1, 1, 1, 1);
	tri->CullFace(TRI_FRONT);
	tri->RenderMode(kRenderNormal);
}

void H9Weather_Body(struct cl_entity_s* ent, const void* header, float (*bones)[3][4], bool player)
{
	GroundBody(ent, header, player);
	CoverBody(ent, header, bones, player);
	const float show = BreathNow();
	if (show <= 0 || ent == nullptr || header == nullptr || ent->index <= 0 || ent == gEngfuncs.GetViewModel())
		return;
	const V3 at(ent->origin[0], ent->origin[1], ent->origin[2]);
	if ((at - s_eye).Len() > BREATH_DIST)
		return;
	if (ent->curstate.movetype == MOVETYPE_FOLLOW || (ent->curstate.effects & EF_NODRAW) != 0 || (ent->curstate.renderfx == kRenderFxDeadPlayer))
		return;
	if (player && (H9_IsCloaked(ent->curstate) || ent->curstate.solid == SOLID_NOT || EV_ShooterIsMech(ent->index)))
		return;
	const studiohdr_t* h = (const studiohdr_t*)header;
	const int head = FindHead(h);
	if (head < 0)
		return;
	if (ent->curstate.sequence >= 0 && ent->curstate.sequence < h->numseq)
	{
		const char* label = ((const mstudioseqdesc_t*)((const byte*)h + h->seqindex))[ent->curstate.sequence].label;
		if (HasWord(label, "die", true) || HasWord(label, "dead", true) || HasWord(label, "death", false))
			return;
	}
	Person* p = nullptr;
	for (int i = 1; i < MAX_PEOPLE; i++)
	{
		if (s_people[i].index == ent->index)
		{
			p = &s_people[i];
			break;
		}
		if (p == nullptr && (s_people[i].index == 0 || s_time - s_people[i].seen > 5.0f || s_people[i].seen > s_time))
			p = &s_people[i];
	}
	if (p == nullptr || (p->index == ent->index && p->seen == s_time))
		return; // more people than places, or a second pass over the same model
	if (p->index != ent->index)
	{
		*p = Person();
		p->index = ent->index;
	}
	const float yaw = ent->angles[1] * 0.0174533f;
	const V3 out(cosf(yaw), sinf(yaw), -0.1f);
	float (*m)[4] = bones[head];
	Breathe(*p, V3(m[0][3], m[1][3], m[2][3] + 2.5f) + out * 7.0f, out, show, false);
}

void H9Weather_Hit(const float* point)
{
	if (BodiesShown())
		HitBody(V3(point[0], point[1], point[2]));
}

void H9Weather_Shatter(const float* middle)
{
	if (s_have)
		GlassShatters(V3(middle[0], middle[1], middle[2]));
}

bool H9Weather_LeavesPrints(const struct model_s* model, const void* header, bool player) { return ModelPrints(model, header, player); }
bool H9Weather_OwnPrints() { return OwnPrints(); }

// For the gore (h9_gore.cpp, h9_gore_wade.h): what falls and lies now, 0 to 1 each; all 0 without weather on this map
void H9Weather_Amounts(float* rain, float* snow, float* sand, float* water, float* acid, float* snowing)
{
	const bool on = s_have && s_sky;
	*rain = on ? Clamp(s_now.rain, 0.0f, 1.0f) : 0.0f;
	*snow = on ? s_lieSnow : 0.0f;
	*sand = on ? s_lieSand : 0.0f;
	*water = on ? s_lieWater : 0.0f;
	*acid = on ? Clamp(s_now.acid, 0.0f, 1.0f) : 0.0f;
	*snowing = on ? Clamp(s_now.snow, 0.0f, 1.0f) : 0.0f;
}

bool H9Weather_Sky(const float* point)
{
	return s_have && s_sky && s_field.Shows(V3(point[0], point[1], point[2]));
}

bool H9Weather_Puddle(const float* point)
{
	return s_have && s_sky && wxground::PuddleAt(point[0], point[1], s_lieWater * (1.0f - s_lieSnow)) && s_field.Shows(V3(point[0], point[1], point[2] + 4.0f));
}

bool H9Weather_Lies(const float* point, bool* snow, bool* sand, bool* puddle, bool* wet)
{
	*snow = *sand = *puddle = *wet = false;
	if (!s_have || !s_sky)
		return false;
	const bool open = s_field.Shows(V3(point[0], point[1], point[2] + 4.0f), FOOT_SLACK);
	const int lies = wxground::FootAcross(point[0], point[1], false, point[0], point[1], open, s_lieSnow, s_lieSand, GroundShown() ? s_lieWater : 0.0f, 0);
	*snow = lies == wxground::FOOT_SNOW;
	*sand = lies == wxground::FOOT_SAND;
	*puddle = lies == wxground::FOOT_PUDDLE;
	*wet = open && s_lieWater > 0.25f;
	return *snow || *sand || *puddle || *wet;
}

void H9Weather_Wind(float* x, float* y)
{
	*x = s_have && s_sky ? s_now.windX : 0.0f;
	*y = s_have && s_sky ? s_now.windY : 0.0f;
}

void H9Weather_Spray(const float* point, const float* velocity, float size, bool ring)
{
	if (!SplashesOn())
		return;
	const V3 at(point[0], point[1], point[2]);
	if (ring)
		BlastRing(at, size * 1.6f);
	BlastDrop(at + V3(0, 0, 1), V3(velocity[0], velocity[1], velocity[2]), size);
}
