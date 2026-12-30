// ---- H9 Strategy: the dust behind a driving vehicle ----------------------------------------------------------------------------------------
// h9_vehdust.h is the outline, h9_vehdust_calc.h the arithmetic. Each puff is a temporary entity with a move of its own (Step): it grows,
// drifts back and with the wind, slows and fades, and is gone near the eye. The sprite is st_smoke.spr, an index-alpha one: it is blended in
// both renderers and has no background to show. A blended sprite is not lit, so the light where it stands dims its colour.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_types.h"
#include "com_model.h"
#include "event_api.h"
#include "pm_defs.h"
#include "pm_shared.h"
#include "r_efx.h"
#include "triangleapi.h"

#include "h9_vehdust.h"
#include "h9_vehdust_calc.h"
#include "h9_weather.h"

#include <map>
#include <string>

extern Vector v_origin; // view.cpp: the eye of the last frame

namespace
{
using namespace h9dust;

cvar_t* s_cvDust;

// the map's textures by their mean colour, read once a map from its own file
std::map<std::string, Rgb> s_mean;
char s_level[96] = "";
int s_sprite = 0;

// the puffs' deaths, so that all vehicles together keep to LIVE_MAX
float s_die[LIVE_MAX];
int s_dieNext = 0;

int Live(float now)
{
	int n = 0;
	for (float d : s_die)
		if (d > now && d < now + 10.0f)
			n++;
	return n;
}

void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level || !*level || 0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	strncpy(s_level, level, sizeof(s_level) - 1);
	s_level[sizeof(s_level) - 1] = 0;
	s_mean.clear();
	for (float& d : s_die)
		d = 0;
	s_sprite = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/h9/st_smoke.spr");
	if (!s_sprite)
		s_sprite = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/steam1.spr");
	int len = 0;
	byte* d = gEngfuncs.COM_LoadFile((char*)level, 5, &len);
	if (!d)
		return;
	if (len > 0)
		MeanColours(d, (size_t)len, [](const char* name, const Rgb& c) {
			std::string n(name);
			for (char& ch : n)
				ch = (char)tolower((unsigned char)ch);
			s_mean[n] = c;
		});
	gEngfuncs.COM_FreeFile(d);
}

// The ground under a wheel: a trace down through the world, its texture, what the weather laid on it, its dust's colour in this light.
int Ask(const float* point, unsigned char tint[3])
{
	float a[3] = {point[0], point[1], point[2] + 24.0f}, b[3] = {point[0], point[1], point[2] - 26.0f};
	pmtrace_t tr;
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
	if (tr.fraction >= 1.0f || tr.startsolid || tr.allsolid || tr.plane.normal[2] < 0.4f)
		return -1; // in the air, over an edge
	float e[3] = {tr.endpos[0], tr.endpos[1], tr.endpos[2] - 4.0f};
	const char* tex = gEngfuncs.pEventAPI->EV_TraceTexture(0, a, e);
	std::string name(tex ? tex : "");
	for (char& ch : name)
		ch = (char)tolower((unsigned char)ch);
	// the prefixes of an animated ("+0"), a random ("-0") and a see-through ("{") texture are not part of the material's name
	const char* n = name.c_str();
	if (*n == '-' || *n == '+')
		n += name.size() > 2 ? 2 : 0;
	if (*n == '{' || *n == '~')
		n++;
	int ground = GroundOf(n, PM_FindTextureType(n));
	bool snow, sand, puddle, wet;
	const float at[3] = {tr.endpos[0], tr.endpos[1], tr.endpos[2]};
	if (H9Weather_Lies(at, &snow, &sand, &puddle, &wet))
		ground = GroundWith(ground, snow, sand, puddle, wet);
	const auto m = s_mean.find(name);
	const bool blown = ground == SAND && GroundOf(n, 0) != SAND; // sand of a storm on something else: sand's own colour
	const Rgb c = DustColour(ground, m != s_mean.end() && !blown ? &m->second : nullptr);
	float p[3] = {at[0], at[1], at[2] + 12.0f}, light[3] = {200, 200, 200};
	gEngfuncs.pTriAPI->LightAtPoint(p, light);
	const float l = Lit((light[0] + light[1] + light[2]) / 3.0f);
	tint[0] = (unsigned char)Clamp(c.r * l, 0, 255);
	tint[1] = (unsigned char)Clamp(c.g * l, 0, 255);
	tint[2] = (unsigned char)Clamp(c.b * l, 0, 255);
	if (s_cvDust->value >= 3) // a test's: what it read
		gEngfuncs.Con_Printf("h9 dust: %s ground %d light %.0f %.0f %.0f colour %d %d %d\n", name.c_str(), ground, light[0], light[1], light[2], tint[0], tint[1], tint[2]);
	return ground;
}

