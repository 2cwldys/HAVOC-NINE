// H9: the katana's directional fight in a player's own game (h9_blade_hud.h). His direction goes to the server in his commands; an
// enemy's comes from the pose number in that player's playerclass (h9_ctxanim_kinds.h), which says nothing the pose itself does not.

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
#include "in_buttons.h"
#include "usercmd.h"
#include "player_info.h"
#include "r_studioint.h"
#include "ts_hud.h"
#include "h9_cmdui_engine.h"
#include "h9_blade_hud.h"
#include "h9_blade_marker.h"
#include "h9_stamina_bar.h"
#include "h9_ctxanim_kinds.h"
#include "h9_blade_pose.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

extern engine_studio_api_t IEngineStudio;
extern Vector v_origin;
extern int g_iTSActiveWeapon; // ts_ammo.cpp
extern Vector g_tspLocalSimVel; // view.cpp
extern bool H9Factions_SameTeam(int a, int b); // vgui_ScorePanel.cpp

using namespace h9blade;

namespace
{
const float kRest = 0.6f;     // h9_blade_rest's default; the server tells the bar again when its own pause ends
const float kStay = 0.2f;     // seconds a direction stays after the blade came down, all of the cut and a little more
const float kFade = 0.25f;    // and those it then takes to go
const float kFar = 700.0f;    // units an enemy's marker is seen
const float kReach = 320.0f;  // and those from which his cut is shown to me as coming
const int kMost = 128;

cvar_t *s_dir, *s_block, *s_mine, *s_enemy, *s_stamina;
Flick s_flick;
float s_left, s_up;           // the mouse since the last command
int s_wish, s_stunt;
float s_dt;
State s_state = Fresh();      // the newest predicted command's
float s_restUntil;

struct Seen
{
	Mark mark;
	float at; // when the direction was last said
};
Seen s_seen[kMost + 1];
Seen s_own;
struct
{
	int who;          // the nearest enemy with a katana before me, 0 none
	float yaw, pitch; // where he is, from my eye
} s_foe;

// my own view: the katana held by the fight's state (h9_blade_pose.h)
h9bp::Motion s_motion;
h9bp::ViewBlade s_viewBlade;
const void* s_viewHdr;
int s_viewLen;
float s_viewAt = -1.0f;
struct
{
	int player, dir;
	float cut;
} s_watched; // whom I watch through his eyes: his last cut

// the others' (and my own model's): their arms
struct Body
{
	h9bp::BodyMotion motion;
	float at;
};
Body s_body[kMost + 1];
struct
{
	const void* hdr;
	int length;
	h9bp::PlayerBlade blade;
} s_rigs[64]; // the player models read, the newest over the oldest
int s_rigNext;

bool On()
{
	Numbers n;
	return ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n);
}

// The server lets the directions be seen (h9_duel_indicators)
bool Marks()
{
	Numbers n;
	return ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n) && n.marks;
}

void Age(Seen& s, float now)
{
	const float d = now - s.at - kStay;
	s.mark.alpha = d < -kStay || d >= kFade ? 0.0f : (d <= 0.0f ? 1.0f : 1.0f - d / kFade);
}

// The katana, or what Adventure holds as one (msscript/src/plugin/itemmodels.cpp); which: 'v' in his own hands, 'p' in another's
bool Named(const char* model, char which, const char* const* names, int count)
{
	const char* file = strrchr(model, '/');
	file = file != nullptr ? file + 1 : model;
	for (int i = 0; i < count; i++)
		if (file[0] == which && 0 == strncmp(file + 1, names[i], strlen(names[i])))
			return true;
	return false;
}

bool Knife(const char* model, char which) // one hand's
{
	static const char* const names[] = {"_knife", "_sealknife", "_combatknife"};
	return Named(model, which, names, 3);
}

bool Blade(const char* model, char which)
{
	static const char* const names[] = {"_katana", "_machete", "_baton"};
	return Named(model, which, names, 3) || Knife(model, which);
}

const model_t* Held(const cl_entity_t* e, const entity_state_t* st)
{
	const int index = st != nullptr ? st->weaponmodel : e->curstate.weaponmodel;
	return index != 0 ? IEngineStudio.GetModelByIndex(index) : nullptr;
}

