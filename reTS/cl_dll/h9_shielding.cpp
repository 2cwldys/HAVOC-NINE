/*
h9_shielding.cpp -- H9: combat shielding: the shell about whoever has one on, its hits, cracks and end, and the wearer's bar

  cl_h9_shield (1; 0 = no shells are drawn)
  cl_h9_shield_own (1; what I see of my own in first person: 0 = nothing but the bar, up to 2)
  cl_h9_shield_test <0 to 3> [share left]   a shell on me that only I see, 0 takes it off; "cl_h9_shield_test hit" and "... break" (sv_cheats or a demo not needed: it is a picture)

The server says who has one, in which colour and how much is left (the message H9Shld, dlls/h9_shielding.cpp); a server without it never does. What is drawn
is h9_shielding_calc.h's, with the sprites of modelling/make-shielding-sprites.py: light added to the picture, so nothing of the player is hidden.

A shell is made after the bones of the model as it was drawn this frame, so it fits every model and pose; on his feet its wearer carries it unmoved
by his steps (h9sh::Settle). Somebody who was not drawn has none. Faint players (a
cloak, a powerup) have theirs only while it is hit. My own in first person is seen from within: only toward the edges of the view, fainter than the others'.
Near shells have the most triangles, those farther than FAR_AWAY are not drawn.

The bar stands over TS's health, where the adventure's class shield has its bar; with that one there, it is a thinner strip on it.
*/

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "parsemsg.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "studio.h"
#include "r_studioint.h"
#include "triangleapi.h"
#include "in_defs.h"
#include "ts_hud.h"
#include "ms/ms_charsel.h"
#include "ms/shieldbar.h"
#include "ms/shieldbar_calc.h"
#include "h9_shielding.h"
#include "h9_shielding_calc.h"
#include "h9_body.h"
#include "h9_windows.h" // where the bar lies among H9's windows

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "h9_sthud.h" // H9StHud_OverVitals

extern Vector v_origin, v_angles; // view.cpp: the eye of this frame
extern "C" int CL_IsThirdPerson();
extern engine_studio_api_t IEngineStudio;

namespace
{
const int SLOTS = 129;
const float NEAR_BY = 420.0f, MIDDLE = 1100.0f, FAR_AWAY = 2600.0f;

enum
{
	MSG_STATE = 1,
	MSG_HIT,
	MSG_BREAK,
	MSG_MINE
};

struct Worn
{
	int colour; // 1 to 4 (4 violet), 0: none
	float left; // of 1
	bool recharging;
	float since;     // when it was switched on, or off
	int wasColour;   // the one that goes down
	float brokeAt;   // when it broke, 0: it did not
	int seed;
	int hits;
	float hitAt[h9sh::HITS], hitPower[h9sh::HITS];
	float hitDir[h9sh::HITS][3]; // along front, side and axis
	float hitWorld[3];           // the last one's, in the world
	// where the body is
	int frame;       // the frame the body was last drawn in
	float mid[3], axis[3], radius, half, yaw;
	bool placed;
	h9sh::Steady steady;
};

Worn s_worn[SLOTS];

// my own in first person: what my pose asks for, and that eased, its middle as seen from the eye so that it goes where the eye goes
struct Own
{
	int frame = -10; // the frame my first person body was last set up in
	float base[3], mid[3], axis[3], radius, half; // base: where I stand
	h9sh::Steady steady = {};
	bool held;
	float at, rel[3], axisNow[3], radiusNow, halfNow;
};
Own s_own;
const float EYE_CLEAR = 13.0f; // the eye is at least this deep in my own
int s_frame;
int s_mineColour, s_minePoints, s_mineMost;
bool s_mineBack;
float s_mineHit;
cvar_t* s_cvOn;
cvar_t* s_cvOwn;
bool s_test;
int s_win = -1; // H9Win_Add

const char* const kSprites[h9sh::TEX_COUNT] = {"sprites/h9_shield_hex.spr", "sprites/h9_shield_plasma.spr", "sprites/h9_shield_crack.spr", "sprites/h9_shield_shard.spr",
	"sprites/h9_shield_impact.spr", "sprites/h9_shield_glow.spr"};
int s_sprite[h9sh::TEX_COUNT];
float s_spriteTry;

float Now() { return gEngfuncs.GetClientTime(); }

int Local()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return me != nullptr && me->index > 0 && me->index < SLOTS ? me->index : 0;
}

