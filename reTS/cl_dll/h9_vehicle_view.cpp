// ---- H9 Strategy: the client's half of the ground vehicles ---------------------------------------------------------------------------
// h9_vehicle_view.h is the outline. The server (dlls/h9_vehicle.cpp) sends H9Veh when this player takes a seat, changes seat or leaves,
// and H9VehHud to the crew while something on it changes; dlls/h9_vehicle_calc.h (shared, tested by dlls/tests/vehicle_test.cpp) has the
// type table, the seat's eye and the frames. The view comes from the vehicle's entity as the engine draws it this frame, with the
// player's own view angles: the mouse turns the view at once, and the turret follows on the server at its traverse rate.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "event_api.h"
#include "r_efx.h"
#include "pm_defs.h"
#include "ref_params.h"
#include "keydefs.h"
#include "parsemsg.h"
#include "h9_vehicle_calc.h"
#include "h9_vehicle_view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
using namespace h9veh;

const float CHASE_UP = 40.0f;        // the chase camera's look point over the hull's middle
const float CHASE_BACK = 1.6f;       // and its distance, in hull lengths
const int FX_MAX = 48;               // vehicles in view at once that get exhaust and dust
const float EXHAUST_GAP = 0.22f;     // seconds between two puffs of one exhaust
const float DUST_GAP = 0.09f;        // and two clouds of dust
const float DUST_SPEED = 90.0f;      // the least speed that raises dust

cvar_t* s_cvChase;
cvar_t* s_cvHud;
cvar_t* s_cvFx;
bool s_bInited;

struct Seated
{
	int seat = -1; // -1: in no seat
	int ent = 0;
	int type = 0;
	int side = 0;
	float hullMax = 1;
	float armourMax[FACE_COUNT] = {};
	// H9VehHud
	unsigned occupied = 0;
	float hull = 0;
	float armour[FACE_COUNT] = {};
	int ready[2] = {0, 0};
	int flags = 0;
	int speed = 0;
	float aim[3] = {0, 0, 0};
	bool hasHud = false;
};
Seated s_s;
int s_iSmoke, s_iDust;
bool s_bSprites;

struct FxState
{
	int ent;
	float nextExhaust, nextDust;
	float lastSeen;
};
FxState s_fx[FX_MAX];

float Value(cvar_t* cv, float fallback) { return cv ? cv->value : fallback; }

void Out()
{
	s_s = Seated();
}

int MsgVeh(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int seat = READ_BYTE();
	const int ent = READ_SHORT();
	const int type = READ_BYTE();
	const int side = READ_BYTE();
	const float hullMax = (float)READ_SHORT();
	float armour[FACE_COUNT];
	for (float& a : armour)
		a = (float)READ_SHORT();
	if (seat == 255 || type <= TYPE_NONE || type >= TYPE_COUNT || seat >= TypeOf(type).nSeats)
	{
		Out();
		return 1;
	}
	const bool same = s_s.seat >= 0 && s_s.ent == ent;
	s_s.seat = seat;
	s_s.ent = ent;
	s_s.type = type;
	s_s.side = side;
	s_s.hullMax = hullMax > 0 ? hullMax : 1;
	for (int i = 0; i < FACE_COUNT; i++)
		s_s.armourMax[i] = armour[i] > 0 ? armour[i] : 0;
	if (!same)
		s_s.hasHud = false;
	return 1;
}

int MsgHud(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int ent = READ_SHORT();
	if (s_s.seat < 0 || ent != s_s.ent)
		return 1;
	s_s.occupied = (unsigned)READ_BYTE();
	s_s.hull = (float)READ_SHORT();
	for (float& a : s_s.armour)
		a = (float)READ_SHORT();
	s_s.ready[0] = READ_BYTE();
	s_s.ready[1] = READ_BYTE();
	s_s.flags = READ_BYTE();
	s_s.speed = READ_SHORT();
	for (float& a : s_s.aim)
		a = (float)READ_SHORT();
	s_s.hasHud = true;
	return 1;
}

