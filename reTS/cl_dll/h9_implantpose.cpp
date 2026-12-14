// H9: the left hand's gesture when an implant is used: the engine's part. h9_implantpose_calc.h says when a use is read and which
// gesture an implant makes; h9_implantpose_table.h what each looks like; h9_ctxanim.cpp moves the arm (Mine and Others ask
// H9ImplantPose_Want, View and Player pose it).
//
// MY OWN: the server tells my game nothing but MSImp (ms/implanthud.cpp). A SHOW whose meter's effect or cooldown starts again is
// a use of that slot; FX on (my Sandevistan) is one too. Nothing is sent back: the gesture is my game's alone, in my view and on
// my model in third person.
// THE OTHERS: only MSImpGhost (h9_implantfx.cpp) says another player used something, his Sandevistan, with his entindex. Other
// implants of other players make no gesture: the server sends nothing about them.
//
// cl_h9_implantpose (1, saved; 0 = no gesture, mine or the others'); cl_h9_implantpose_test [slot 0-6 | temple | palm | fist |
// chest] [entindex]: one gesture now, mine or that player's, with no server.

#include "hud.h"
#include "cl_util.h"
#include "cl_entity.h"
#include "h9_implantpose.h"
#include "h9_implantpose_table.h"
#include "ms/implanthud.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
using namespace h9ip;

const int kSlots = 129; // as h9_ctxanim.cpp's players

cvar_t* s_cvOn;
Run s_run[kSlots];

float Now()
{
	return gEngfuncs.GetClientTime();
}

int Local()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return me != nullptr && me->index > 0 && me->index < kSlots ? me->index : 0;
}

bool On()
{
	return s_cvOn == nullptr || s_cvOn->value != 0.0f;
}

void Start(int player, int gesture)
{
	if (player > 0 && player < kSlots && On())
		s_run[player].Start(gesture, Now());
}

// MSImp SHOW, from ms/implanthud.cpp: the state before it and the one just decoded
void OnShow(const msimp::State& before, const msimp::State& after)
{
	const int slot = UsedSlot(before, after, after.at);
	if (slot >= 0)
		Start(Local(), GestureOfSlot(slot));
}

// MSImp FX, from ms/implanthud.cpp, beside h9_implantfx.cpp's own handler
void OnFx(int effect, bool on, int rate, float seconds)
{
	(void)rate;
	(void)seconds;
	if (on)
		Start(Local(), GestureOfEffect(effect));
}

void CmdTest()
{
	const int g = GestureOfArg(gEngfuncs.Cmd_Argc() > 1 ? gEngfuncs.Cmd_Argv(1) : nullptr);
	const int who = gEngfuncs.Cmd_Argc() > 2 ? atoi(gEngfuncs.Cmd_Argv(2)) : Local();
	if (g == GESTURE_NONE || who <= 0 || who >= kSlots)
	{
		gEngfuncs.Con_Printf("cl_h9_implantpose_test [slot 0-6 | temple | palm | fist | chest] [entindex]\n");
		return;
	}
	s_run[who].gesture = GESTURE_NONE; // a test always starts
	Start(who, g);
	gEngfuncs.Con_Printf("The %s gesture for player %d%s.\n", kRows[g].kind.name, who, On() ? "" : " (off: cl_h9_implantpose 0)");
}
} // namespace

void H9ImplantPose_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_implantpose", "1", FCVAR_ARCHIVE); // H9: the left hand's gesture when an implant is used, mine and the others' (0 off)
	gEngfuncs.pfnAddCommand("cl_h9_implantpose_test", CmdTest);
	MSImplantHud_SetUseListeners(OnShow, OnFx);
	H9ImplantPose_VidInit();
}

void H9ImplantPose_VidInit()
{
	for (int i = 0; i < kSlots; i++)
		s_run[i].Clear();
}

int H9ImplantPose_Want(int entindex)
{
	if (entindex <= 0 || entindex >= kSlots || !On())
		return 0;
	const Run& r = s_run[entindex];
	if (r.gesture == GESTURE_NONE)
		return 0;
	const int g = r.Wanted(Now(), kRows[r.gesture].want);
	if (g == GESTURE_NONE)
		return 0;
	if (entindex == Local() && (g_iUser1 != 0 || gHUD.m_Health.m_iHealth <= 0))
		return 0; // watching someone, or dead
	return KindOf(g);
}

void H9ImplantPose_Ghost(int ent, int effect, bool on)
{
	if (on && ent != Local())
		Start(ent, GestureOfEffect(effect));
}