bool HoldsBlade(const cl_entity_t* e, const entity_state_t* st)
{
	const model_t* m = Held(e, st);
	return m != nullptr && Blade(m->name, 'p');
}

class CHudH9Blade : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float) override
	{
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		if (local == nullptr || TSHud_NoHud() || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL) != 0)
			return true;
		const float now = gEngfuncs.GetClientTime();
		Tube(now);
		if (!On())
			return true;
		const bool marks = Marks();
		if (marks && s_mine->value != 0.0f && Fights(g_iTSActiveWeapon) && gHUD.m_Health.m_iHealth > 0 && g_iUser1 == 0 && !gHUD.m_TSBuyMenu.IsUp())
			Mine(now);
		Others(local, now, marks);
		return true;
	}

private:
	// What is left of his stamina, at the right edge of the screen and halfway up it, on every map while he holds a katana or a knife
	static void Tube(float now)
	{
		static h9stamina::Liquid s_liquid;
		static float s_last = -1.0f, s_shown, s_yaw, s_push;
		static Vector s_vel;
		const float dt = now - s_last;
		s_last = now;
		const bool on = s_stamina->value != 0.0f && Fights(g_iTSActiveWeapon) && gHUD.m_Health.m_iHealth > 0 && g_iUser1 == 0 && !gHUD.m_TSBuyMenu.IsUp() &&
			!TSHud_RealHud() && (gHUD.m_iHideHUDDisplay & HIDEHUD_WEAPONS) == 0;
		s_shown = dt >= 0.0f && dt < 0.5f ? s_shown + (on ? dt : -dt) * 7.0f : 0.0f;
		s_shown = s_shown < 0.0f ? 0.0f : (s_shown > 1.0f ? 1.0f : s_shown);
		if (s_shown <= 0.0f)
		{
			s_liquid.Clear();
			return;
		}
		// a turn of the view and a start or a stop to a side throw it about, a jump and a landing shake it
		Vector view, fwd, right;
		gEngfuncs.GetViewAngles((float*)&view);
		gEngfuncs.pfnAngleVectors(Vector(0, view[1], 0), fwd, right, nullptr);
		const Vector vel = g_tspLocalSimVel;
		float push = 0.0f, bump = 0.0f;
		if (dt > 0.0f && dt < 0.5f && s_liquid.level >= 0.0f)
		{
			push = remainderf(view[1] - s_yaw, 360.0f) / dt / 320.0f - DotProduct(vel - s_vel, right) / dt / 2200.0f;
			bump = fabsf(vel.z - s_vel.z) > 150.0f ? 1.0f : 0.0f;
		}
		push = push < -1.0f ? -1.0f : (push > 1.0f ? 1.0f : push);
		if (dt > 0.0f)
			s_push += (push - s_push) * (1.0f - expf(-dt * 18.0f));
		s_yaw = view[1];
		s_vel = vel;
		const float value = gHUD.m_TSAmmo.Stamina();
		s_liquid.Step(dt, value, s_push, bump);
		cmdui::Ui& ui = H9CmdUi_Frame();
		const float w = ui.S(42), h = ui.S(384);
		ui.Fade(s_shown);
		h9stamina::Draw(ui, s_liquid, ScreenWidth - ui.S(28) - w, (ScreenHeight - h) * 0.5f, w, h, value <= 0.01f);
		ui.Fade(1.0f);
	}

	static void Mine(float now)
	{
		Numbers n;
		ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n);
		Mark& m = s_own.mark;
		if (s_state.phase != PHASE_IDLE)
		{
			s_own.at = now;
			m.dir = s_state.dir;
			m.guard = s_state.phase == PHASE_GUARD;
			m.charge = s_state.phase == PHASE_CHARGE ? ChargeAt(s_state.t, n) : s_state.charge * 0.01f;
		}
		Age(s_own, now);
		m.rest = 0.45f;
		cmdui::Ui& ui = H9CmdUi_Frame();
		DrawMark(ui, ScreenWidth * 0.5f, ScreenHeight * 0.5f, ui.S(40), m);
	}

	static void Others(cl_entity_t* local, float now, bool marks)
	{
		s_foe.who = 0;
		if (g_iUser1 != 0) // who looks on at others has nobody to guard against
			return;
		const int max = gEngfuncs.GetMaxClients();
		// In the Duel mode the one he fights alone (src/ts_duel.sma); elsewhere every enemy who faces him
		const bool duel = H9Blade_Duel();
		const char* only = gEngfuncs.PhysInfo_ValueForKey(H9BLADE_FOE_KEY);
		const int foe = only != nullptr ? atoi(only) : 0;
		Vector fwd, right;
		gEngfuncs.pfnAngleVectors(local->angles, fwd, right, nullptr);
		int nearest = 0;
		float least = kFar, soonest = kReach;
		int blow = 0; // whose cut is shown: the nearest one's
		Vector him;
		for (int i = 1; i <= max && i <= kMost && i <= MAX_PLAYERS_HUD; i++)
		{
			cl_entity_t* e = i != local->index && (!duel || i == foe) ? gEngfuncs.GetEntityByIndex(i) : nullptr;
			if (e == nullptr || !e->player || e->curstate.messagenum != local->curstate.messagenum || (e->curstate.effects & EF_NODRAW) != 0 ||
				e->curstate.solid == SOLID_NOT || g_PlayerExtraInfo[i].dead)
				continue;
			if (e->curstate.rendermode != kRenderNormal && e->curstate.renderamt < 128) // cloaked: nothing gives him away
				continue;
			if (gHUD.m_iTeamplay != 0 && H9Factions_SameTeam(i, local->index))
				continue;
			const entity_state_t* st = IEngineStudio.GetPlayerState(i - 1);
			if (!HoldsBlade(e, st))
				continue;
			Vector at = e->origin;
			at.z += e->curstate.usehull == 1 ? 2.0f : 12.0f;
			const float dist = (at - v_origin).Length();
			float a[3], b[3];
			const Vector side = at + right * 16.0f;
			if (dist > kFar || 0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&at, a) || 0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&side, b) ||
				fabsf(a[0]) > 1.05f || fabsf(a[1]) > 1.05f || !Open(at, i, local->index))
				continue;

			Seen& s = s_seen[i];
			Vector his;
			Vector ahead;
			gEngfuncs.pfnAngleVectors(Vector(0, e->angles[1], 0), ahead, his, nullptr);
			const Vector me = v_origin - at;
			if (!duel && ahead.x * me.x + ahead.y * me.y < 0.35f * sqrtf(me.x * me.x + me.y * me.y)) // his back or his side to me: his fight is another's
				continue;
			const bool mirrored = DotProduct(right, his) < 0.0f; // he faces me: his left is my right
			const int pose = st != nullptr ? st->playerclass : e->curstate.playerclass;
			if (pose >= H9CA_BLADE_RAISE && pose < H9CA_BLADE_END)
			{
				const bool guard = pose >= H9CA_BLADE_GUARD;
				const int dir = pose - (guard ? H9CA_BLADE_GUARD : H9CA_BLADE_RAISE) + 1;
				s.mark.dir = mirrored ? Mirror(dir) : dir;
				s.mark.guard = guard;
				s.mark.charge = 1.0f;
				s.at = now;
			}
			if (dist < least)
			{
				least = dist;
				nearest = i;
				him = at - v_origin;
			}
			Age(s, now);
			if (s_enemy->value == 0.0f || !marks)
				continue;
			if (!s.mark.guard && s.mark.alpha > 0.0f && dist < soonest)
			{
				soonest = dist;
				blow = i;
			}
			const float fade = dist > kFar * 0.7f ? (kFar - dist) / (kFar * 0.3f) : 1.0f;
			s.mark.alpha *= fade;
			s.mark.rest = 0.5f * fade;
			if (!s.mark.guard) // his cut stands around the crosshair
				continue;
			cmdui::Ui& ui = H9CmdUi_Frame();
			const float r = fabsf(b[0] - a[0]) * 0.5f * ScreenWidth;
			DrawMark(ui, (1.0f + a[0]) * 0.5f * ScreenWidth, (1.0f - a[1]) * 0.5f * ScreenHeight, fminf(fmaxf(r, ui.S(30)), ui.S(120)), s.mark);
		}
		if (blow != 0)
		{
			const Seen& s = s_seen[blow];
			Numbers n;
			ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n);
			const bool covered = s_state.phase == PHASE_GUARD && GuardStops(s_state.dir, Mirror(s.mark.dir), n.either);
			cmdui::Ui& ui = H9CmdUi_Frame();
			DrawIncoming(ui, ScreenWidth * 0.5f, ScreenHeight * 0.5f, ui.S(118), s.mark.dir, s.mark.alpha, 1.0f - soonest / kReach, covered);
		}
		s_foe.who = nearest;
		s_foe.yaw = atan2f(him.y, him.x) * 57.29578f;
		s_foe.pitch = atan2f(him.z, sqrtf(him.x * him.x + him.y * him.y)) * 57.29578f;
	}

	// Nothing solid between my eye and him
	static bool Open(const Vector& to, int target, int me)
	{
		pmtrace_t tr;
		gEngfuncs.pEventAPI->EV_PushPMStates();
		gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);
		gEngfuncs.pEventAPI->EV_SetSolidPlayers(me - 1);
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
		gEngfuncs.pEventAPI->EV_PlayerTrace((float*)&v_origin, (float*)&to, PM_GLASS_IGNORE, -1, &tr);
		const bool open = tr.fraction >= 0.99f || gEngfuncs.pEventAPI->EV_IndexFromTrace(&tr) == target;
		gEngfuncs.pEventAPI->EV_PopPMStates();
		return open;
	}
};
CHudH9Blade s_hud;
} // namespace

