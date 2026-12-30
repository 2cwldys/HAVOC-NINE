// H9 Strategy: the name plates and the commander's star (h9_stplates.h).
#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "triangleapi.h"
#include "event_api.h"
#include "pm_defs.h"
#include "pm_shared.h"
#include "player_info.h"
#include "ts_hud.h"

#include <string.h>

#include "h9_stplates.h"
#include "h9_vidinit.h"
#include "h9_stplates_v2.h"
#include "h9_cmdui_engine.h"
#include "h9_strategy_calc.h"
#include "h9_strategy_hud.h"
#include "h9_sthud.h"
#include "h9_sthud_v2.h"       // ClassName
#include "h9_commander_view.h" // H9Commander_IsUp
#include "h9_fullmap.h"
#include "h9_vehcrew.h"
#include "h9_vehicle_view.h"
#include "h9_weather.h"

extern Vector v_origin;
extern int g_iUser1, g_iUser2;

namespace
{
using h9plate::Item;

const int kCars = 64, kItems = 192;
const float kLook = 0.1f; // seconds between two looks at whether somebody is behind a wall

cvar_t* s_cvPlates; // cl_h9_st_plates

struct Seen // by entity
{
	int ent;
	float clear, at; // 0-1, and the client time it was last kept
	float next;      // when to look again
	bool open;
};
Seen s_seen[256];
int s_cars[kCars], s_nCars;
int s_aimed;
int s_cmdr;         // the side's commander as the radar's feed last named him, 0 none
float s_cmdrAt;
Item s_item[kItems];
struct Said // of a player's plate as it was last drawn: what is left of the class icon that floats over his head
{
	float left, at;
	Vector where;
};
Said s_said[MAX_PLAYERS_HUD + 1];

Seen& SeenOf(int ent, float now)
{
	Seen* old = &s_seen[0];
	for (Seen& s : s_seen)
	{
		if (s.ent == ent)
		{
			if (now < s.at || now - s.at > 1.0f) // out of view for a while: begun again
				s.clear = 0, s.next = 0;
			return s;
		}
		if (s.at < old->at)
			old = &s;
	}
	*old = Seen();
	old->ent = ent;
	old->at = now;
	return *old;
}

// Nothing solid between the eye and the point. A vehicle hides nobody (his own is round the player's eye), a building and a wall do.
bool Open(const Vector& to, int target)
{
	pmtrace_t tr;
	gEngfuncs.pEventAPI->EV_PlayerTrace((float*)&v_origin, (float*)&to, PM_GLASS_IGNORE, -1, &tr);
	if (tr.fraction >= 0.99f)
		return true;
	const int hit = gEngfuncs.pEventAPI->EV_IndexFromTrace(&tr);
	if (hit == target)
		return true;
	if (0 == tr.startsolid && (hit <= 0 || H9Veh_TitleOf(hit) == nullptr))
		return false;
	gEngfuncs.pEventAPI->EV_PlayerTrace((float*)&v_origin, (float*)&to, PM_GLASS_IGNORE | PM_STUDIO_IGNORE, -1, &tr);
	return tr.fraction >= 0.99f || tr.startsolid != 0;
}

// The commander, from the feed the server sends to his side alone.
int Commander(float now)
{
	const h9st::Model& m = H9Strategy_Model();
	if ((m.flags & h9st::FLAG_NOSTAR) != 0)
		return 0;
	int found = 0;
	for (int i = 0; i < m.nUnits; i++)
		if (m.units[i].kind == h9st::UNIT_COMMANDER && m.units[i].player > 0 && m.units[i].side == m.side)
			found = m.units[i].player;
	if (found != 0)
		s_cmdr = found, s_cmdrAt = now;
	else if (now < s_cmdrAt || now - s_cmdrAt > 1.5f)
		s_cmdr = 0;
	return s_cmdr;
}

const char* NameOf(int player)
{
	if (player < 1 || player > MAX_PLAYERS_HUD)
		return nullptr;
	gEngfuncs.pfnGetPlayerInfo(player, &g_PlayerInfoList[player]);
	const char* n = g_PlayerInfoList[player].name;
	return n && n[0] ? n : nullptr;
}

// Where it stands on the screen, how far, how clear. False: nothing of it can show.
bool Stand(Item& it, const Vector& at, float now, float dt)
{
	float screen[3];
	if (0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&at, screen) || fabsf(screen[0]) > 1.05f || fabsf(screen[1]) > 1.05f)
		return false;
	it.x = (1.0f + screen[0]) * 0.5f * ScreenWidth;
	it.y = (1.0f - screen[1]) * 0.5f * ScreenHeight;
	it.dist = (at - v_origin).Length();
	const Vector up = at + Vector(0, 0, 10);
	it.unit = 0 == gEngfuncs.pTriAPI->WorldToScreen((float*)&up, screen) ? fabsf(it.y - (1.0f - screen[1]) * 0.5f * ScreenHeight) / 10.0f : 0.0f;
	it.fog = H9Weather_FogBefore(it.dist);
	it.clear = 1.0f;
	if (h9plate::PlateAlpha(it) <= 0.0f && h9plate::StarAlpha(it) <= 0.0f && h9plate::IconAlpha(it) <= 0.0f)
		return false;
	Seen& s = SeenOf(it.id, now);
	if (now >= s.next || s.next > now + 1.0f)
	{
		s.open = Open(at, it.id);
		s.next = now + kLook + 0.02f * (it.id % 3); // not all in one frame
	}
	s.clear = h9plate::Ease(s.clear, s.open, dt);
	s.at = now;
	it.clear = s.clear;
	return s.clear > 0.0f;
}

