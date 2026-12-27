// ---- HAVOC 9: a player who is being healed ----------------------------------------------------------------------------------------------
// The Adventure gate's column of sparks in a light cyan stands about him (sprites/h9_heal.spr), and small red crosses come in from around
// him, rise a little and fade (sprites/h9_healcross.spr; both by modelling/make-heal-sprites.py). In his own eyes there is no column, only
// the crosses. The server says who and says it again while it goes on (H9Heal: BYTE player); from the last word on it fades out. An NPC of
// msscript's that a player treats has the same (H9Heal: BYTE 0, SHORT entity), as high as it is.

#include "hud.h"
#include "h9_vidinit.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "entity_types.h"
#include "r_efx.h"
#include "dlight.h"
#include "com_model.h"
#include "parsemsg.h"
#include "h9_healfx.h"

#include <math.h>
#include <string.h>

extern "C" int CL_IsThirdPerson();

namespace
{
const int kMost = 128;   // players
const int kNpcs = 16;    // remembered at once
const int kShown = 12;   // at once
const int kCrosses = 12; // each
const int kFrames = 12;  // of the column
const float kStays = 0.75f, kFadeIn = 0.25f, kFadeOut = 0.6f;

struct Healed
{
	int entity;
	float from, last; // when it began, when the server last said so; 0: not healed
};
Healed s_healed[kMost + 1 + kNpcs]; // a player's at his number, the NPCs after them
model_t *s_column, *s_cross;
cl_entity_t s_ent[kShown * (kCrosses + 1)];

int MsgHeal(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	int i = READ_BYTE();
	const float now = gEngfuncs.GetClientTime();
	if (i > kMost)
		return 1;
	int at = i;
	if (i == 0)
	{
		i = size >= 3 ? READ_SHORT() : 0;
		if (i <= gEngfuncs.GetMaxClients())
			return 1;
		at = kMost + 1; // its own place, else the one that is free or was told of longest ago
		for (int k = kMost + 1; k < (int)ARRAYSIZE(s_healed); k++)
		{
			if (s_healed[k].entity == i)
			{
				at = k;
				break;
			}
			if (s_healed[k].last < s_healed[at].last)
				at = k;
		}
	}
	Healed& h = s_healed[at];
	if (h.entity != i || h.last <= 0.0f || now > h.last + kStays + kFadeOut || now < h.last)
		h.from = now;
	h.entity = i;
	h.last = now;
	return 1;
}

model_t* Art(model_t*& m, const char* path)
{
	if (m == nullptr)
		m = (model_t*)gEngfuncs.GetSpritePointer(SPR_Load(path));
	return m;
}

void Put(int& n, model_t* model, const Vector& at, float scale, float amount, float frame, int mode)
{
	if (model == nullptr || amount < 1.0f || n >= (int)ARRAYSIZE(s_ent))
		return;
	cl_entity_t& e = s_ent[n];
	memset(&e, 0, sizeof(e));
	e.model = model;
	e.origin = e.curstate.origin = e.prevstate.origin = at;
	e.curstate.rendermode = mode;
	e.curstate.renderamt = (int)(amount < 255.0f ? amount : 255.0f);
	e.curstate.rendercolor.r = e.curstate.rendercolor.g = e.curstate.rendercolor.b = 255;
	e.curstate.scale = scale;
	e.curstate.frame = e.prevstate.frame = frame;
	if (gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, &e) != 0)
		n++;
}

float Fract(float x) { return x - floorf(x); }
} // namespace

void H9HealFx_Init() { gEngfuncs.pfnHookUserMsg("H9Heal", MsgHeal); }

void H9HealFx_VidInit()
{
	s_column = s_cross = nullptr;
	if (H9VidInit_Resize())
		return;
	memset(s_healed, 0, sizeof(s_healed));
}

void H9HealFx_CreateEntities()
{
	const float now = gEngfuncs.GetClientTime();
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	int n = 0, shown = 0;
	Vector view;
	gEngfuncs.GetViewAngles((float*)&view);
	const float look = view[1] * 0.0174533f;
	for (int i = 1; i < (int)ARRAYSIZE(s_healed) && shown < kShown && me != nullptr; i++)
	{
		Healed& h = s_healed[i];
		if (h.last <= 0.0f)
			continue;
		const float over = now - h.last - kStays;
		if (over > kFadeOut || now < h.last)
		{
			h.last = 0.0f;
			continue;
		}
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(h.entity);
		if (e == nullptr || e->model == nullptr || (e->curstate.effects & EF_NODRAW) != 0 || e->curstate.messagenum != me->curstate.messagenum)
			continue;
		if (e->curstate.rendermode != kRenderNormal && e->curstate.renderamt < 120)
			continue; // a cloak is not given away
		float glow = (now - h.from) / kFadeIn;
		glow = glow < 1.0f ? glow : 1.0f;
		if (over > 0.0f)
			glow *= 1.0f - over / kFadeOut;
		const bool own = i == me->index && 0 == CL_IsThirdPerson();
		shown++;

		// a player's origin is his middle; an NPC's is at its feet, and it may be any size
		Vector middle = e->origin;
		float big = 1.0f;
		if (i > kMost)
		{
			const float high = e->curstate.maxs[2] - e->curstate.mins[2];
			middle[2] += high > 8.0f ? (e->curstate.maxs[2] + e->curstate.mins[2]) * 0.5f : 36.0f;
			big = high <= 8.0f ? 1.0f : high < 36.0f ? 0.5f : high > 180.0f ? 2.5f : high / 72.0f;
		}

		const Vector at = own ? me->origin + Vector(0, 0, 14) : middle;
		if (!own)
			Put(n, Art(s_column, "sprites/h9_heal.spr"), middle + Vector(0, 0, 4.0f * big), 0.42f * big, 205.0f * glow, floorf(fmodf(now * 14.0f, (float)kFrames)), kRenderTransAdd);
		for (int c = 0; c < kCrosses; c++)
		{
			const float t = Fract(now * 0.6f + c * 0.618f); // 0 far out, 1 at him
			// in his own eyes they are before him, to both sides
			const float turn = own ? look + ((c & 1) != 0 ? 1.0f : -1.0f) * (0.75f - 0.4f * t) : c * 2.4f + now * 0.7f, out = own ? 44.0f : (36.0f - 25.0f * t) * big;
			const Vector where = at + Vector(cosf(turn) * out, sinf(turn) * out, (-26.0f + 50.0f * Fract(c * 0.7549f + c * c * 0.13f) + 12.0f * t) * big);
			Put(n, Art(s_cross, "sprites/h9_healcross.spr"), where, own ? 0.06f : 0.12f, 255.0f * glow * sinf(3.14159f * t), 0.0f, kRenderTransTexture);
		}
		if (dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0x4800 + i))
		{
			dl->origin = at;
			dl->radius = 110.0f * glow * big;
			dl->color.r = 70;
			dl->color.g = 190;
			dl->color.b = 210;
			dl->die = now + 0.05f;
		}
	}
}
// ---- end HAVOC 9: a player who is being healed ------------------------------------------------------------------------------------------