// h9_katana <dir|block|marker|enemymarker> <value>: the four settings, for a server's menu too (src/ts_duel.sma), whose own cl_ commands the
// engine does not take
static void CmdSet()
{
	const char* what = gEngfuncs.Cmd_Argv(1);
	cvar_t* const all[] = {s_dir, s_block, s_mine, s_enemy};
	for (cvar_t* c : all)
		if (gEngfuncs.Cmd_Argc() == 3 && 0 == strcmp(c->name + 12, what)) // after "cl_h9_blade_"
		{
			gEngfuncs.Cvar_SetValue(c->name, (float)atoi(gEngfuncs.Cmd_Argv(2)));
			return;
		}
	for (cvar_t* c : all)
		gEngfuncs.Con_Printf("%s %s\n", c->name, c->string);
}

void H9Blade_HudInit()
{
	s_dir = CVAR_CREATE("cl_h9_blade_dir", "0", FCVAR_ARCHIVE);                 // the katana's direction: 0 the way the mouse was flicked, 1 the movement keys
	s_block = CVAR_CREATE("cl_h9_blade_block", "0", FCVAR_ARCHIVE);             // the guard's: 0 as the cut's, 1 the mouse, 2 the movement keys, 3 the side a raised blade comes from, at a higher price
	s_mine = CVAR_CREATE("cl_h9_blade_marker", "1", FCVAR_ARCHIVE);             // the marker of my katana's direction at the crosshair
	s_enemy = CVAR_CREATE("cl_h9_blade_enemymarker", "1", FCVAR_ARCHIVE);       // the one on an enemy who holds a katana
	s_stamina = CVAR_CREATE("h9_duel_stamina", "1", FCVAR_ARCHIVE);             // the tube of my stamina beside the crosshair, on every map
	gEngfuncs.pfnAddCommand("h9_katana", CmdSet);
	s_hud.Init();
	gHUD.AddHudElem(&s_hud);
}

