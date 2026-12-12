// H9: the quick throw's view. The key J (ms_ability grenade) throws a grenade while the weapon stays in the hands (the server's
// dlls/h9_quickthrow.cpp). The server sends H9QThrow to a game that says _h9qt 1: the weapon stays raised and ready, and the left arm
// comes up with the grenade, tosses it and goes down again, as the wrist comes up for an Apollo RP window: the same mechanism
// (h9_ctxanim.cpp), its throw row (H9CA_THROW, h9_ctxanim_table.h), on the view model's own left arm. Only in this player's own view;
// the others see his model's throw (the server's TSA_GRENADE). The grenade itself leaves from that hand (the server's HandOf).
// cl_h9_quickthrow_view 0: no arm in the view.
//
// The key: once (cl_h9_freekeys 4, the key list's bit for ms_ability grenade, ms/objpanel.cpp), when the player is in play on any map,
// J is given to ms_ability grenade where the command has no key and no config binds J (MSKeys_GiveFree): a key he bound is never changed.
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "const.h"
#include "h9_quickthrow.h"
#include "ms/abilityhud.h" // MSKeys_GiveFree

#include <stdio.h>

namespace
{
const float ARM_TIME = 0.3f;     // seconds the arm is wanted up: it comes up, the grenade leaves it, then it goes down (the row's times)
const int FREEKEY_BIT = 4;       // cl_h9_freekeys: ms_ability grenade (J) given
const float KEY_AFTER = 1.0f;    // seconds in play before the key is given

cvar_t* s_cvView;
cvar_t* s_cvInfo;
cvar_t* s_cvFreeKeys;
float s_armFrom = -1.0f, s_armUntil = -1.0f;
float s_inPlay = 0.0f;
float s_lastFrame = -1.0f;

float Now()
{
	return gEngfuncs.GetClientTime();
}

int MsgThrow(const char* name, int size, void* buf)
{
	(void)name;
	BEGIN_READ(buf, size);
	READ_BYTE(); // reserved
	if (!s_cvView || s_cvView->value == 0.0f || g_iUser1 != 0)
		return 1;
	s_armFrom = Now();
	s_armUntil = s_armFrom + ARM_TIME;
	return 1;
}
} // namespace

void H9QuickThrow_Init()
{
	s_cvView = CVAR_CREATE("cl_h9_quickthrow_view", "1", FCVAR_ARCHIVE); // 1: the key J's grenade toss by the left arm in the view; 0: not
	s_cvInfo = CVAR_CREATE("_h9qt", "1", FCVAR_USERINFO);               // the server sends H9QThrow only to a game that says 1
	s_cvFreeKeys = CVAR_CREATE("cl_h9_freekeys", "0", FCVAR_ARCHIVE);    // ms/objpanel.cpp's, the same cvar
	gEngfuncs.pfnHookUserMsg("H9QThrow", MsgThrow);
}

bool H9QuickThrow_ArmUp()
{
	const float now = Now();
	if (now < s_armFrom || now >= s_armUntil)
		return false; // over, or a new map's clock
	return s_cvView != nullptr && s_cvView->value != 0.0f && g_iUser1 == 0 && gHUD.m_Health.m_iHealth > 0;
}

// Once, a moment into play: J for ms_ability grenade where it is free
void H9QuickThrow_Frame()
{
	const float now = Now();
	const float dt = s_lastFrame < 0.0f || now < s_lastFrame || now - s_lastFrame > 0.5f ? 0.0f : now - s_lastFrame;
	s_lastFrame = now;
	if (!s_cvFreeKeys || ((int)s_cvFreeKeys->value & FREEKEY_BIT))
		return;
	const bool playing = g_iUser1 == 0 && !gHUD.m_iIntermission && gHUD.m_Health.m_iHealth > 0 && !gEngfuncs.IsSpectateOnly();
	s_inPlay = playing ? s_inPlay + dt : 0.0f;
	if (s_inPlay < KEY_AFTER)
		return;
	MSKeys_GiveFree("j", "ms_ability grenade");
	char want[16];
	snprintf(want, sizeof(want), "%d", (int)s_cvFreeKeys->value | FREEKEY_BIT);
	gEngfuncs.Cvar_Set("cl_h9_freekeys", want);
}
