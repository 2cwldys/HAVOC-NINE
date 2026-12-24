// ---- HAVOC 9: a player who is being healed ----------------------------------------------------------------------------------------------
// The Adventure gate's column of sparks in a light cyan stands about him (sprites/h9_heal.spr), and small red crosses come in from around
// him, rise a little and fade (sprites/h9_healcross.spr; both by modelling/make-heal-sprites.py). In his own eyes there is no column, only
// the crosses. The server says who and says it again while it goes on (H9Heal: BYTE player); from the last word on it fades out.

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
const int kShown = 12;   // at once
const int kCrosses = 12; // each
const int kFrames = 12;  // of the column
const float kStays = 0.75f, kFadeIn = 0.25f, kFadeOut = 0.6f;

float s_from[kMost + 1], s_last[kMost + 1]; // when it began, when the server last said so; 0: not healed
model_t *s_column, *s_cross;
cl_entity_t s_ent[kShown * (kCrosses + 1)];

int MsgHeal(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	const int i = READ_BYTE();
	const float now = gEngfuncs.GetClientTime();
	if (i < 1 || i > kMost)
		return 1;
	if (s_last[i] <= 0.0f || now > s_last[i] + kStays + kFadeOut || now < s_last[i])
		s_from[i] = now;
	s_last[i] = now;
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
	memset(s_from, 0, sizeof(s_from));
	memset(s_last, 0, sizeof(s_last));
}

void H9HealFx_CreateEntities()
{
	const float now = gEngfuncs.GetClientTime();
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	int n = 0, shown = 0;
	Vector view;
	gEngfuncs.GetViewAngles((float*)&view);
	const float look = view[1] * 0.0174533f;
	for (int i = 1; i <= gEngfuncs.GetMaxClients() && i <= kMost && shown < kShown && me != nullptr; i++)
	{
		if (s_last[i] <= 0.0f)
			continue;
		const float over = now - s_last[i] - kStays;
		if (over > kFadeOut || now < s_last[i])
		{
			s_last[i] = 0.0f;
			continue;
		}
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (e == nullptr || e->model == nullptr || (e->curstate.effects & EF_NODRAW) != 0 || e->curstate.messagenum != me->curstate.messagenum)
			continue;
		if (e->curstate.rendermode != kRenderNormal && e->curstate.renderamt < 120)
			continue; // a cloak is not given away
		float glow = (now - s_from[i]) / kFadeIn;
		glow = glow < 1.0f ? glow : 1.0f;
		if (over > 0.0f)
			glow *= 1.0f - over / kFadeOut;
		const bool own = i == me->index && 0 == CL_IsThirdPerson();
		shown++;

		const Vector at = own ? me->origin + Vector(0, 0, 14) : e->origin;
		if (!own)
			Put(n, Art(s_column, "sprites/h9_heal.spr"), e->origin + Vector(0, 0, 4), 0.42f, 205.0f * glow, floorf(fmodf(now * 14.0f, (float)kFrames)), kRenderTransAdd);
		for (int c = 0; c < kCrosses; c++)
		{
			const float t = Fract(now * 0.6f + c * 0.618f); // 0 far out, 1 at him
			// in his own eyes they are before him, to both sides
			const float turn = own ? look + ((c & 1) != 0 ? 1.0f : -1.0f) * (0.75f - 0.4f * t) : c * 2.4f + now * 0.7f, out = own ? 44.0f : 36.0f - 25.0f * t;
			const Vector where = at + Vector(cosf(turn) * out, sinf(turn) * out, -26.0f + 50.0f * Fract(c * 0.7549f + c * c * 0.13f) + 12.0f * t);
			Put(n, Art(s_cross, "sprites/h9_healcross.spr"), where, own ? 0.06f : 0.12f, 255.0f * glow * sinf(3.14159f * t), 0.0f, kRenderTransTexture);
		}
		if (dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0x4800 + i))
		{
			dl->origin = at;
			dl->radius = 110.0f * glow;
			dl->color.r = 70;
			dl->color.g = 190;
			dl->color.b = 210;
			dl->die = now + 0.05f;
		}
	}
}
// ---- end HAVOC 9: a player who is being healed ------------------------------------------------------------------------------------------