void H9Blade_HudVidInit()
{
	memset(s_seen, 0, sizeof(s_seen));
	s_own = Seen();
	s_state = Fresh();
	s_flick = Flick();
	s_foe.who = 0;
	s_restUntil = 0.0f;
	s_motion.Clear();
	s_viewHdr = nullptr;
	memset(s_body, 0, sizeof(s_body));
	for (auto& r : s_rigs)
		r.hdr = nullptr;
	s_viewAt = -1.0f;
	s_watched.player = 0;
	for (Seen& s : s_seen)
		s.at = -1.0f;
	s_own.at = -1.0f;
}

void H9Blade_Mouse(float toLeft, float up)
{
	s_left += toLeft;
	s_up += up;
}

// What is left of a turn of the view when he who is looked at moved by `his`
static float Beside(float mine, float his)
{
	if (mine * his <= 0.0f)
		return mine;
	return fabsf(his) >= fabsf(mine) ? 0.0f : mine - his;
}

int H9Blade_CreateMove(float frametime, const usercmd_s* cmd)
{
	float x = s_left, y = s_up;
	s_left = s_up = 0.0f;
	if (!Fights(g_iTSActiveWeapon) || !On())
	{
		s_flick = Flick();
		return 0;
	}
	const bool guard = (cmd->buttons & (IN_ATTACK2 | IN_RELOAD)) != 0;
	const int block = (int)s_block->value;
	if (guard && block == 3)
	{
		const Seen& s = s_seen[s_foe.who];
		const float d = gEngfuncs.GetClientTime() - s.at;
		return WISH_AUTO | (s_foe.who != 0 && !s.mark.guard && d >= 0.0f && d < kStay + 0.1f ? s.mark.dir : (int)DIR_NONE);
	}
	if (guard && block != 0 ? block == 2 : s_dir->value != 0.0f)
		return WISH_KEYS | KeysDir((cmd->buttons & IN_MOVELEFT) != 0, (cmd->buttons & IN_MOVERIGHT) != 0, (cmd->buttons & IN_FORWARD) != 0, (cmd->buttons & IN_BACK) != 0);
	// Keeping an enemy who moves in view is no flick: what he moved is taken off
	static int who;
	static float yaw, pitch;
	if (who == s_foe.who && who != 0)
	{
		x = Beside(x, remainderf(s_foe.yaw - yaw, 360.0f));
		y = Beside(y, s_foe.pitch - pitch);
	}
	who = s_foe.who;
	yaw = s_foe.yaw;
	pitch = s_foe.pitch;
	return FlickStep(s_flick, x, y, frametime, guard ? FLICK_TURN : FLICK_DEGREES, guard);
}