// baseline: scale the full size, renderamt the full opacity, fuser1 the life, fuser2 how fast it slows (0: a wheel's dust), origin the velocity, vuser1 the wind
void Step(TEMPENTITY* t, float frametime, float now)
{
	cl_entity_t& e = t->entity;
	const float life = e.baseline.fuser1 > 0.05f ? e.baseline.fuser1 : 0.05f;
	const float u = 1.0f - (t->die - now) / life;
	const float slow = expf(-(e.baseline.fuser2 > 0 ? e.baseline.fuser2 : 1.6f) * frametime);
	for (int i = 0; i < 2; i++)
		e.baseline.origin[i] = e.baseline.vuser1[i] + (e.baseline.origin[i] - e.baseline.vuser1[i]) * slow; // the wind's own speed is where it ends
	e.baseline.origin[2] *= slow;
	for (int i = 0; i < 3; i++)
		e.origin[i] += e.baseline.origin[i] * frametime;
	e.curstate.scale = e.baseline.scale * Grown(u);
	const float d[3] = {e.origin[0] - v_origin[0], e.origin[1] - v_origin[1], e.origin[2] - v_origin[2]};
	const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
	e.curstate.renderamt = (int)(e.baseline.renderamt * Seen(u) * NearEye(dist, 32.0f * e.curstate.scale));
}

TEMPENTITY* Spawn(const float* point, const float* back, float speed, const Puff& p, const unsigned char tint[3], float now)
{
	model_s* m = gEngfuncs.hudGetModelByIndex(s_sprite);
	if (!m)
		return nullptr;
	float org[3] = {point[0] + gEngfuncs.pfnRandomFloat(-6, 6), point[1] + gEngfuncs.pfnRandomFloat(-6, 6), point[2] + 5.0f + 10.0f * p.scale};
	TEMPENTITY* t = gEngfuncs.pEfxAPI->CL_TentEntAllocCustom(org, m, 0, Step);
	if (!t)
		return nullptr;
	const int frames = m->numframes > 1 ? m->numframes : 1;
	t->flags |= FTENT_SPRCYCLE | FTENT_CLIENTCUSTOM;
	t->frameMax = (float)frames;
	t->die = now + p.life;
	cl_entity_t& e = t->entity;
	e.curstate.rendermode = kRenderTransAlpha;
	e.curstate.renderfx = kRenderFxNone;
	e.curstate.renderamt = 0; // Step brings it up
	e.curstate.rendercolor.r = tint[0];
	e.curstate.rendercolor.g = tint[1];
	e.curstate.rendercolor.b = tint[2];
	e.curstate.frame = (float)gEngfuncs.pfnRandomLong(0, frames - 1);
	e.curstate.framerate = 9;
	e.curstate.scale = p.scale * Grown(0);
	e.angles[2] = gEngfuncs.pfnRandomFloat(0.0f, 360.0f);
	e.baseline.scale = p.scale;
	e.baseline.renderamt = (int)(Clamp(p.alpha / SPRITE_FULL, 0, 1) * 255.0f);
	e.baseline.fuser1 = p.life;
	const float push = 20.0f + 0.10f * speed;
	e.baseline.origin[0] = back[0] * push + gEngfuncs.pfnRandomFloat(-14, 14);
	e.baseline.origin[1] = back[1] * push + gEngfuncs.pfnRandomFloat(-14, 14);
	e.baseline.origin[2] = p.rise * gEngfuncs.pfnRandomFloat(0.7f, 1.3f);
	float wx, wy;
	H9Weather_Wind(&wx, &wy);
	e.baseline.vuser1[0] = Clamp(wx * 0.5f, -140, 140);
	e.baseline.vuser1[1] = Clamp(wy * 0.5f, -140, 140);
	s_die[s_dieNext++ % LIVE_MAX] = t->die;
	return t;
}
} // namespace

bool H9VehDust_GroundLum(const float* point, float& lum)
{
	CheckLevel();
	float a[3] = {point[0], point[1], point[2]}, b[3] = {point[0], point[1], point[2] - 8192.0f};
	pmtrace_t tr;
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
	if (tr.fraction >= 1.0f || tr.startsolid || tr.allsolid)
		return false;
	float e[3] = {tr.endpos[0], tr.endpos[1], tr.endpos[2] - 4.0f};
	const char* tex = gEngfuncs.pEventAPI->EV_TraceTexture(0, a, e);
	std::string name(tex ? tex : "");
	for (char& ch : name)
		ch = (char)tolower((unsigned char)ch);
	const auto m = s_mean.find(name);
	if (m == s_mean.end())
		return false;
	float p[3] = {tr.endpos[0], tr.endpos[1], tr.endpos[2] + 12.0f}, light[3] = {200, 200, 200};
	gEngfuncs.pTriAPI->LightAtPoint(p, light);
	lum = (0.3f * m->second.r + 0.59f * m->second.g + 0.11f * m->second.b) * Lit((light[0] + light[1] + light[2]) / 3.0f);
	return true;
}

void H9VehDust_Init()
{
	s_cvDust = CVAR_CREATE("cl_h9_veh_dust", "2", FCVAR_ARCHIVE);
}

