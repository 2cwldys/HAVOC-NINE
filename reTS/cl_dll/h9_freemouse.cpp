// ---- H9 free the mouse (h9_freemouse.h) --------------------------------------------------------------------------------------------------

#include "hud.h"
#include "cl_util.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_arphud.h"
#include "h9_freemouse.h"
#include "h9_strategy_hud.h"
#include "ms/objpanel.h"

#include <ctype.h>
#include <string.h>

namespace
{
bool s_bOn;
bool s_bTaken; // N was pressed and does something else
char s_level[64];

// Where an unbound N is this key: Roleplay and Adventure
bool KeyIsN()
{
	return !H9Strategy_Active() && (MSObjPanel_CharacterMap() || H9ArpHud_Shown());
}

void Set(bool on)
{
	if (s_bOn == on)
		return;
	s_bOn = on;
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

void CmdMouse()
{
	Set(!s_bOn && !gHUD.m_iIntermission);
}

class CHudH9FreeMouse : public CHudBase
{
public:
	bool Init() override
	{
		gHUD.AddHudElem(this);
		return true;
	}
	void Think() override
	{
		if (!s_bOn)
			return;
		const char* level = gEngfuncs.pfnGetLevelName();
		if (0 != strncmp(level ? level : "", s_level, sizeof(s_level) - 1) || gHUD.m_iIntermission || gHUD.m_Health.m_iHealth <= 0)
			Set(false);
	}
};
CHudH9FreeMouse s_Hud;
} // namespace

void H9FreeMouse_Init()
{
	gEngfuncs.pfnAddCommand("h9_mouse", [] {
		const char* level = gEngfuncs.pfnGetLevelName();
		strncpy(s_level, level ? level : "", sizeof(s_level) - 1);
		CmdMouse();
	});
	s_Hud.Init();
}

bool H9FreeMouse_On()
{
	return s_bOn;
}

bool H9FreeMouse_KeyInput(bool down, int keynum, const char* binding)
{
	if (gEngfuncs.Con_IsVisible())
		return false;
	if (s_bOn && keynum == K_ESCAPE)
	{
		if (down)
			Set(false);
		return true;
	}
	if (keynum != 'n' && keynum != 'N')
		return false;
	s_bTaken = binding && binding[0];
	if (s_bTaken || !KeyIsN())
		return false;
	if (down)
		gEngfuncs.pfnClientCmd("h9_mouse\n");
	return true;
}

bool H9FreeMouse_Key(char* out, int size)
{
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding("h9_mouse") : nullptr;
	if (!k || !k[0] || !strcmp(k, "<NOT BOUND>"))
	{
		if (!KeyIsN() || s_bTaken)
			return false;
		k = "n";
	}
	int i = 0;
	for (; k[i] && i + 1 < size; i++)
		out[i] = (char)toupper((unsigned char)k[i]);
	out[i] = 0;
	return true;
}