void CmdCamera()
{
	if (s_cvChase)
		gEngfuncs.Cvar_SetValue("cl_h9_veh_chase", s_cvChase->value != 0 ? 0.0f : 1.0f);
}

// The vehicle's entity when the engine has it this frame.
cl_entity_t* VehicleEntity()
{
	if (s_s.seat < 0 || s_s.ent <= 0)
		return nullptr;
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(s_s.ent);
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!e || !e->model || !me || e->curstate.messagenum != me->curstate.messagenum)
		return nullptr;
	return e;
}

// The turret's yaw and the gun's elevation from the entity's controllers (the server's SetBoneController: 0 is -180..180; 1 runs the
// gun's limits, low to high, whichever way the model writes them).
void TurretOf(const cl_entity_t* e, const Type& t, float& yaw, float& pitch)
{
	yaw = e->curstate.controller[0] / 255.0f * 360.0f - 180.0f;
	pitch = t.gunMin + e->curstate.controller[1] / 255.0f * (t.gunMax - t.gunMin);
}

void LoadSprites()
{
	if (s_bSprites)
		return;
	s_bSprites = true;
	s_iSmoke = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/black_smoke1.spr");
	if (!s_iSmoke)
		s_iSmoke = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/steam1.spr");
	s_iDust = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/steam1.spr");
	if (!s_iDust)
		s_iDust = s_iSmoke;
}

void Puff(const V3& at, int sprite, float scale, float alpha, float life, float rise)
{
	if (!sprite)
		return;
	float pos[3] = {at.x, at.y, at.z};
	const float dir[3] = {gEngfuncs.pfnRandomFloat(-8, 8), gEngfuncs.pfnRandomFloat(-8, 8), rise};
	TEMPENTITY* t = gEngfuncs.pEfxAPI->R_TempSprite(pos, dir, scale, sprite, kRenderTransAlpha, kRenderFxNone, alpha, life, FTENT_FADEOUT);
	if (t)
	{
		t->entity.curstate.framerate = 10;
		t->entity.angles[2] = gEngfuncs.pfnRandomFloat(0.0f, 360.0f);
	}
}

// ---- the crew's HUD ---------------------------------------------------------------------------------------------------------------

void Bar(int x, int y, int w, int h, float share, int r, int g, int b)
{
	share = Clamp(share, 0, 1);
	FillRGBA(x, y, w, h, 0, 0, 0, 120);
	if (share > 0)
		FillRGBA(x + 1, y + 1, (int)((w - 2) * share), h - 2, r, g, b, 200);
}

void FacingColour(float share, int& r, int& g, int& b)
{
	r = share < 0.5f ? 255 : (int)(255 * (1 - share) * 2);
	g = share > 0.5f ? 220 : (int)(220 * share * 2);
	b = 40;
}

} // namespace