void Man(int player, cl_entity_t* e, int cmdr, int side, int& n, float now, float dt)
{
	const char* name = NameOf(player);
	if (name == nullptr || n >= kItems)
		return;
	Item& it = s_item[n];
	memset(&it, 0, sizeof(it));
	it.id = player;
	it.plate = H9StPlates_On();
	it.aimed = player == s_aimed;
	it.star = player == cmdr;
	it.side = side;
	it.health = e->curstate.health > 100 ? 100 : (e->curstate.health < 0 ? 0 : e->curstate.health);
	Vector at = e->origin;
	at.z += e->curstate.usehull == 1 ? 30.0f : 46.0f;
	it.icon = g_PlayerExtraInfo[player].h9class;
	if (!Stand(it, at, now, dt))
		return;
	snprintf(it.name, sizeof(it.name), "%s", name);
	const int cls = h9plate::ClassOf(it.icon);
	if (it.star)
		snprintf(it.sub, sizeof(it.sub), "%s", "COMMANDER");
	else if (cls > 0)
		snprintf(it.sub, sizeof(it.sub), "%s", h9sthud::ClassName(cls));
	n++;
}

void Car(int ent, int cmdr, int side, int local, int& n, float now, float dt)
{
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(ent);
	const char* title = e ? H9Veh_TitleOf(ent) : nullptr;
	if (title == nullptr || n >= kItems || H9Veh_SeatOf(ent) >= 0 || (!H9StPlates_On() && cmdr == 0))
		return;
	Item& it = s_item[n];
	memset(&it, 0, sizeof(it));
	it.id = ent;
	it.car = true;
	it.plate = H9StPlates_On();
	it.aimed = ent == s_aimed;
	it.side = side;
	it.health = e->curstate.health > 100 ? 100 : (e->curstate.health < 0 ? 0 : e->curstate.health);
	int first = 0;
	bool ours = it.health > 0; // the server says it of the side's own alone
	for (int seat = 0; seat < 8; seat++)
	{
		const int who = H9VehCrew_Rider(ent, seat);
		if (who > 0 && !H9Factions_SameTeam(who, local))
			return;
		ours = ours || who > 0;
		it.star = it.star || (who > 0 && who == cmdr);
		if (first == 0)
			first = who;
		if (who == 0)
			continue;
		const size_t l = strlen(it.sub);
		const char* name = who > 0 ? NameOf(who) : "AI";
		snprintf(it.sub + l, sizeof(it.sub) - l, "%s%s %s", l ? " \xB7 " : "", name ? name : "", H9Veh_SeatNameOf(ent, seat));
	}
	if (!ours || (!it.plate && !it.star))
		return;
	Vector at = e->origin;
	at.z += (e->curstate.maxs[2] > 20.0f ? e->curstate.maxs[2] : 90.0f) + 24.0f;
	if (!Stand(it, at, now, dt))
		return;
	snprintf(it.name, sizeof(it.name), "%s", title);
	h9plate::Upper(it.name);
	const char* driver = first > 0 ? NameOf(first) : nullptr;
	if (driver != nullptr && !it.aimed) // the full plate says who sits where
	{
		const size_t l = strlen(it.name);
		snprintf(it.name + l, sizeof(it.name) - l, " \xB7 %s", driver);
	}
	n++;
}