// The sprites, when the first shell is seen. False: a file is missing, and nothing is drawn
bool Sprites()
{
	const float now = gEngfuncs.GetAbsoluteTime();
	bool all = true;
	for (int handle : s_sprite)
		all = all && handle != 0;
	if (all)
		return true;
	if (now < s_spriteTry && s_spriteTry <= now + 10.0f)
		return false;
	s_spriteTry = now + 10.0f; // one that is missing is not asked for every frame
	all = true;
	for (int i = 0; i < h9sh::TEX_COUNT; i++)
	{
		if (s_sprite[i] != 0)
			continue;
		int len = 0;
		byte* data = gEngfuncs.COM_LoadFile(const_cast<char*>(kSprites[i]), 5, &len);
		if (data == nullptr)
		{
			all = false;
			continue;
		}
		gEngfuncs.COM_FreeFile(data);
		s_sprite[i] = SPR_Load(kSprites[i]);
		all = all && s_sprite[i] != 0;
	}
	return all;
}

struct Painter
{
	int tex = -1, frame = -1;
	bool ok = false;
	bool Bind(int t, int f)
	{
		if (t != tex || f != frame)
		{
			tex = t;
			frame = f;
			model_t* m = (model_t*)gEngfuncs.GetSpritePointer(s_sprite[t]);
			ok = m != nullptr && 0 != gEngfuncs.pTriAPI->SpriteTexture(m, f);
		}
		return ok;
	}
	void Put(int kind, const h9sh::Vtx* v, int n)
	{
		triangleapi_t* tri = gEngfuncs.pTriAPI;
		tri->Begin(kind);
		for (int i = 0; i < n; i++)
		{
			tri->Color4f(v[i].c[0], v[i].c[1], v[i].c[2], 1.0f);
			tri->TexCoord2f(v[i].u, v[i].v);
			tri->Vertex3f(v[i].p[0], v[i].p[1], v[i].p[2]);
		}
		tri->End();
	}
	void Strip(int t, int f, const h9sh::Vtx* v, int n)
	{
		if (Bind(t, f))
			Put(TRI_TRIANGLE_STRIP, v, n);
	}
	void Triangles(int t, int f, const h9sh::Vtx* v, int n)
	{
		if (Bind(t, f))
			Put(TRI_TRIANGLES, v, n);
	}
};

void Place(Worn& w, int slot)
{
	if (w.placed)
		return;
	const cl_entity_t* ent = gEngfuncs.GetEntityByIndex(slot);
	w.axis[0] = w.axis[1] = 0;
	w.axis[2] = 1;
	w.radius = 24;
	w.half = 38;
	if (ent != nullptr)
	{
		VectorCopy(ent->origin, w.mid);
		w.yaw = ent->angles[YAW];
	}
}

void AddHit(Worn& w, int slot, int yaw, int pitch, float power)
{
	Place(w, slot);
	const float y = yaw * 2 * 3.14159265f / 256, p = pitch * 2 * 3.14159265f / 256;
	const float d[3] = {cosf(y) * cosf(p), sinf(y) * cosf(p), sinf(p)};
	float front[3], side[3];
	h9sh::Across(w.axis, w.yaw, front, side);
	const int last = h9sh::HITS - 1;
	memmove(&w.hitAt[1], &w.hitAt[0], sizeof(float) * last);
	memmove(&w.hitPower[1], &w.hitPower[0], sizeof(float) * last);
	memmove(&w.hitDir[1], &w.hitDir[0], sizeof(float) * 3 * last);
	w.hits = w.hits < h9sh::HITS ? w.hits + 1 : h9sh::HITS;
	w.hitAt[0] = Now();
	w.hitPower[0] = power;
	w.hitDir[0][0] = h9sh::Dot(d, front);
	w.hitDir[0][1] = h9sh::Dot(d, side);
	w.hitDir[0][2] = h9sh::Dot(d, w.axis);
}

void SetOn(int slot, int colour, float left, bool back, bool quiet)
{
	Worn& w = s_worn[slot];
	const float now = Now();
	if (colour != w.colour)
	{
		if (colour != 0)
		{
			w.since = quiet ? now - 10.0f : now;
			w.seed = (slot * 37 + (int)(now * 10)) & 1023;
			w.hits = 0;
			w.brokeAt = 0;
		}
		else
		{
			w.since = now;
			w.wasColour = w.colour;
		}
		w.colour = colour;
	}
	if (colour != 0)
		w.left = left;
	w.recharging = back;
}