class CHudH9Vehicle : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float flTime) override
	{
		if (s_s.seat < 0 || Value(s_cvHud, 1) == 0)
			return true;
		cl_entity_t* e = VehicleEntity();
		if (!e)
			return true;
		const Type& t = TypeOf(s_s.type);
		const Seat& me = t.seats[s_s.seat];
		const int W = ScreenWidth, H = ScreenHeight;
		const int line = gHUD.m_iFontHeight > 0 ? gHUD.m_iFontHeight : 14;
		int w[2];
		SeatWeapons(t, s_s.occupied | (1u << s_s.seat), s_s.seat, w);
		const bool armed = w[0] >= 0 || w[1] >= 0;

		// the crosshair, and where the turret's gun points while he lays it
		if (armed)
		{
			const int cx = W / 2, cy = H / 2;
			FillRGBA(cx - 9, cy, 6, 1, 230, 230, 230, 220);
			FillRGBA(cx + 4, cy, 6, 1, 230, 230, 230, 220);
			FillRGBA(cx, cy - 9, 1, 6, 230, 230, 230, 220);
			FillRGBA(cx, cy + 4, 1, 6, 230, 230, 230, 220);
			if ((s_s.flags & VHUD_TURRET) && s_s.hasHud)
			{
				float scr[3];
				if (0 == gEngfuncs.pTriAPI->WorldToScreen(s_s.aim, scr))
				{
					const int gx = (int)((1.0f + scr[0]) * W / 2), gy = (int)((1.0f - scr[1]) * H / 2);
					const bool on = abs(gx - cx) < 6 && abs(gy - cy) < 6;
					const int r = on ? 90 : 255, g = on ? 255 : 170, b = on ? 90 : 40;
					FillRGBA(gx - 7, gy - 7, 14, 2, r, g, b, 220);
					FillRGBA(gx - 7, gy + 5, 14, 2, r, g, b, 220);
					FillRGBA(gx - 7, gy - 5, 2, 10, r, g, b, 220);
					FillRGBA(gx + 5, gy - 5, 2, 10, r, g, b, 220);
				}
			}
		}

		// the panel: bottom left, over where TS's health would be
		const int pw = 300, x = 24;
		int y = H - 24 - line * (5 + t.nSeats / 2 + 1);
		FillRGBA(x - 8, y - 6, pw + 16, H - y - 12, 0, 0, 0, 90);
		char text[160];
		snprintf(text, sizeof(text), "%s - %s", t.title, me.name);
		gHUD.DrawHudString(x, y, x + pw, text, 255, 230, 160);
		y += line + 2;
		if (s_s.hasHud)
		{
			const float hullShare = s_s.hull / (s_s.hullMax > 0 ? s_s.hullMax : 1);
			int r, g, b;
			FacingColour(hullShare, r, g, b);
			snprintf(text, sizeof(text), "Hull %d / %d", (int)s_s.hull, (int)s_s.hullMax);
			gHUD.DrawHudString(x, y, x + pw, text, 230, 230, 230);
			Bar(x + 150, y + 2, 140, line - 4, hullShare, r, g, b);
			y += line + 2;
			// the armour, a facing each
			static const char* const names[FACE_COUNT] = {"F", "L", "R", "Rear"};
			int ax = x;
			for (int i = 0; i < FACE_COUNT; i++)
			{
				const float share = s_s.armourMax[i] > 0 ? s_s.armour[i] / s_s.armourMax[i] : 0;
				FacingColour(share, r, g, b);
				snprintf(text, sizeof(text), "%s %d", names[i], (int)s_s.armour[i]);
				gHUD.DrawHudString(ax, y, ax + 74, text, r, g, b);
				ax += 74;
			}
			y += line + 2;
			// the guns
			for (int k = 0; k < 2; k++)
			{
				if (w[k] < 0)
					continue;
				const bool ready = s_s.ready[k] >= 255;
				snprintf(text, sizeof(text), "%s %s", k == 0 ? "[attack]" : "[attack2]", t.weapons[w[k]].name);
				gHUD.DrawHudString(x, y, x + pw, text, ready ? 160 : 255, ready ? 255 : 170, ready ? 160 : 60);
				Bar(x + 220, y + 2, 70, line - 4, s_s.ready[k] / 255.0f, ready ? 120 : 255, ready ? 230 : 170, 60);
				y += line + 2;
			}
			if (me.role == ROLE_DRIVER)
			{
				snprintf(text, sizeof(text), "Speed %d%s", abs(s_s.speed), (s_s.flags & VHUD_DEPLOYED) ? "  (deployed)" : "");
				gHUD.DrawHudString(x, y, x + pw, text, 200, 200, 200);
				y += line + 2;
			}
		}
		// the seats: 1..8, his own marked, the taken ones dim
		int sx = x;
		for (int i = 0; i < t.nSeats; i++)
		{
			const bool mine = i == s_s.seat, taken = !mine && SeatTaken(s_s.occupied, i);
			snprintf(text, sizeof(text), "%d %s", i + 1, t.seats[i].role == ROLE_PASSENGER ? "Pass." : t.seats[i].name);
			if (sx + 74 > x + pw)
			{
				sx = x;
				y += line + 1;
			}
			gHUD.DrawHudString(sx, y, sx + 74, text, mine ? 255 : (taken ? 110 : 200), mine ? 230 : (taken ? 110 : 200), mine ? 120 : (taken ? 110 : 200));
			sx += 74;
		}
		y += line + 2;
		gHUD.DrawHudString(x, y, x + pw, "1-8 seat   use: out   R: camera", 150, 150, 150);
		return true;
	}
};