class CHudH9StPlates : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		memset(s_seen, 0, sizeof(s_seen));
		for (Said& s : s_said)
			s.left = 1.0f, s.at = -1.0f;
		s_nCars = s_aimed = s_cmdr = 0;
		s_cmdrAt = 0;
		return true;
	}
	bool Draw(float flTime) override
	{
		const int cars = s_nCars;
		s_nCars = 0; // this frame's
		const int aimed = s_aimed;
		s_aimed = 0; // said again every frame the crosshair is on somebody
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		const h9st::Model& m = H9Strategy_Model();
		if (!local || !H9StHud_On() || !H9Strategy_Active() || TSHud_NoHud() || gHUD.m_iIntermission || H9Commander_IsUp() || H9FullMap_IsUp() || H9StHud_UnderBoard() || (m.side != 1 && m.side != 2))
			return true;
		const float now = gEngfuncs.GetClientTime(), dt = (float)gHUD.m_flTimeDelta;
		s_aimed = aimed;
		const int cmdr = Commander(now);
		if (!H9StPlates_On() && cmdr == 0)
			return true;
		const int self = local->index, inEye = g_iUser1 == OBS_IN_EYE ? g_iUser2 : 0;
		int n = 0;
		gEngfuncs.pEventAPI->EV_PushPMStates();
		gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
		const int max = gEngfuncs.GetMaxClients();
		for (int i = 1; i <= max && i <= MAX_PLAYERS_HUD; i++)
		{
			cl_entity_t* e = i != self && i != inEye ? gEngfuncs.GetEntityByIndex(i) : nullptr;
			if (!e || !e->player || e->curstate.messagenum != local->curstate.messagenum || (e->curstate.effects & EF_NODRAW) != 0 || e->curstate.solid == SOLID_NOT)
				continue;
			if (!H9Factions_SameTeam(i, self) || g_PlayerExtraInfo[i].dead)
				continue;
			Man(i, e, cmdr, m.side, n, now, dt);
		}
		for (int i = 0; i < cars; i++)
			Car(s_cars[i], cmdr, m.side, self, n, now, dt);
		gEngfuncs.pEventAPI->EV_PopPMStates();
		if (n > 0)
		{
			H9CmdUiBatch batch;
			h9plate::Painter p(H9CmdUi_Frame());
			p.floats = false; // HideIcon: none floats, so none is moved beside a plate
			p.Draw(s_item, n);
		}
		for (int i = 0; i < n; i++)
			if (!s_item[i].car && s_item[i].id <= MAX_PLAYERS_HUD)
			{
				Said& s = s_said[s_item[i].id];
				s.left = h9plate::FloatLeft(s_item[i]), s.at = now;
				s.where = gEngfuncs.GetEntityByIndex(s_item[i].id)->origin;
			}
		s_aimed = 0;
		return true;
	}
};
CHudH9StPlates s_Hud;
} // namespace

bool H9StPlates_On()
{
	return s_cvPlates != nullptr && s_cvPlates->value != 0 && H9StHud_On() && H9Strategy_Active();
}

void H9StPlates_NoteVehicle(const cl_entity_t* ent)
{
	for (int i = 0; i < s_nCars; i++)
		if (s_cars[i] == ent->index)
			return;
	if (s_nCars < kCars)
		s_cars[s_nCars++] = ent->index;
}

// ts_matchmode's sprite stands right over its owner. Its state names him with five bits alone (delta.lst), so of the players those fit the one
// it stands over is taken.
bool H9StPlates_HideIcon(cl_entity_t* ent, const char* modelname)
{
	if (modelname == nullptr || 0 != strcmp(modelname, H9PLATE_SPRITE))
		return false;
	// With the plates on, the side's own people have none floating, with a plate or without. The other side's are sudden death's markers: they stay.
	if (H9StPlates_On() && (int)ent->curstate.frame / h9plate::CLASS_FRAMES + 1 == H9Strategy_Model().side)
		return true;
	const float now = gEngfuncs.GetClientTime();
	const Said* his = nullptr;
	float best = 96.0f; // he runs on between two frames, no farther
	for (int i = 1; i <= MAX_PLAYERS_HUD; i++)
	{
		const Said& s = s_said[i];
		const int own = ent->curstate.owner;
		if (((i & 31) != own && (own != 31 || i < 31)) || s.at < 0 || now < s.at || now - s.at > 0.25f)
			continue;
		const float d = (ent->origin - s.where).Length2D();
		if (d < best)
			best = d, his = &s;
	}
	if (his == nullptr || his->left >= 0.99f)
		return false;
	if (his->left <= 0.02f)
		return true;
	ent->curstate.renderamt = (int)(255 * his->left);
	return false;
}

void H9StPlates_Aimed(int ent)
{
	s_aimed = ent;
}

// CHud::VidInit calls this by name (hud.cpp): it does not walk the list the H9 elements are in. Nobody's plate goes on to another map.
void H9StPlates_VidInit()
{
	if (!H9VidInit_Resize()) // a new size of the window: the same server goes on
		s_Hud.VidInit();
}

void H9StPlates_Init()
{
	s_cvPlates = CVAR_CREATE("cl_h9_st_plates", "1", FCVAR_ARCHIVE);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
