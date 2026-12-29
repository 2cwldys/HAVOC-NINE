// ---- H9 Strategy: aiming with the army guns, the client's side ---------------------------------------------------------------------------------
// h9_aimview.h is the outline, common/h9_aim.h the rules and the table.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "in_buttons.h"
#include "usercmd.h"
#include "ts_weapon_info.h"

#include "h9_aim.h"
#include "h9_aimview.h"
#include "h9_soldier_view.h"   // H9Soldier_CrossSteady
#include "h9_gunmotion.h"
#include "h9_strategy_hud.h"  // H9Strategy_OnMap
#include "h9_fieldgear.h"    // H9FieldGear_InHand
#include "h9_vehicle_view.h" // H9Veh_InSeat

#include <math.h>

bool TS_LocalAim(int& weapon, bool& can, float& speed); // hl/hl_weapons.cpp

namespace
{
const float IN_TIME = 0.17f, OUT_TIME = 0.13f; // seconds

cvar_t* s_toggle;
cvar_t* s_sens;
cvar_t* s_sway;
h9motion::State s_motion;
float s_wasView[2];
float s_at;      // 0 the hip, 1 aimed; moves evenly, Eased() is what is seen
int s_gun;       // whose numbers: the last gun aimed, until it is back at the hip
double s_time;
bool s_latch, s_wasDown;
int s_latchGun;

float Eased() { return s_at * s_at * (3 - 2 * s_at); }

bool Aims(int& weapon, bool& can, float& speed)
{
	return TS_LocalAim(weapon, can, speed) && !H9Veh_InSeat();
}
}

void H9Aim_Init()
{
	s_toggle = CVAR_CREATE("cl_h9_st_aim_toggle", "0", FCVAR_ARCHIVE); // Strategy's guns: 0 hold attack2 to aim, 1 press it to aim and again to stop
	s_sens = CVAR_CREATE("cl_h9_st_aim_sens", "1", FCVAR_ARCHIVE);     // the mouse while aiming; 1: as fast as the closer view asks for
	s_sway = CVAR_CREATE("cl_h9_st_gunsway", "1", FCVAR_ARCHIVE);      // Strategy's guns trail a turn, lean into a sidestep and dip on landing: 0 none to 1; the view itself never moves
	s_at = 0, s_time = 0, s_latch = s_wasDown = false;
}

void H9Aim_Command(usercmd_s* cmd)
{
	const bool down = (cmd->buttons & IN_ATTACK2) != 0;
	const bool press = down && !s_wasDown;
	s_wasDown = down;
	int gun = 0;
	bool can = false;
	float speed = 0;
	TS_LocalAim(gun, can, speed);
	if (!s_toggle || s_toggle->value == 0 || !can || gun != s_latchGun || H9Veh_InSeat())
		s_latch = false; // another gun, the side's tools, death, a seat: it starts from the hip again
	s_latchGun = gun;
	if (!s_toggle || s_toggle->value == 0 || !can || H9Veh_InSeat())
		return;
	if (press)
		s_latch = !s_latch;
	if ((cmd->buttons & IN_RUN) != 0 && cmd->forwardmove > 0 && !press)
		s_latch = false; // he sprints off
	if (s_latch)
		cmd->buttons |= IN_ATTACK2;
	else
		cmd->buttons &= ~IN_ATTACK2;
}

void H9Aim_Frame(double time)
{
	const float dt = (float)(time - s_time);
	s_time = time;
	int gun = 0;
	bool can = false;
	float speed = 0;
	const bool on = Aims(gun, can, speed);
	if (dt < 0 || dt > 1)
	{
		s_at = 0;
		return;
	}
	if (on)
	{
		if (gun != s_gun)
			s_at = 0;
		s_gun = gun;
		s_at = fminf(1, s_at + dt / IN_TIME);
	}
	else
		s_at = gun != s_gun ? 0 : fmaxf(0, s_at - dt / OUT_TIME); // another gun in his hands: at once
}

float H9Aim_Fov(float fov)
{
	if (s_at <= 0 || fov < 60)
		return fov;
	const float half = tanf(fov * 0.00872664626f) / h9aim::Of(s_gun).zoom;
	return h9aim::Mix(fov, atanf(half) * 114.591559f, Eased());
}

float H9Aim_MouseScale()
{
	if (s_at <= 0)
		return 1;
	const float full = s_sens ? s_sens->value / h9aim::Of(s_gun).zoom : 1;
	return h9aim::Mix(1, full < 0.05f ? 0.05f : full, Eased());
}

void H9Aim_Gun(float* origin, const float* forward, const float* right, const float* up)
{
	if (s_at <= 0)
		return;
	const h9aim::Gun& g = h9aim::Of(s_gun);
	const float k = Eased();
	for (int i = 0; i < 3; i++)
		origin[i] += k * (g.ahead * forward[i] - g.left * right[i] + g.up * up[i]);
}

// how much of the guns' own movement he wants, 0 for any weapon but the army guns and the launcher on a Strategy map
static float Sway()
{
	extern int g_iTSActiveWeapon;
	return s_sway && s_sway->value > 0 && (TS_IsArmyGun(g_iTSActiveWeapon) || (TS_IsRocketWeapon(g_iTSActiveWeapon) && H9FieldGear_InHand())) && H9Strategy_OnMap() ? s_sway->value : 0;
}

float H9Aim_Bob() { return h9motion::Bob(s_at <= 0 ? 0 : Eased(), Sway()); }

void H9Aim_Motion(float* origin, float* angles, const float* forward, const float* right, const float* up, const float* view, const float* velocity, bool ground, float dt)
{
	const float share = Sway();
	float yaw = view[1] - s_wasView[1], pitch = view[0] - s_wasView[0];
	yaw -= 360 * floorf((yaw + 180) / 360);
	pitch -= 360 * floorf((pitch + 180) / 360);
	s_wasView[0] = view[0], s_wasView[1] = view[1];
	if (share <= 0)
	{
		s_motion = h9motion::State();
		return;
	}
	const float side = velocity[0] * right[0] + velocity[1] * right[1] + velocity[2] * right[2];
	const h9motion::Shown m = h9motion::Step(s_motion, dt, yaw, -pitch, side, velocity[2], ground, s_at <= 0 ? 0 : Eased(), share);
	for (int i = 0; i < 3; i++)
		origin[i] += m.right * right[i] + m.up * up[i];
	angles[0] += m.pitch; // the gun's pitch is up, the view's down
	angles[1] += m.yaw;
	angles[2] += m.roll;
}

float H9Aim_Calm() { return s_at <= 0 ? 0 : h9aim::Of(s_gun).calm * Eased(); }

float H9Aim_Cross(int weapon)
{
	int gun = 0;
	bool can = false;
	float speed = 0;
	TS_LocalAim(gun, can, speed);
	if (!can || gun != weapon)
		return 0;
	const float base = get_weapon_info((tsweapon_t)weapon)->flSpread;
	return h9aim::Cone(h9aim::Of(weapon), base, speed, s_gun == weapon ? Eased() : 0) * H9Soldier_CrossSteady(speed) - base;
}