namespace
{
CHudH9Vehicle s_Hud;
}

void H9Veh_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvChase = CVAR_CREATE("cl_h9_veh_chase", "0", FCVAR_ARCHIVE); // Strategy's vehicles: 0 the view from the seat's eye, 1 from behind the vehicle
	s_cvHud = CVAR_CREATE("cl_h9_veh_hud", "1", FCVAR_ARCHIVE);     // Strategy's vehicles: 1 the crew's HUD (hull, armour, guns, seats), 0 none
	s_cvFx = CVAR_CREATE("cl_h9_veh_fx", "1", FCVAR_ARCHIVE);       // Strategy's vehicles: 1 exhaust and dust from every vehicle in view, 0 none
	gEngfuncs.pfnHookUserMsg("H9Veh", MsgVeh);
	gEngfuncs.pfnHookUserMsg("H9VehHud", MsgHud);
	gEngfuncs.pfnAddCommand("h9_veh_camera", CmdCamera);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Veh_VidInit()
{
	Out();
	s_bSprites = false;
	memset(s_fx, 0, sizeof(s_fx));
}

bool H9Veh_InSeat()
{
	return s_bInited && s_s.seat >= 0;
}

void H9Veh_ApplyCamera(struct ref_params_s* pparams)
{
	if (!H9Veh_InSeat())
		return;
	cl_entity_t* e = VehicleEntity();
	if (!e)
		return;
	const Type& t = TypeOf(s_s.type);
	float yaw, pitch;
	TurretOf(e, t, yaw, pitch);
	const V3 origin = Make(e->origin[0], e->origin[1], e->origin[2]);
	V3 eye;
	if (Value(s_cvChase, 0) != 0)
	{
		// behind the vehicle along his own view, kept out of walls
		const V3 centre = ToWorld(origin, e->angles[0], e->angles[1], e->angles[2], Make(0, 0, t.height * 0.6f + CHASE_UP));
		float f[3], r[3], u[3];
		gEngfuncs.pfnAngleVectors(pparams->cl_viewangles, f, r, u);
		V3 want = Make(centre.x - f[0] * t.length * CHASE_BACK, centre.y - f[1] * t.length * CHASE_BACK, centre.z - f[2] * t.length * CHASE_BACK);
		pmtrace_t tr;
		float a[3] = {centre.x, centre.y, centre.z}, b[3] = {want.x, want.y, want.z};
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
		gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
		const float frac = tr.fraction < 1.0f ? (tr.fraction > 0.1f ? tr.fraction - 0.05f : 0.05f) : 1.0f;
		eye = Make(centre.x + (want.x - centre.x) * frac, centre.y + (want.y - centre.y) * frac, centre.z + (want.z - centre.z) * frac);
	}
	else
		eye = ToWorld(origin, e->angles[0], e->angles[1], e->angles[2], SeatEye(t, s_s.seat, yaw, pitch));
	pparams->vieworg[0] = eye.x;
	pparams->vieworg[1] = eye.y;
	pparams->vieworg[2] = eye.z;
	for (int i = 0; i < 3; i++)
		pparams->viewangles[i] = pparams->cl_viewangles[i];
	gEngfuncs.V_ApplyShake(pparams->vieworg, pparams->viewangles, 1.0f); // the cannon's and the blasts' shake
}