void Broke(int slot, int colour, int yaw, int pitch)
{
	Worn& w = s_worn[slot];
	AddHit(w, slot, yaw, pitch, 1.0f);
	w.wasColour = colour;
	w.colour = 0;
	w.left = 0;
	w.recharging = false;
	w.brokeAt = Now();
}

int Colour(int c) { return c < 0 ? 0 : c > h9sh::COLOURS ? h9sh::COLOURS : c; }

int MsgShield(const char* name, int size, void* buf)
{
	(void)name;
	BEGIN_READ(buf, size);
	const int what = READ_BYTE();
	if (what == MSG_MINE)
	{
		const int colour = Colour(READ_BYTE()), points = READ_SHORT(), most = READ_SHORT(), flags = READ_BYTE();
		if (points < s_minePoints && colour == s_mineColour)
			s_mineHit = Now();
		s_mineColour = colour;
		s_minePoints = points;
		s_mineMost = most > 0 ? most : 1;
		s_mineBack = (flags & 1) != 0;
		return 1;
	}
	const int slot = READ_BYTE();
	if (slot < 1 || slot >= SLOTS)
		return 1;
	if (what == MSG_STATE)
	{
		const int colour = Colour(READ_BYTE());
		const float left = READ_BYTE() / 255.0f;
		const int flags = READ_BYTE();
		SetOn(slot, colour, left, (flags & 1) != 0, (flags & 2) != 0);
	}
	else if (what == MSG_HIT)
	{
		const float left = READ_BYTE() / 255.0f;
		const int yaw = READ_BYTE(), pitch = READ_BYTE(), power = READ_BYTE();
		if (s_worn[slot].colour != 0)
		{
			s_worn[slot].left = left;
			AddHit(s_worn[slot], slot, yaw, pitch, 0.25f + 0.75f * power / 255.0f);
		}
	}
	else if (what == MSG_BREAK)
	{
		const int colour = Colour(READ_BYTE()), yaw = READ_BYTE(), pitch = READ_BYTE();
		if (colour != 0)
			Broke(slot, colour, yaw, pitch);
	}
	return 1;
}

// One player's shell as it is now; false: there is nothing to draw
bool Make(const Worn& w, float now, h9sh::Shell& s)
{
	memset(&s, 0, sizeof(s));
	s.broken = -1;
	s.strength = 1;
	s.time = now;
	s.seed = w.seed;
	s.left = w.left;
	s.recharging = w.recharging;
	const float since = now - w.since;
	if (w.brokeAt > 0 && w.colour == 0)
	{
		s.broken = now - w.brokeAt;
		if (s.broken < 0 || s.broken >= h9sh::BREAK_TIME)
			return false;
		s.colour = w.wasColour - 1;
	}
	else if (w.colour != 0)
	{
		s.colour = w.colour - 1;
		s.up = h9sh::Clamp01(since / h9sh::RAISE_TIME);
	}
	else
	{
		s.up = since >= 0 ? 1 - h9sh::Clamp01(since / h9sh::LOWER_TIME) : 0;
		if (w.wasColour == 0 || s.up <= 0)
			return false;
		s.colour = w.wasColour - 1;
	}
	for (int i = 0; i < w.hits; i++)
	{
		h9sh::Hit& h = s.hit[s.hits];
		h.age = now - w.hitAt[i];
		if (h.age < 0 || (h.age >= h9sh::HIT_TIME && !(i == 0 && s.broken >= 0)))
			continue;
		h.power = w.hitPower[i];
		VectorCopy(w.hitDir[i], h.dir);
		s.hits++;
	}
	VectorCopy(w.mid, s.mid);
	VectorCopy(w.axis, s.axis);
	s.radius = w.radius;
	s.half = w.half;
	h9sh::Across(w.axis, w.yaw, s.front, s.side);
	return true;
}