void H9VehDust_Muzzle(const float* at, const float* dir, int count, float size, bool brake)
{
	CheckLevel();
	const float now = gEngfuncs.GetClientTime();
	float light[3] = {200, 200, 200}, p[3] = {at[0], at[1], at[2]};
	gEngfuncs.pTriAPI->LightAtPoint(p, light);
	const float l = Lit((light[0] + light[1] + light[2]) / 3.0f);
	const unsigned char tint[3] = {(unsigned char)(188 * l), (unsigned char)(184 * l), (unsigned char)(176 * l)};
	const float level = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
	const float right[2] = {level > 0.01f ? dir[1] / level : 1.0f, level > 0.01f ? -dir[0] / level : 0.0f};
	const float none[2] = {0, 0};
	for (int i = 0; i < count; i++)
	{
		const bool side = brake && i % 3 != 0; // two of three out of the brake's sides
		const float out = (i % 3 == 1 ? 1.0f : -1.0f) * gEngfuncs.pfnRandomFloat(0.7f, 1.0f), far = gEngfuncs.pfnRandomFloat(0.25f, 1.0f);
		const float push = (side ? 210.0f : 420.0f) * far * (0.6f + 0.25f * size);
		Puff f;
		f.scale = size * gEngfuncs.pfnRandomFloat(0.75f, 1.1f);
		f.alpha = 0.34f;
		f.life = (0.9f + 0.5f * size) * gEngfuncs.pfnRandomFloat(0.75f, 1.15f);
		f.rise = 20;
		TEMPENTITY* t = Spawn(at, none, 0, f, tint, now);
		if (!t)
			return;
		cl_entity_t& e = t->entity;
		for (int a = 0; a < 3; a++)
		{
			const float way = side ? (a < 2 ? right[a] * out : 0.0f) - dir[a] * 0.25f : dir[a];
			e.origin[a] = at[a] + way * 14.0f * size;
			e.baseline.origin[a] = way * push + (a == 2 ? f.rise : gEngfuncs.pfnRandomFloat(-18, 18));
		}
		e.baseline.fuser2 = 3.2f;
	}
}

void H9VehDust_Smoke(const float* at, float scale, float alpha, float life, float rise, const unsigned char rgb[3])
{
	CheckLevel();
	const float now = gEngfuncs.GetClientTime();
	if (Live(now) >= LIVE_MAX)
		return;
	float light[3] = {200, 200, 200}, p[3] = {at[0], at[1], at[2]};
	gEngfuncs.pTriAPI->LightAtPoint(p, light);
	const float l = Lit((light[0] + light[1] + light[2]) / 3.0f);
	const unsigned char tint[3] = {(unsigned char)(rgb[0] * l), (unsigned char)(rgb[1] * l), (unsigned char)(rgb[2] * l)};
	const float none[2] = {0, 0};
	Puff f;
	f.scale = scale * gEngfuncs.pfnRandomFloat(0.8f, 1.15f);
	f.alpha = alpha;
	f.life = life * gEngfuncs.pfnRandomFloat(0.85f, 1.15f);
	f.rise = rise;
	if (TEMPENTITY* t = Spawn(at, none, 0, f, tint, now))
		for (int i = 0; i < 3; i++)
			t->entity.origin[i] = at[i];
}

void H9VehDust_Wheel(H9VehWheel& w, const float* point, const float* back, float speed, float turn, bool tracked, float mass, bool own)
{
	const int level = s_cvDust ? (int)Clamp(s_cvDust->value, 0, 2) : 2;
	const float now = gEngfuncs.GetClientTime();
	if (w.next > now + 5.0f)
		w.next = w.ask = 0; // a new map's clock
	if (level <= 0 || now < w.next)
		return;
	const float lift = Lift(speed, turn, tracked);
	if (lift <= 0)
		return;
	CheckLevel();
	if (now >= w.ask)
	{
		w.ask = now + 0.25f;
		w.ground = Ask(point, w.tint);
	}
	w.next = now + 0.12f;
	const float room = Room(Live(now));
	if (w.ground < 0 || room <= 0)
		return;
	if (w.ground == WET || w.ground == PUDDLE)
	{
		if (level > 1)
			for (int i = 0; i < 2; i++)
			{
				const float side = gEngfuncs.pfnRandomFloat(-60, 60), push = speed * 0.25f;
				const float v[3] = {back[0] * push - back[1] * side, back[1] * push + back[0] * side, 40.0f + 90.0f * lift * gEngfuncs.pfnRandomFloat(0.4f, 1.0f)};
				H9Weather_Spray(point, v, 0.7f + 0.5f * lift, w.ground == PUDDLE && i == 0);
			}
		return;
	}
	const float d[3] = {point[0] - v_origin[0], point[1] - v_origin[1], point[2] - v_origin[2]};
	Puff p;
	if (!PuffOf(w.ground, lift, mass, level, sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), own, p))
		return;
	w.next = now + p.gap * room * gEngfuncs.pfnRandomFloat(0.8f, 1.2f);
	Spawn(point, back, speed, p, w.tint, now);
}
// ---- end H9 Strategy: the dust behind a driving vehicle -------------------------------------------------------------------------------------