bool H9Veh_TakesSlot(int slot)
{
	if (!H9Veh_InSeat())
		return false;
	if (slot >= 1 && slot <= MAX_VEH_SEATS)
	{
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "h9_veh_seat %d", slot);
		ServerCmd(cmd);
	}
	return true; // no weapon bar in a vehicle
}

bool H9Veh_KeyInput(bool down, int keynum, const char* binding)
{
	if (!H9Veh_InSeat() || gEngfuncs.Con_IsVisible() || !binding)
		return false;
	if (0 == strcmp(binding, "+reload"))
	{
		if (down)
			CmdCamera();
		return true;
	}
	return false;
}

void H9Veh_NoteEntity(struct cl_entity_s* ent, const char* modelname)
{
	if (!ent || !modelname || Value(s_cvFx, 1) == 0 || ent->index <= 0)
		return;
	if (0 != strncmp(modelname, "models/h9/strategy/st_", 22))
		return;
	int type = TYPE_NONE;
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
		if (0 == strcmp(modelname, TypeOf(i).model))
			type = i;
	if (type == TYPE_NONE)
		return; // a building, a wreck: no engine
	LoadSprites();
	const float now = gEngfuncs.GetClientTime();
	FxState* fx = nullptr;
	FxState* oldest = &s_fx[0];
	for (FxState& f : s_fx)
	{
		if (f.ent == ent->index)
			fx = &f;
		if (f.lastSeen < oldest->lastSeen)
			oldest = &f;
	}
	if (!fx)
	{
		fx = oldest;
		fx->ent = ent->index;
		fx->nextExhaust = fx->nextDust = now;
	}
	fx->lastSeen = now;
	// the speed from the last two positions the server sent
	const int cp = ent->current_position & HISTORY_MASK, pp = (cp + HISTORY_MAX - 1) & HISTORY_MASK;
	const float at = ent->ph[cp].animtime - ent->ph[pp].animtime;
	float speed = 0;
	if (at > 0.0001f)
	{
		const float dx = ent->ph[cp].origin[0] - ent->ph[pp].origin[0], dy = ent->ph[cp].origin[1] - ent->ph[pp].origin[1];
		speed = sqrtf(dx * dx + dy * dy) / at;
	}
	const bool running = ent->curstate.framerate != 0 || speed > 5; // an empty vehicle's engine is off (its idle stands still)
	const Type& t = TypeOf(type);
	const V3 origin = Make(ent->origin[0], ent->origin[1], ent->origin[2]);
	if (running && now >= fx->nextExhaust)
	{
		fx->nextExhaust = now + EXHAUST_GAP * (speed > 200 ? 0.6f : 1.0f);
		// the exhausts are attachments 1 (and 2 on the tank), where the renderer left them; else the rear deck
		for (int a = 1; a <= (type == TYPE_TANK ? 2 : 1); a++)
		{
			V3 p = Make(ent->attachment[a][0], ent->attachment[a][1], ent->attachment[a][2]);
			if (Len(Sub(p, origin)) > t.length || Len(p) < 1)
				p = ToWorld(origin, ent->angles[0], ent->angles[1], ent->angles[2], Make(-t.length / 2, 0, t.height * 0.6f));
			Puff(p, s_iSmoke, gEngfuncs.pfnRandomFloat(0.25f, 0.4f), 0.35f, 1.2f, 35);
		}
	}
	if (speed > DUST_SPEED && now >= fx->nextDust)
	{
		fx->nextDust = now + DUST_GAP;
		float along[4], across[4];
		GroundPoints(t, along, across);
		const int i = gEngfuncs.pfnRandomLong(2, 3); // a rear wheel or the tracks' rear ends
		const V3 p = ToWorld(origin, ent->angles[0], ent->angles[1], ent->angles[2], Make(along[i] - 10, across[i], 6));
		Puff(p, s_iDust, Clamp(0.3f + speed / 1200.0f, 0.3f, 0.8f), Clamp(speed / 900.0f, 0.12f, 0.4f), 1.4f, 20);
	}
}
