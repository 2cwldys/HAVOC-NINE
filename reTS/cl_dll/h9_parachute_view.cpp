// ---- H9 Strategy: the parachute as the games draw it (h9_parachute_view.h) ------------------------------------------------------------------
// models/h9/strategy/st_parachute.mdl: its origin is his back; sequences 0 open, 1 idle, 2 close; skins 0 pale, 1 and 2 the stock sides'.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "entity_types.h"
#include "parsemsg.h"
#include "r_studioint.h"

#include "h9_cmdui_engine.h" // H9CmdUi_Frame, H9CmdUi_On
#include "h9_parachute_view.h"
#include "h9_strategy_calc.h"
#include "h9_strategy_hud.h"
#include "../dlls/h9_parachute.h"
#include "../pm_shared/h9_parachute.h"

#include <string.h>

namespace
{
const int kMost = 128;
const char* const kModel = "models/h9/strategy/st_parachute.mdl";
const float kBack[3] = {-9, 0, 12}; // from the player's origin, turned with him
const float kOpening = 0.5f, kClosing = 0.43f;
const float kStale = 3.0f; // the server repeats an open one every second to those who can see it
const int kSkins = 2;      // sides with a skin of their own

struct Canopy
{
	bool open = false, drawn = false;
	float told = 0, since = 0; // the last word of it; when it opened or closed
	cl_entity_t ent;
};
Canopy s_canopy[kMost + 1];
struct model_s* s_model = nullptr;
int s_index = 0;
float s_retry = 0;

int MsgPara(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	const int i = READ_BYTE();
	const bool open = READ_BYTE() != 0;
	if (i < 1 || i > kMost)
		return 1;
	s_canopy[i].open = open;
	s_canopy[i].told = gEngfuncs.GetClientTime();
	return 1;
}

bool Model(float now)
{
	if (s_model)
		return true;
	if (now < s_retry && now > s_retry - 6.0f)
		return false;
	s_model = gEngfuncs.CL_LoadModel(kModel, &s_index);
	s_retry = now + 5.0f;
	return s_model != nullptr;
}
} // namespace

void H9Para_ViewInit() { gEngfuncs.pfnHookUserMsg("H9Para", MsgPara); }

void H9Para_ViewVidInit()
{
	for (Canopy& c : s_canopy)
		c = Canopy();
	s_model = nullptr;
	s_retry = 0;
	g_h9ParaMay = g_h9ParaOpen = false;
}

void H9Para_CreateEntities()
{
	const float now = gEngfuncs.GetClientTime();
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me == nullptr)
		return;
	const int most = gEngfuncs.GetMaxClients() < kMost ? gEngfuncs.GetMaxClients() : kMost;
	for (int i = 1; i <= most; i++)
	{
		Canopy& c = s_canopy[i];
		bool open = c.open && now - c.told < kStale && now >= c.told - 1.0f;
		if (i == me->index && g_iUser1 == 0)
			open = g_h9ParaOpen; // his own: at once, as his movement runs it
		if (open != c.drawn)
			c.drawn = open, c.since = now;
		if (c.since > now)
			c.since = now - 10.0f;
		const float t = now - c.since;
		if (!open && (c.since == 0 || t >= kClosing))
			continue;
		const cl_entity_t* p = gEngfuncs.GetEntityByIndex(i);
		if (p == nullptr || p->player == 0 || p->curstate.messagenum < me->curstate.messagenum || (p->curstate.effects & EF_NODRAW) != 0 || !Model(now))
			continue;
		const int side = i <= MAX_PLAYERS_HUD ? g_PlayerExtraInfo[i].teamnumber : 0;
		const int seq = !open ? 2 : (t < kOpening ? 0 : 1);
		cl_entity_t& e = c.ent;
		memset(&e, 0, sizeof(e));
		e.model = s_model;
		Vector angles(0, i == me->index && g_iUser1 == 0 ? p->curstate.angles[1] : p->angles[1], 0), f, r, u;
		AngleVectors(angles, f, r, u);
		for (int j = 0; j < 3; j++)
		{
			e.origin[j] = e.curstate.origin[j] = p->origin[j] + f[j] * kBack[0] + u[j] * kBack[2];
			e.angles[j] = e.curstate.angles[j] = angles[j];
		}
		e.curstate.modelindex = s_index;
		e.curstate.skin = side >= 1 && side <= kSkins ? side : 0;
		e.curstate.sequence = seq;
		e.curstate.animtime = seq == 1 ? c.since + kOpening : c.since;
		e.curstate.framerate = 1.0f;
		e.curstate.scale = 1.0f;
		e.curstate.renderamt = 255;
		e.curstate.team = side;
		e.baseline = e.prevstate = e.curstate;
		e.latched.prevsequence = seq;
		if (gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, &e) == 0)
			return;
	}
}

void H9Para_Tint(const cl_entity_t* ent, alight_s* lighting)
{
	const char* p = (const char*)ent;
	if (p < (const char*)s_canopy || p >= (const char*)(s_canopy + kMost + 1) || ent->curstate.skin != 0 || ent->curstate.team == 0)
		return;
	const h9st::Rgb c = h9st::SideColour(ent->curstate.team);
	const float k[3] = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f};
	for (int i = 0; i < 3; i++)
		lighting->color[i] *= k[i];
}

void H9Para_DrawScreen()
{
	if (!g_h9ParaMay || g_h9ParaOpen || g_iUser1 != 0 || !H9Strategy_OnMap())
		return;
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding("+jump") : nullptr;
	char key[24], text[64];
	snprintf(key, sizeof(key), "%s", k != nullptr && k[0] != 0 && k[0] != '<' ? k : "SPACE");
	for (char* s = key; *s; s++)
		*s = (char)toupper((unsigned char)*s);
	snprintf(text, sizeof(text), "Hold %s: parachute", key);
	const int x = ScreenWidth / 2, y = ScreenHeight * 62 / 100;
	if (H9CmdUi_On())
		H9CmdUi_Frame().Text((float)x, (float)y, text, cmdui::F_BODY, 26, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
	else
		gHUD.DrawHudString(x - (int)strlen(text) * 4, y, ScreenWidth, text, 255, 255, 255);
}

// ts_gun.cpp in client.dll: his own shots' spread (the server's is dlls/h9_parachute.cpp)
float H9Para_Spread(CBasePlayer*) { return g_h9ParaOpen ? h9para::kSpread : 1.0f; }