void CmdTest()
{
	const int me = Local();
	if (me == 0)
		return;
	const char* what = gEngfuncs.Cmd_Argc() > 1 ? gEngfuncs.Cmd_Argv(1) : "";
	Worn& w = s_worn[me];
	if (0 == strcmp(what, "hit") || 0 == strcmp(what, "break"))
	{
		if (!s_test || w.colour == 0)
			return;
		const int yaw = (int)(v_angles[YAW] * 256 / 360 + gEngfuncs.pfnRandomLong(-30, 30)) & 255;
		w.left = h9sh::Clamp01(w.left - 0.1f);
		if (what[0] == 'b' || w.left <= 0)
			Broke(me, w.colour, yaw, 8);
		else
			AddHit(w, me, yaw, gEngfuncs.pfnRandomLong(0, 24), 0.6f);
	}
	else if (what[0] >= '0' && what[0] <= '4' && (s_test || w.colour == 0)) // never over the server's
	{
		s_test = what[0] != '0';
		SetOn(me, what[0] - '0', gEngfuncs.Cmd_Argc() > 2 ? h9sh::Clamp01((float)atof(gEngfuncs.Cmd_Argv(2))) : 1.0f, false, false);
	}
	else
	{
		gEngfuncs.Con_Printf("cl_h9_shield_test <0 off, 1 yellow, 2 green, 3 blue> [share left] | hit | break\n");
		return;
	}
	s_mineColour = w.colour;
	s_mineMost = 100;
	if (w.left * 100 < s_minePoints)
		s_mineHit = Now();
	s_minePoints = (int)(w.left * 100);
	s_mineBack = false;
}

class CHudShielding : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool Draw(float time) override
	{
		(void)time;
		if (s_mineColour == 0 || 0 != gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & (HIDEHUD_HEALTH | HIDEHUD_ALL)) != 0)
			return true;
		// where TS draws no health box, this has no place either
		if (TSHud_NoHud() || TSHud_PlayerPartsHidden() || TSHud_RealHud() || MSCharSel_IsUp())
			return true;
		const float now = Now();
		msshield::Box bar;
		msshield::Layout(ScreenWidth, ScreenHeight, gHUD.m_iTeamplay != 0, bar);
		H9StHud_OverVitals(bar.x, bar.y, bar.w, bar.h);
		const bool both = MSShieldBar_Shown();
		if (both) // the class shield's bar is there
		{
			bar.y -= 4;
			bar.h = 4;
		}
		const float* c = h9sh::kColour[s_mineColour - 1];
		const float red = h9sh::Clamp01(1 - (now - s_mineHit) / 0.35f);
		const float share = h9sh::Clamp01((float)s_minePoints / s_mineMost);
		float lit = 0.85f;
		if (s_mineBack)
			lit += 0.15f * sinf(now * 6.0f);
		else if (share < 0.25f)
			lit = sinf(now * 9.0f) > 0 ? 1.0f : 0.5f;
		int rgb[3];
		for (int i = 0; i < 3; i++)
			rgb[i] = (int)(255 * (c[i] * (1 - red) + h9sh::kRed[i] * red));
		H9Win_Show(s_win, bar.w + 36, bar.h, bar.x, bar.y); // with the number beside it
		FillRGBA(bar.x, bar.y, bar.w, bar.h, rgb[0] / 3, rgb[1] / 3, rgb[2] / 3, 150);
		// cells: what is left is read at a glance
		const int cells = 10, inner = bar.w - 2;
		const int fill = msshield::FillWidth(bar, (float)s_minePoints, s_mineMost);
		for (int i = 0; i < cells; i++)
		{
			const int x0 = inner * i / cells, x1 = inner * (i + 1) / cells - 1;
			const int to = fill < x1 ? fill : x1;
			if (to > x0)
				FillRGBA(bar.x + 1 + x0, bar.y + 1, to - x0, bar.h - 2, rgb[0], rgb[1], rgb[2], (int)(230 * lit));
		}
		char text[16];
		snprintf(text, sizeof(text), "%d", s_minePoints);
		gEngfuncs.pfnDrawSetTextColor(rgb[0] / 255.0f, rgb[1] / 255.0f, rgb[2] / 255.0f);
		int wide = 0, high = 0;
		gEngfuncs.pfnDrawConsoleStringLen(text, &wide, &high);
		DrawConsoleString(bar.x + bar.w + 5, bar.y + bar.h / 2 - high / 2, text);
		return true;
	}
};
CHudShielding s_hud;
} // namespace

