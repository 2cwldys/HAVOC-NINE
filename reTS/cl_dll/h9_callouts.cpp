// ---- H9 Strategy: the side's voice on the radio, h9_callouts.h -------------------------------------------------------------------------------

#include "hud.h"
#include "cl_util.h"
#include "cl_entity.h"
#include "event_api.h"
#include "parsemsg.h"

#include "h9_callouts.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap

#include <stdio.h>

extern Vector v_origin; // view.cpp: where the listener is

namespace
{
const int OP_CALLOUT = 19;
const int VOICES = 2;
const int LETTERS = 12;   // zones A to L are said by name, a farther one is "a zone"
const int CHANNEL = 612;  // the radio's own: a line ends the one before it and nothing else

struct Line
{
	const char* name;
	int variants;
	bool letters;
};
// by event (the server's st_callouts.inc ST_CO_*)
const Line LINES[] = {
	{"", 0, false},
	{"victory", 1, false},
	{"defeat", 1, false},
	{"edge", 1, false},
	{"base", 2, false},
	{"lost", 1, true},
	{"low", 1, false},
	{"armour", 2, false},
	{"taken", 1, true},
	{"foelow", 1, false},
};
const int EVENTS = sizeof(LINES) / sizeof(LINES[0]) - 1;

cvar_t* s_cv;
} // namespace

void H9Callouts_Init()
{
	s_cv = CVAR_CREATE("cl_h9_st_callouts", "0.8", FCVAR_ARCHIVE); // Strategy: the side's voice on the radio; its volume, 0 off
}

bool H9Callouts_Msg(int op, void* buf, int size)
{
	if (op != OP_CALLOUT)
		return false;
	BEGIN_READ(buf, size);
	READ_BYTE();
	const int voice = READ_BYTE(), event = READ_BYTE(), letter = READ_BYTE();
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!READ_OK() || !me || !s_cv || s_cv->value <= 0 || !H9Strategy_OnMap() || voice < 1 || voice > VOICES || event < 1 || event > EVENTS)
		return true;
	const Line& line = LINES[event];
	char file[64];
	if (line.letters && letter >= 1 && letter <= LETTERS)
		snprintf(file, sizeof(file), "h9/strategy/radio/%d_%s_%c.wav", voice, line.name, 'a' + letter - 1);
	else
		snprintf(file, sizeof(file), "h9/strategy/radio/%d_%s%d.wav", voice, line.name, (int)gEngfuncs.pfnRandomLong(1, line.variants));
	// no attenuation: in the middle of the head, wherever the view is
	gEngfuncs.pEventAPI->EV_PlaySound(me->index, v_origin, CHANNEL, file, s_cv->value > 1 ? 1 : s_cv->value, ATTN_NONE, 0, PITCH_NORM);
	return true;
}
// ---- end H9 Strategy: the side's voice on the radio ------------------------------------------------------------------------------------------