void H9Blade_Command(int wish, int stunt, float dt)
{
	s_wish = wish;
	s_stunt = stunt;
	s_dt = dt;
}

void H9Blade_Predicted(const State& s)
{
	s_state = s;
	if (s.phase == PHASE_CHARGE || s.phase == PHASE_STRIKE)
		s_restUntil = gEngfuncs.GetClientTime() + kRest;
}

bool H9Blade_Numbers(CBasePlayer*, Numbers& n)
{
	const char* rests = gEngfuncs.PhysInfo_ValueForKey(H9BLADE_REST_KEY);
	n.rests = rests != nullptr && rests[0] == '1';
	return ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n);
}
int H9Blade_Wish(CBasePlayer*) { return s_wish; }
int H9Blade_Stunt() { return s_stunt; }
float H9Blade_Dt() { return s_dt; }

// Whose eyes the view model is seen through
static int ViewOwner()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return g_iUser1 == OBS_IN_EYE ? g_iUser2 : (me != nullptr && g_iUser1 == 0 ? me->index : 0);
}

void H9Blade_Told(int player, int kind, int dir, bool drawn)
{
	if (player > 0 && player <= kMost && kind == H9BLADE_EV_CUT && drawn && IsDir(dir))
		s_body[player].motion.Swing(dir);
	else if (player > 0 && player <= kMost && kind == H9BLADE_EV_STOPPED)
		s_body[player].motion.cut = 0;
	if (kind == H9BLADE_EV_JOLT && player > 0 && player <= kMost)
		s_body[player].motion.Struck();
	if (player != ViewOwner())
		return;
	if (kind == H9BLADE_EV_JOLT)
		s_motion.Struck();
	else if (kind == H9BLADE_EV_STOPPED)
		s_motion.Stopped();
	else if (kind == H9BLADE_EV_CUT)
	{
		s_watched.player = player;
		s_watched.dir = dir;
		s_watched.cut = gEngfuncs.GetClientTime();
	}
}