namespace
{
void FitBones(const void* studiohdr, const float (*bones)[3][4], float* mid, float* axis, float& radius, float& half)
{
	int n = ((const studiohdr_t*)studiohdr)->numbones;
	n = n < MAXSTUDIOBONES ? n : MAXSTUDIOBONES;
	float at[MAXSTUDIOBONES][3];
	for (int i = 0; i < n; i++)
		for (int a = 0; a < 3; a++)
			at[i][a] = bones[i][a][3];
	h9sh::Fit(&at[0][0], 3, n, mid, axis, radius, half);
}

// Which end of a body that lies is up is chance: the axis keeps the end it had
void KeepEnd(bool had, const float* was, float* axis)
{
	if (!had || axis[2] > 0.5f || h9sh::Dot(was, axis) >= 0)
		return;
	for (int a = 0; a < 3; a++)
		axis[a] = -axis[a];
}

// What the pose asks for, and what the wearer carries of it (h9sh::Settle)
void Carry(h9sh::Steady& t, const float* base, float yaw, bool walks, float now, float* mid, float* axis, float& radius, float& half)
{
	float s[h9sh::SH_COUNT];
	const float from[3] = {mid[0] - base[0], mid[1] - base[1], mid[2] - base[2]};
	h9sh::Turn(from, -yaw, s + h9sh::SH_MID);
	h9sh::Turn(axis, -yaw, s + h9sh::SH_AXIS);
	KeepEnd(t.has, t.held + h9sh::SH_AXIS, s + h9sh::SH_AXIS);
	s[h9sh::SH_RADIUS] = radius;
	s[h9sh::SH_HALF] = half;
	h9sh::Settle(t, s, now, walks);
	h9sh::Turn(t.held + h9sh::SH_MID, yaw, mid);
	h9sh::Turn(t.held + h9sh::SH_AXIS, yaw, axis);
	const float l = sqrtf(h9sh::Dot(axis, axis));
	for (int a = 0; a < 3; a++)
	{
		mid[a] += base[a];
		axis[a] = l > 0.01f ? axis[a] / l : (a == 2 ? 1.0f : 0.0f);
	}
	radius = t.held[h9sh::SH_RADIUS];
	half = t.held[h9sh::SH_HALF];
}

// My pose without a body of mine in the frame (cl_h9_body 0, TS's own hands, or the body is behind the eye): my own model in the sequence I play, its
// legs in the gait's. False: the model keeps that sequence in a file of its own
bool FitPose(const cl_entity_t* ent)
{
	model_t* model = IEngineStudio.SetupPlayerModel(ent->index - 1);
	const studiohdr_t* hdr = model != nullptr ? (const studiohdr_t*)IEngineStudio.Mod_Extradata(model) : nullptr;
	const H9BodySkeleton* sk = hdr != nullptr ? H9Body_Skeleton(hdr) : nullptr;
	const int seq = ent->curstate.sequence;
	static float pose[H9BODY_MAXBONES][3][4], legs[H9BODY_MAXBONES][3][4];
	if (sk == nullptr || hdr->numbones > H9BODY_MAXBONES || seq < 0 || seq >= hdr->numseq)
		return false;
	const mstudioseqdesc_t* desc = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	float part = ent->curstate.frame / 256.0f;
	part = part < 0 ? 0 : part > 1 ? 1 : part;
	if (!H9Body_Pose(hdr, seq, (int)(part * (desc->numframes - 1)), pose))
		return false;
	const entity_state_t* state = IEngineStudio.GetPlayerState(ent->index - 1);
	const int gait = state != nullptr ? state->gaitsequence : 0, hips = sk->pelvis, spine = sk->numSpine > 0 ? sk->spine[0] : -1;
	if (gait > 0 && hips >= 0 && spine >= 0 && H9Body_Pose(hdr, gait, 0, legs))
	{
		// all that hangs on the spine stays as the sequence has it, on the gait's hips; the rest is the gait's
		const mstudiobone_t* bone = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
		bool over[H9BODY_MAXBONES];
		const float lift[3] = {legs[hips][0][3] - pose[hips][0][3], legs[hips][1][3] - pose[hips][1][3], legs[hips][2][3] - pose[hips][2][3]};
		for (int i = 0; i < hdr->numbones; i++)
		{
			over[i] = i == spine || (bone[i].parent >= 0 && bone[i].parent < i && over[bone[i].parent]);
			for (int a = 0; a < 3 && over[i]; a++)
				legs[i][a][3] = pose[i][a][3] + lift[a];
		}
		memcpy(pose, legs, sizeof(pose));
	}
	float mid[3], axis[3];
	FitBones(hdr, pose, mid, axis, s_own.radius, s_own.half);
	const float y = v_angles[YAW] * 3.14159265f / 180.0f, c = cosf(y), s = sinf(y);
	s_own.mid[0] = ent->origin[0] + mid[0] * c - mid[1] * s;
	s_own.mid[1] = ent->origin[1] + mid[0] * s + mid[1] * c;
	s_own.mid[2] = ent->origin[2] + mid[2];
	s_own.axis[0] = axis[0] * c - axis[1] * s;
	s_own.axis[1] = axis[0] * s + axis[1] * c;
	s_own.axis[2] = axis[2];
	return true;
}

// My own in first person: the shell my pose and my model's height ask for, eased as seen from the eye, and never with its surface at the eye
void PlaceOwn(Worn& w, const cl_entity_t* ent, int drawn, float now)
{
	Own& o = s_own;
	if (o.frame != drawn && !FitPose(ent))
	{
		const bool low = ent->curstate.usehull == 1;
		VectorCopy(v_origin, o.mid);
		o.mid[2] -= low ? 8.0f : 25.0f;
		o.axis[0] = o.axis[1] = 0;
		o.axis[2] = 1;
		o.radius = 25;
		o.half = low ? 26.0f : 41.0f;
	}
	if (o.frame != drawn)
		VectorCopy(ent->origin, o.base);
	const entity_state_t* legs = IEngineStudio.GetPlayerState(ent->index - 1);
	Carry(o.steady, o.base, v_angles[YAW], legs != nullptr && legs->gaitsequence != 0, now, o.mid, o.axis, o.radius, o.half);
	const float dt = now - o.at;
	const bool fresh = !o.held || dt < 0 || dt > 0.25f;
	KeepEnd(!fresh, o.axisNow, o.axis);
	const float k = fresh ? 1.0f : 1 - expf(-9.0f * dt);
	for (int a = 0; a < 3; a++)
	{
		o.rel[a] += (o.mid[a] - v_origin[a] - o.rel[a]) * k;
		o.axisNow[a] += (o.axis[a] - o.axisNow[a]) * k;
	}
	const float l = sqrtf(h9sh::Dot(o.axisNow, o.axisNow));
	for (int a = 0; a < 3; a++)
		o.axisNow[a] = l > 0.01f ? o.axisNow[a] / l : o.axis[a];
	o.radiusNow += (o.radius - o.radiusNow) * k;
	o.halfNow += (o.half - o.halfNow) * k;
	o.at = now;
	o.held = true;

	for (int a = 0; a < 3; a++)
		w.mid[a] = v_origin[a] + o.rel[a];
	VectorCopy(o.axisNow, w.axis);
	w.radius = o.radiusNow;
	w.half = o.halfNow;
	h9sh::Contain(w.mid, w.axis, w.radius, w.half, v_origin, EYE_CLEAR);
	w.yaw = v_angles[YAW];
	w.placed = true;
}
} // namespace

