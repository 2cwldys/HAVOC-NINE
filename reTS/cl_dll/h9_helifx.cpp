// ---- H9 Strategy: a helicopter's damage and flight, seen and heard ------------------------------------------------------------------------
// h9_helifx.h is the outline, h9_helifx_calc.h the arithmetic. The rotor's own loop is the server's (it is heard round corners too); its
// loudness and pitch are set finer here while the helicopter is in view. The other voices use the entity's own channels: the turbine
// CHAN_ITEM, the rough engine CHAN_STREAM, the start and the run-down CHAN_VOICE.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "entity_types.h"
#include "event_api.h"
#include "r_efx.h"

#include "h9_helifx.h"
#include "h9_helifx_calc.h"
#include "../dlls/h9_vehicle_calc.h" // TYPE_*
#include "h9_vehdust.h"

namespace
{
using namespace h9helifx;

cvar_t* s_cvSounds;

// the engine's own flags for a sound that plays already (dlls/util.h has them for the server)
const int SND_STOP = 1 << 5, SND_CHANGE_VOL = 1 << 6, SND_CHANGE_PITCH = 1 << 7;

struct Seen
{
	int ent = 0;
	float at = 0;               // the last frame it was in view
	float origin[3];
	float place[2][3];          // where its engine and its tail were at the last puff
	bool placed = false;
	float speed = 0, climb = 0; // eased
	float puff[2], spark = 0, flame = 0, exhaust = 0;
	float rotor = 0, top = 0;   // its rate as last seen; the highest since it started
	float sound = 0, tone = 0;
	bool turbine = false, rough = false;
	char blades[48];
};
Seen s_seen[12];
int s_fire = 0;

const char* const kTurbine = "h9/vehicles/heli_turbine.wav";
const char* const kRough = "h9/vehicles/heli_rough.wav";
const char* const kStart = "h9/vehicles/heli_start.wav";
const char* const kStop = "h9/vehicles/heli_stop.wav";
const char* const kTone = "h9/vehicles/heli_alarm.wav";

// the engines (left, right), the boom, the tail rotor, the exhausts: its rig's places (h9_vehicle_calc.h MakeHeli, MakeGunship, MakeVtol; the last's tail is its right fan)
struct Places
{
	float engine[2][3], boom[3], tail[3], pipe[2][3];
};
const Places kTransport = {{{-12, 9, 118}, {-12, -9, 118}}, {-150, 0, 88}, {-250, 9, 118}, {{-52, 14, 106}, {-52, -14, 106}}};
const Places kVtol = {{{-40, 17, 109}, {-40, -17, 109}}, {-130, 0, 88}, {0, -101, 88}, {{-91, 25, 102}, {-91, -25, 102}}};
const Places kGunship = {{{-20, 15, 119}, {-20, -15, 119}}, {-150, 0, 97}, {-250, 9, 118}, {{-61, 29, 112}, {-61, -29, 112}}};

Seen& Of(int ent, float now)
{
	Seen* old = &s_seen[0];
	for (Seen& s : s_seen)
	{
		if (s.ent == ent)
			return s;
		if (s.at < old->at || s.ent == 0)
			old = &s;
	}
	*old = Seen();
	old->ent = ent;
	old->puff[0] = old->puff[1] = 0;
	old->blades[0] = 0;
	return *old;
}

void World(const float origin[3], const float f[3], const float r[3], const float u[3], const float at[3], float out[3])
{
	for (int i = 0; i < 3; i++)
		out[i] = origin[i] + f[i] * at[0] - r[i] * at[1] + u[i] * at[2];
}

void Play(const Seen& s, int channel, const char* what, float vol, float attn, int flags, int pitch)
{
	float at[3] = {s.origin[0], s.origin[1], s.origin[2]};
	gEngfuncs.pEventAPI->EV_PlaySound(s.ent, at, channel, what, vol, attn, flags, pitch);
}

void Silence(Seen& s)
{
	if (s.turbine)
		Play(s, CHAN_ITEM, kTurbine, 0, TURBINE_ATTN, SND_STOP, PITCH_NORM);
	if (s.rough)
		Play(s, CHAN_STREAM, kRough, 0, ROUGH_ATTN, SND_STOP, PITCH_NORM);
	s.turbine = s.rough = false;
	s.rotor = s.top = 0;
}

void Loop(Seen& s, bool& on, bool want, int channel, const char* what, const Voice& v, float attn)
{
	if (want)
		Play(s, channel, what, v.vol, attn, on ? SND_CHANGE_VOL | SND_CHANGE_PITCH : 0, v.pitch);
	else if (on)
		Play(s, channel, what, 0, attn, SND_STOP, PITCH_NORM);
	on = want;
}

void Sounds(Seen& s, float rotor, int level, bool burning, bool gunship, bool inside, float now)
{
	if (rotor > 0 && s.rotor <= 0 && s.sound > 0) // (seen standing before: it starts now)
		Play(s, CHAN_VOICE, kStart, 0.8f, TURBINE_ATTN, 0, gunship ? 90 : 100);
	if (rotor > s.top)
		s.top = rotor;
	if (s.top > 0.85f && rotor < 0.8f && rotor > 0) // it runs down
	{
		s.top = 0;
		Play(s, CHAN_VOICE, kStop, 0.8f, TURBINE_ATTN, 0, gunship ? 90 : 100);
	}
	else if (rotor <= 0)
		s.top = 0;
	s.rotor = rotor;
	if (inside && burning && now >= s.tone)
	{
		s.tone = now + 1.3f;
		gEngfuncs.pfnPlaySoundByName((char*)kTone, 0.55f);
	}
	if (now < s.sound)
		return;
	s.sound = now + 0.1f;
	const float load = Load(s.speed, s.climb);
	if (rotor > 0 && s.blades[0])
	{
		const Voice b = Blades(rotor, load, inside, gunship);
		Play(s, CHAN_STATIC, s.blades, b.vol, BLADES_ATTN, SND_CHANGE_VOL | SND_CHANGE_PITCH, b.pitch);
	}
	Loop(s, s.turbine, rotor > 0, CHAN_ITEM, kTurbine, Turbine(rotor, load, inside, gunship), TURBINE_ATTN);
	Voice knock = {inside ? 0.8f : 0.7f, (int)(74 + 26 * rotor)};
	Loop(s, s.rough, rotor > 0 && level >= 2, CHAN_STREAM, kRough, knock, ROUGH_ATTN);
}

void Fire(const float at[3], const float vel[3])
{
	if (!s_fire)
		return;
	float p[3] = {at[0] + gEngfuncs.pfnRandomFloat(-8, 8), at[1] + gEngfuncs.pfnRandomFloat(-8, 8), at[2] + 6}, v[3] = {vel[0] * 0.8f, vel[1] * 0.8f, vel[2] * 0.8f + 40};
	if (TEMPENTITY* t = gEngfuncs.pEfxAPI->R_TempSprite(p, v, gEngfuncs.pfnRandomFloat(0.35f, 0.6f), s_fire, kRenderTransAdd, kRenderFxNone, 0.75f, 0.4f, FTENT_SPRANIMATE | FTENT_FADEOUT))
		t->entity.curstate.framerate = 24;
}

void Damage(Seen& s, const Places& pl, const float origin[3], const float f[3], const float r[3], const float u[3], int level, bool burning, float now)
{
	float vel[3], engine[3], tail[3];
	const Smoke k = SmokeOf(level, burning, s.speed);
	const int which = gEngfuncs.pfnRandomLong(0, 1);
	World(origin, f, r, u, pl.engine[which], engine);
	World(origin, f, r, u, pl.boom, tail);
	for (int n = 0; n < (level >= 2 ? 2 : 1); n++)
	{
		const float* p = n ? tail : engine;
		if (now < s.puff[n])
			continue;
		if (s.puff[n] > now - 0.5f)
		{
			// what it has flown since: the puffs in between lie on that line
			const float d[3] = {p[0] - s.place[n][0], p[1] - s.place[n][1], p[2] - s.place[n][2]};
			const float far = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
			const int more = far > 60 && far < 600 ? (int)(far / 60) : 0;
			for (int i = 1; i <= more && i < 5; i++)
			{
				const float at[3] = {s.place[n][0] + d[0] * i / (more + 1), s.place[n][1] + d[1] * i / (more + 1), s.place[n][2] + d[2] * i / (more + 1)};
				H9VehDust_Smoke(at, k.scale * (n ? 0.7f : 1), k.alpha, k.life, k.rise, k.rgb);
			}
		}
		H9VehDust_Smoke(p, k.scale * (n ? 0.7f : 1), k.alpha, k.life, k.rise, k.rgb);
		for (int i = 0; i < 3; i++)
			s.place[n][i] = p[i];
		s.puff[n] = now + k.gap * (n ? 1.7f : 1) * gEngfuncs.pfnRandomFloat(0.85f, 1.15f);
	}
	if (level >= 2 && now >= s.spark)
	{
		s.spark = now + gEngfuncs.pfnRandomFloat(burning ? 0.25f : 0.5f, burning ? 0.8f : 1.6f);
		float at[3];
		World(origin, f, r, u, gEngfuncs.pfnRandomLong(0, 2) ? pl.engine[which] : pl.tail, at);
		gEngfuncs.pEfxAPI->R_SparkEffect(at, 10, -170, 170);
	}
	if (burning && now >= s.flame)
	{
		s.flame = now + 0.07f;
		for (int i = 0; i < 3; i++)
			vel[i] = f[i] * s.speed;
		Fire(engine, vel);
	}
}
} // namespace