void H9Blade_Player(int player, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw)
{
	if (player <= 0 || player > kMost || studiohdr == nullptr)
		return;
	Body& b = s_body[player];
	const entity_state_t* st = IEngineStudio.GetPlayerState(player - 1);
	int pose = st != nullptr ? st->playerclass : 0;
	// His own is not sent to him (client.cpp AddToFullPack): in third person his body holds what his prediction has
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (g_iUser1 == 0 && me != nullptr && me->index == player)
	{
		const bool held = Fights(g_iTSActiveWeapon) && IsDir(s_state.dir);
		pose = !held ? 0 : s_state.phase == PHASE_CHARGE ? H9CA_BLADE_RAISE + s_state.dir - 1 : s_state.phase == PHASE_GUARD ? H9CA_BLADE_GUARD + s_state.dir - 1 : 0;
	}
	const bool on = pose >= H9CA_BLADE_RAISE && pose < H9CA_BLADE_END;
	const float now = gEngfuncs.GetClientTime();
	const float dt = now - b.at;
	b.at = now;
	if (dt < 0.0f || dt > 0.5f) // out of sight for a while: as he is
		b.motion = h9bp::BodyMotion();
	if (!on && b.motion.q <= 0.0f && b.motion.cut == 0)
		return;
	const bool guard = pose >= H9CA_BLADE_GUARD;
	const cl_entity_t* e = gEngfuncs.GetEntityByIndex(player);
	const model_t* weapon = e != nullptr ? Held(e, st) : nullptr;
	const bool one = weapon != nullptr && Knife(weapon->name, 'p');
	if (on && one != b.motion.one)
		b.motion = h9bp::BodyMotion();
	if (on)
		b.motion.one = one;
	if (dt != 0.0f) // drawn again in the same frame (a mirror, a shadow): no time went by
		b.motion.Step(on ? pose - (guard ? H9CA_BLADE_GUARD : H9CA_BLADE_RAISE) + 1 : 0, guard, dt > 0.0f && dt <= 0.5f ? dt : 1.0f);
	int length;
	memcpy(&length, (const unsigned char*)studiohdr + 72, 4);
	const h9bp::PlayerBlade* rig = nullptr;
	for (const auto& r : s_rigs)
		if (r.hdr == studiohdr && r.length == length)
			rig = &r.blade;
	if (rig == nullptr)
	{
		auto& r = s_rigs[s_rigNext];
		s_rigNext = (s_rigNext + 1) % 64;
		r.hdr = studiohdr;
		r.length = length;
		const h9ca::File f = {(const unsigned char*)studiohdr, length};
		r.blade.Read(f);
		rig = &r.blade;
	}
	if (rig->Apply(b.motion, yaw, bones) && light != nullptr && light != bones)
		for (int i = 0; i < rig->n; i++)
			if (rig->subUpper[0][i] != 0 || rig->subUpper[1][i] != 0)
				memcpy(light[i], bones[i], sizeof(light[i]));
}

static bool ReadView(const void* studiohdr)
{
	const unsigned char* p = (const unsigned char*)studiohdr;
	int length;
	memcpy(&length, p + 72, 4);
	if (studiohdr != s_viewHdr || length != s_viewLen)
	{
		const h9ca::File f = {p, length};
		s_viewBlade.Read(f);
		s_viewHdr = studiohdr;
		s_viewLen = length;
	}
	return s_viewBlade.ok;
}

static float s_sweptUntil;

void H9Blade_Swept()
{
	s_sweptUntil = gEngfuncs.GetClientTime() + 0.9f;
	s_motion.Clear();
}

static bool Sweeps()
{
	const float now = gEngfuncs.GetClientTime();
	return now < s_sweptUntil && s_sweptUntil <= now + 0.9f;
}

// His own game brings a player's weapon back to its idle; for one who watches him nobody does, and the katana stayed at the end of the last
// cut or as it was put away: an arm across the view, or nothing in it
void H9Blade_Watched(cl_entity_t* gun)
{
	if (gun == nullptr || gun->model == nullptr || !Blade(gun->model->name, 'v') || Sweeps() || gun->curstate.sequence == 0)
		return;
	gun->curstate.sequence = 0; // idle, in all of them
	gun->curstate.framerate = 1.0f;
	gun->curstate.animtime = gEngfuncs.GetClientTime();
	gun->latched.prevsequence = 0;
	gun->latched.sequencetime = 0.0f;
}

bool H9Blade_ViewPosed()
{
	if (Sweeps())
		return false;
	const cl_entity_t* vm = gEngfuncs.GetViewModel();
	if (vm == nullptr || vm->model == nullptr || !Blade(vm->model->name, 'v'))
		return false;
	return s_viewHdr == nullptr || s_viewBlade.ok; // not drawn yet: TS's model, which can
}