void H9Shielding_Body(const void* studiohdr, const float (*bones)[3][4], const float* origin)
{
	const int me = Local();
	if (studiohdr == nullptr || me == 0 || (s_worn[me].colour == 0 && s_worn[me].wasColour == 0))
		return;
	FitBones(studiohdr, bones, s_own.mid, s_own.axis, s_own.radius, s_own.half);
	const float* stands = H9Body_Origin(); // the body is drawn behind the eye: the shell stands where he does
	for (int a = 0; a < 3; a++)
	{
		s_own.mid[a] += stands[a] - origin[a];
		s_own.base[a] = stands[a];
	}
	s_own.frame = s_frame;
}

void H9Shielding_Player(int entindex, const void* studiohdr, const float (*bones)[3][4], const float* origin, float yaw, bool walks)
{
	if (entindex < 1 || entindex >= SLOTS || studiohdr == nullptr)
		return;
	Worn& w = s_worn[entindex];
	if (w.colour == 0 && (w.wasColour == 0 || w.brokeAt > 0 || Now() - w.since > h9sh::LOWER_TIME)) // the pieces stay where it broke
		return;
	FitBones(studiohdr, bones, w.mid, w.axis, w.radius, w.half);
	Carry(w.steady, origin, yaw, walks, Now(), w.mid, w.axis, w.radius, w.half);
	w.yaw = yaw;
	w.placed = true;
	w.frame = s_frame;
}