void H9HeliFx_Init()
{
	s_cvSounds = CVAR_CREATE("cl_h9_heli_sounds", "1", FCVAR_ARCHIVE);
}

void H9HeliFx_VidInit()
{
	for (Seen& s : s_seen)
		s = Seen(), s.puff[0] = s.puff[1] = 0, s.blades[0] = 0;
	s_fire = 0;
}

void H9HeliFx_Note(const struct cl_entity_s* ent, int type, const float origin[3], const float angles[3], bool inside, const char* blades)
{
	const float now = gEngfuncs.GetClientTime();
	Seen& s = Of(ent->index, now);
	const float dt = now - s.at;
	if (s.at > 0 && dt == 0)
		return; // a second pass of the same frame
	const bool fresh = !(s.at > 0 && dt > 0 && dt < 0.5f);
	if (fresh)
	{
		s.speed = s.climb = 0;
		s.puff[0] = s.puff[1] = s.spark = s.flame = s.exhaust = s.tone = 0;
	}
	else
	{
		const float d[3] = {origin[0] - s.origin[0], origin[1] - s.origin[1], origin[2] - s.origin[2]}, k = Clamp(dt * 5, 0, 1);
		s.speed += (Clamp(sqrtf(d[0] * d[0] + d[1] * d[1]) / dt, 0, 2000) - s.speed) * k;
		s.climb += (Clamp(d[2] / dt, -1500, 1500) - s.climb) * k;
	}
	s.at = now;
	for (int i = 0; i < 3; i++)
		s.origin[i] = origin[i];
	strncpy(s.blades, blades ? blades : "", sizeof(s.blades) - 1);
	s.blades[sizeof(s.blades) - 1] = 0;
	if (!s_fire)
	{
		s_fire = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/afire.spr");
		if (!s_fire)
			s_fire = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/fire.spr");
	}
	const float rotor = ent->curstate.sequence == 1 ? ent->curstate.framerate : 0.0f; // h9_heli_server.h AirAnimate
	const int skin = ent->curstate.skin, level = skin >= 9 ? 0 : skin / 3;
	const bool burning = ent->curstate.body == 1; // h9_vehicle.cpp Publish
	if (s_cvSounds && s_cvSounds->value != 0)
		Sounds(s, rotor, level, burning, type == h9veh::TYPE_GUNSHIP, inside, now);
	else if (s.turbine || s.rough)
		Silence(s);
	static cvar_t* fx = gEngfuncs.pfnGetCvarPointer("cl_h9_veh_fx");
	if (fx && fx->value == 0)
		return;
	float a[3] = {angles[0], angles[1], angles[2]}, f[3], r[3], u[3];
	a[0] = -a[0]; // a model's pitch is the other way round from a view's
	gEngfuncs.pfnAngleVectors(a, f, r, u);
	const Places& pl = type == h9veh::TYPE_GUNSHIP ? kGunship : (type == h9veh::TYPE_VTOL ? kVtol : kTransport);
	if (level > 0)
		Damage(s, pl, origin, f, r, u, level, burning, now);
	else if (rotor > 0 && now >= s.exhaust) // a sound engine: a faint breath at its exhausts
	{
		s.exhaust = now + 0.16f;
		float at[3];
		World(origin, f, r, u, pl.pipe[gEngfuncs.pfnRandomLong(0, 1)], at);
		static const unsigned char grey[3] = {96, 94, 90};
		H9VehDust_Smoke(at, 0.3f, 0.10f, 0.7f, 20, grey);
	}
}

void H9HeliFx_Frame()
{
	const float now = gEngfuncs.GetClientTime();
	for (Seen& s : s_seen)
		if (s.ent && (now - s.at > 0.4f || now < s.at))
		{
			Silence(s);
			s.ent = 0;
		}
}
// ---- end H9 Strategy: a helicopter's damage and flight, seen and heard --------------------------------------------------------------------