void H9Blade_View(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float (*model)[4])
{
	const cl_entity_t* vm = gEngfuncs.GetViewModel();
	const int owner = ViewOwner();
	const float now = gEngfuncs.GetClientTime();
	Numbers n;
	if (studiohdr == nullptr || vm == nullptr || vm->model == nullptr || !Blade(vm->model->name, 'v') || owner == 0 ||
		!ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n) || !ReadView(studiohdr))
	{
		if (s_motion.stage != h9bp::STAGE_NONE)
			s_motion.Clear();
		s_viewAt = now;
		return;
	}
	if (Sweeps())
	{
		s_viewAt = now;
		return;
	}
	State s = Fresh();
	if (g_iUser1 == 0)
		s = Fights(g_iTSActiveWeapon) ? s_state : s;
	else
	{
		// through another's eyes: his pose, and between it and the end of his cut the cut itself
		const entity_state_t* st = IEngineStudio.GetPlayerState(owner - 1);
		const int pose = st != nullptr ? st->playerclass : 0;
		if (pose >= H9CA_BLADE_RAISE && pose < H9CA_BLADE_END)
		{
			s.phase = pose >= H9CA_BLADE_GUARD ? PHASE_GUARD : PHASE_CHARGE;
			s.dir = pose - (pose >= H9CA_BLADE_GUARD ? H9CA_BLADE_GUARD : H9CA_BLADE_RAISE) + 1;
		}
		if (s_watched.player == owner && now >= s_watched.cut && now - s_watched.cut < n.strike)
		{
			s.phase = PHASE_STRIKE;
			s.dir = s_watched.dir;
			s.t = now - s_watched.cut;
		}
	}
	const float dt = now - s_viewAt;
	s_viewAt = now;
	if (dt < 0.0f || dt > 0.5f)
		s_motion.Clear();
	s_motion.one = Knife(vm->model->name, 'v');
	if (dt > 0.0f && dt <= 0.5f)
		s_motion.Step(s, n, dt);
	if (s_motion.weight <= 0.0f)
		return;

	// into the view model's own space, posed, and back
	using namespace h9ca;
	Mat m;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m.m[i][j] = model[i][j];
	const Mat inv = T(m);
	const Vec o = V(model[0][3], model[1][3], model[2][3]);
	for (int i = 0; i < s_viewBlade.n; i++)
		Set(bones[i], inv * Rot(bones[i]), inv * (Org(bones[i]) - o));
	s_viewBlade.Apply(s_motion.now, s_motion.weight, bones);
	for (int i = 0; i < s_viewBlade.n; i++)
	{
		Set(bones[i], m * Rot(bones[i]), m * Org(bones[i]) + o);
		if (light != bones)
			memcpy(light[i], bones[i], sizeof(light[i]));
	}
}

bool H9Blade_Duel()
{
	const char* rests = gEngfuncs.PhysInfo_ValueForKey(H9BLADE_REST_KEY);
	return rests != nullptr && rests[0] != 0;
}

bool H9Blade_Dueling()
{
	const char* rests = gEngfuncs.PhysInfo_ValueForKey(H9BLADE_REST_KEY);
	return rests != nullptr && rests[0] == '0';
}

float H9Blade_Refill()
{
	Numbers n;
	if (!Fights(g_iTSActiveWeapon) || !On() || !ReadKey(gEngfuncs.PhysInfo_ValueForKey(H9BLADE_KEY), n))
		return 1.0f;
	Vector view;
	gEngfuncs.GetViewAngles((float*)&view);
	const float yaw = view.y * 0.01745329f, ahead = g_tspLocalSimVel.x * cosf(yaw) + g_tspLocalSimVel.y * sinf(yaw);
	return Refill(n, g_tspLocalSimVel.Length2D(), gEngfuncs.GetClientMaxspeed(), ahead);
}

bool H9Blade_Rests()
{
	const float now = gEngfuncs.GetClientTime();
	return Fights(g_iTSActiveWeapon) && (s_state.phase != PHASE_IDLE || (now < s_restUntil && s_restUntil <= now + kRest)) && On();
}