void H9Shielding_Draw()
{
	const int drawn = s_frame++;
	if (s_cvOn == nullptr || s_cvOn->value == 0)
		return;
	const float now = Now();
	const int me = Local();
	bool begun = false;
	Vector eye, forward, right, up;
	Painter painter;
	for (int i = 1; i < SLOTS; i++)
	{
		Worn& w = s_worn[i];
		if (w.colour == 0 && w.wasColour == 0)
			continue;
		const bool own = i == me && 0 == CL_IsThirdPerson() && g_iUser1 == 0;
		if (own)
		{
			if (w.brokeAt <= 0 || w.colour != 0 || now - w.brokeAt < 0.02f) // the pieces stay where it broke
				PlaceOwn(w, gEngfuncs.GetLocalPlayer(), drawn, now);
		}
		else if (w.frame != drawn && !(w.brokeAt > 0 && w.colour == 0 && w.placed))
			continue;
		h9sh::Shell s;
		if (!Make(w, now, s))
		{
			if (w.colour == 0)
				w.wasColour = 0;
			continue;
		}
		if (own)
		{
			s.strength = s_cvOwn->value < 0 ? 0 : s_cvOwn->value > 2 ? 2 : s_cvOwn->value;
			if (s.strength <= 0)
				continue;
		}
		const float d[3] = {s.mid[0] - v_origin[0], s.mid[1] - v_origin[1], s.mid[2] - v_origin[2]};
		const float far_ = sqrtf(h9sh::Dot(d, d));
		if (far_ > FAR_AWAY)
			continue;
		if (far_ > FAR_AWAY * 0.8f)
			s.strength *= (FAR_AWAY - far_) / (FAR_AWAY * 0.2f);
		s.detail = far_ < NEAR_BY ? 2 : far_ < MIDDLE ? 1 : 0;
		const cl_entity_t* ent = gEngfuncs.GetEntityByIndex(i);
		if (!own && ent != nullptr && ent->curstate.rendermode != kRenderNormal && ent->curstate.renderamt < 128 && s.broken < 0)
		{
			s.strength *= h9sh::RedAll(s); // cloaked: only a hit shows it
			if (s.strength <= 0.01f)
				continue;
		}
		if (!begun)
		{
			if (!Sprites())
				return;
			begun = true;
			// the camera that draws, not v_angles: in third person that is the way the player looks, and a camera in front of him
			// would have his shell behind the eye
			IEngineStudio.GetViewInfo(eye, up, right, forward);
			gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
			gEngfuncs.pTriAPI->CullFace(TRI_NONE);
			gEngfuncs.pTriAPI->Brightness(1);
		}
		if (!own && s.broken < 0 && h9sh::Dot(d, forward) < -s.half) // behind the eye
			continue;
		s.inside = own;
		VectorCopy(forward, s.look);
		h9sh::Draw(s, v_origin, right, up, painter);
	}
	if (begun)
	{
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
		gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
	}
}

void H9Shielding_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_shield", "1", FCVAR_ARCHIVE);         // H9: the shells of combat shielding are drawn
	s_cvOwn = CVAR_CREATE("cl_h9_shield_own", "1", FCVAR_ARCHIVE);    // H9: how strongly I see my own in first person (0 to 2)
	gEngfuncs.pfnAddCommand("cl_h9_shield_test", CmdTest);
	gEngfuncs.pfnHookUserMsg("H9Shld", MsgShield);
	s_win = H9Win_Add("shielding", h9win::PART);
	s_hud.Init();
	gHUD.AddHudElem(&s_hud);
}

void H9Shielding_VidInit()
{
	memset(s_sprite, 0, sizeof(s_sprite));
	s_spriteTry = 0;
	if (H9VidInit_Resize())
		return;
	memset(s_worn, 0, sizeof(s_worn));
	s_mineColour = s_minePoints = 0;
	s_mineMost = 1;
	s_mineBack = s_test = false;
	s_mineHit = -10;
	s_own = Own();
}
