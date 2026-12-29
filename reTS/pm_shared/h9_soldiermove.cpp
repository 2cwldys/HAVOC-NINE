// ---- H9 Strategy: the infantry's movement (h9_soldiermove.h) ------------------------------------------------------------------------------
#include "Platform.h"
#include "mathlib.h"
#include "cdll_dll.h"
#include "const.h"
#include "usercmd.h"
#include "in_buttons.h"
#include "pm_defs.h"
#include "pm_shared.h"
#include "pm_movevars.h"
#include "TS_pm_shared.h"
#include "h9_soldiermove.h"
#include "../common/h9_aim.h"

using namespace h9move;

Tune g_h9Move;
float g_h9MoveSpent = 0, g_h9MoveClock = 0;
int g_h9MoveBits = 0;
bool g_h9MoveDucked = false;

static Tune s_tune; // this command's

void H9Soldier_Command()
{
	s_tune = Read(pmove->PM_Info_ValueForKey(pmove->physinfo, kKey));
	if (0 != pmove->dead || 0 != pmove->spectator || pmove->iuser1 > 0)
		s_tune.on = false;
	if (!s_tune.OnFoot())
		pmove->iuser4 &= ~SPRINT;
}

bool H9Soldier_On() { return s_tune.on; }
bool H9Soldier_OnFoot() { return s_tune.OnFoot(); }
static bool Lying() { return (pmove->iuser4 & LYING) == LYING; }
bool H9Soldier_GettingUp() { return s_tune.OnFoot() && GettingUp(s_tune, Lying(), pmove->fuser3); }

static float Dt() { return pmove->cmd.msec * 0.001f * (pmove->fuser1 >= 0.1f ? pmove->fuser1 : 0.0f); }

void H9Soldier_Speed()
{
	if (!s_tune.OnFoot())
		return;
	usercmd_t& cmd = pmove->cmd;
	const bool lying = Lying();
	Keys k;
	k.run = (cmd.buttons & IN_RUN) != 0;
	k.hands = (cmd.buttons & (IN_ATTACK | IN_ATTACK2)) != 0;
	k.forward = cmd.forwardmove;
	k.side = cmd.sidemove;
	k.low = lying || H9Soldier_GettingUp() || (pmove->flags & FL_DUCKING) != 0 || (cmd.buttons & IN_DUCK) != 0;
	k.held = pmove->movetype != MOVETYPE_WALK || pmove->waterlevel >= 2 || (pmove->iuser3 & TSPM_MG42_MOUNTED) != 0 || (pmove->iuser4 & STAGGER) != 0
		|| (pmove->flags & FL_FROZEN) != 0;
	const bool sprints = Sprints(s_tune, k, (pmove->iuser4 & SPRINT) != 0, pmove->fuser2);
	pmove->iuser4 = sprints ? pmove->iuser4 | SPRINT : pmove->iuser4 & ~SPRINT;
	pmove->fuser2 = Breath(s_tune, pmove->fuser2, sprints, Dt());

	// his speed as the server gave it (his class, what he carries, a hold) is a share of the server's fastest
	const float full = pmove->movevars->maxspeed, was = pmove->maxspeed;
	if (full <= 0 || was <= 0)
		return;
	const float now = was / full * Speed(s_tune, sprints, lying, pmove->fuser3);
	cmd.forwardmove *= now / was;
	cmd.sidemove *= now / was;
	cmd.upmove *= now / was;
	pmove->maxspeed = now;
}

void H9Soldier_Stance(bool elsewhere)
{
	if (0 != pmove->runfuncs)
	{
		g_h9Move = s_tune;
		g_h9MoveSpent = pmove->fuser2;
		g_h9MoveClock = pmove->fuser3;
		g_h9MoveBits = pmove->iuser4;
		g_h9MoveDucked = (pmove->flags & FL_DUCKING) != 0;
	}
	if (!s_tune.OnFoot())
		return;
	const int pressed = pmove->cmd.buttons & ~pmove->oldbuttons;
	// attack2 held and it is not an army gun's aim: a blade on guard, whose +alt1 throws it
	const bool guard = (pmove->cmd.buttons & IN_ATTACK2) != 0 && (pmove->iuser3 & h9aim::IU3_CAN) == 0;
	Ask a;
	a.key = (pressed & IN_ALT1) != 0 && !guard;
	a.up = (pressed & (IN_JUMP | IN_DUCK)) != 0;
	a.ground = pmove->onground != -1;
	a.can = !elsewhere && pmove->movetype == MOVETYPE_WALK && pmove->waterlevel < 2 && (pmove->iuser3 & TSPM_MG42_MOUNTED) == 0 && (pmove->iuser4 & STAGGER) == 0;
	a.falls = !a.ground && pmove->velocity[2] < -200.0f;
	Lie l;
	l.lying = Lying();
	l.clock = Grid(pmove->fuser3);
	const Turn turn = Step(s_tune, l, a, Dt());
	pmove->fuser3 = Wire(l.clock);
	const float dt = Dt();
	if (turn == DOWN)
	{
		pmove->iuser4 |= LYING;
		pmove->iuser4 &= ~SPRINT;
		pmove->bInDuck = 0;
		pmove->flDuckTime = 0;
		if (pmove->usehull != 1)
		{
			TSGoDuck(); // the low hull; his eyes stay where they were and come down with the clock
			pmove->view_ofs[2] += pmove->player_mins[1][2] - pmove->player_mins[0][2];
		}
	}
	else if (turn == UP)
	{
		pmove->iuser4 &= ~LYING;
		pmove->flags |= FL_DUCKING; // he has the low hull: PM_Duck stands him up when there is room
		pmove->oldbuttons |= pmove->cmd.buttons & IN_JUMP; // this press got him up, it is no jump
	}
	if (l.lying)
	{
		pmove->cmd.upmove = 0;
		const float left = l.clock + dt;
		pmove->view_ofs[2] *= l.clock > 0 && left > 0 ? l.clock / left : 0;
	}
	else if (GettingUp(s_tune, false, l.clock))
	{
		const float left = l.clock - (PauseOf(s_tune) - kUp) + dt;
		pmove->view_ofs[2] += (VEC_DUCK_VIEW[2] - pmove->view_ofs[2]) * (left > dt ? dt / left : 1);
	}
}
