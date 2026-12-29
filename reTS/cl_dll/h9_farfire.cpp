// ---- H9 Strategy: gunfire and explosions from far away, the engine's part --------------------------------------------------------------------
// h9_farfire.h is the outline, h9_farfire_calc.h the arithmetic. The volume is worked out here, so the engine is given almost no attenuation:
// it still places the sound left and right.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "cl_entity.h"
#include "event_api.h"
#include "parsemsg.h"
#include "ts_weapon_info.h"

#include "h9_farfire.h"
#include "h9_farfire_calc.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap
#include "h9_vehicle_view.h" // H9Veh_SeatOf

#include <string.h>

extern Vector v_origin; // view.cpp: where the listener is

namespace
{
using namespace h9far;

const int CHANNEL = 610;          // and 611: a shooter's own two, apart from every sound of his
const float FAR_ATTN = 0.004f;    // (0 would play it in the middle of the head)

struct Late
{
	int cls = 0, ent = 0, pitch = 100;
	float at = -1, volume = 0, org[3];
};
const int LATE = 96;
Late s_late[LATE];
Voices s_voices;
cvar_t* s_cv;
float s_flLast;

void Add(int cls, int ent, const float* org, float nearRange, float loud, float slow, float wait = 0)
{
	const float dx = org[0] - v_origin[0], dy = org[1] - v_origin[1], dz = org[2] - v_origin[2];
	const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
	const float volume = Volume(cls, nearRange, dist) * loud * (s_cv->value > 2 ? 2 : s_cv->value);
	if (volume < MIN_VOLUME)
		return;
	const float now = gEngfuncs.GetClientTime();
	for (Late& l : s_late)
		if (l.at < 0)
		{
			l.cls = cls, l.ent = ent, l.volume = volume > 1 ? 1 : volume;
			l.at = now + wait + Delay(dist);
			l.pitch = Pitch(cls, dist, slow, gEngfuncs.pfnRandomLong(-4, 4));
			memcpy(l.org, org, sizeof(l.org));
			return;
		}
}
} // namespace

void H9Far_Init()
{
	CVAR_CREATE("cl_h9_st_blast", "1", FCVAR_ARCHIVE);           // Strategy: 1 a blast's fire is short and its smoke grey and thin (ts_particles.cpp), 0 as TS's
	s_cv = CVAR_CREATE("cl_h9_st_farfire", "1", FCVAR_ARCHIVE); // Strategy: guns and explosions far away have their own dull, late sound; its volume, 0 off
	CVAR_CREATE("cl_h9_st_gunfx", "1", FCVAR_ARCHIVE);           // Strategy's own ten guns: 1 a larger muzzle flash and tracers (ev_ts.cpp), 0 as TS's guns
}

bool H9Far_On()
{
	return s_cv && s_cv->value > 0 && H9Strategy_OnMap();
}

void H9Far_Shot(int ent, int weapon, const float* origin, float slow)
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!H9Far_On() || !me || me->index == ent)
		return;
	const s_weapon_info* wi = get_weapon_info((tsweapon_t)weapon);
	if (wi->attachBuiltin & 1) // a barrel that is a silencer (the MP5SD)
		return;
	const bool heavy = wi->iPellets > 1 || wi->flDamage >= 80 || TS_IsHeavyMG(weapon);
	Add(heavy ? HEAVY : RIFLE, ent, origin, NEAR_GUN, 1.0f, slow);
}

void H9Far_Vehicle(int ent, int kind)
{
	int cls;
	float nearRange;
	if (!H9Far_On() || !OfVehicle(kind, cls, nearRange) || H9Veh_SeatOf(ent) >= 0)
		return;
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(ent);
	if (e)
		Add(cls, ent, e->origin, nearRange, 1.0f, 1.0f);
}

void H9Far_Blast(const float* origin, int magnitude, float slow)
{
	if (!H9Far_On())
		return;
	const float loud = magnitude / 160.0f;
	Add(BLAST, 0, origin, 1000.0f / BLAST_ATTN, loud < 0.45f ? 0.45f : (loud > 1 ? 1 : loud), slow);
}

bool H9Far_Msg(int op, void* buf, int size)
{
	if (op != OP_FARFIRE)
		return false;
	BEGIN_READ(buf, size);
	READ_BYTE();
	const int ent = READ_SHORT();
	float org[3];
	for (float& o : org)
		o = READ_SHORT(); // whole units: a coordinate stops at 4096
	const int shots = READ_BYTE(), rate = READ_BYTE();
	if (!READ_OK() || !H9Far_On() || shots < 1 || shots > 16 || rate < 1)
		return true;
	for (int i = 0; i < shots; i++)
		Add(HEAVY, ent, org, NEAR_GUN, STATIC_LOUD, 1.0f, (float)i / rate);
	return true;
}

void H9Far_Frame()
{
	const float now = gEngfuncs.GetClientTime();
	if (now < s_flLast) // another map: its clock began again
	{
		for (Late& l : s_late)
			l.at = -1;
		s_voices.Clear();
	}
	s_flLast = now;
	for (Late& l : s_late)
	{
		if (l.at < 0 || l.at > now)
			continue;
		l.at = -1;
		const Layer& layer = LayerOf(l.cls);
		const int turn = s_voices.Take(l.ent, l.volume, now, layer.length);
		if (turn < 0)
			continue;
		gEngfuncs.pEventAPI->EV_PlaySound(l.ent, l.org, l.ent > 0 ? CHANNEL + turn : CHAN_STATIC, layer.file, l.volume, FAR_ATTN, 0, l.pitch);
	}
}
// ---- end H9 Strategy: gunfire from far away -------------------------------------------------------------------------------------------------
