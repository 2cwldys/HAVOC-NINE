// ---- MS ability meters: the engine's part ------------------------------------------------------------------------------------------
// abilityhud.h is the outline; the message, the meters' rules, their places and the default binds are abilityhud_calc.h. Here: the
// hooks, the drawing with FillRGBA and the HUD font in TS's HUD colour (as TS's melee bar, ts_hud.cpp TSHud_MeleeBar, and its
// boxes), and the binds sent to the engine.

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "abilityhud.h"
#include "abilityhud_calc.h"
#include "h9_windows.h" // where it lies among H9's windows

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../h9_sthud.h" // H9StHud_StoryEdges, H9StHud_OverVitals

namespace
{
using namespace msabil;

const float KEYS_EVERY = 1.0f; // seconds between looks at the keys bound to the commands

State s_state;
cvar_t* s_cvInfo;
cvar_t* s_cvBinds;
bool s_bInited = false;
char s_keys[METERS][16]; // the key on each meter
float s_keysAt = -1;

float Now()
{
	return gEngfuncs.GetClientTime();
}

const char* KeyFor(int meter)
{
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(Command(meter)) : nullptr;
	return (k && k[0] && strcmp(k, "<NOT BOUND>")) ? k : nullptr;
}

void ReadKeys()
{
	for (int i = 0; i < METERS; i++)
		KeyLabel(KeyFor(i), s_keys[i], sizeof(s_keys[i]));
	s_keysAt = Now();
}

// A config's text, "" when there is none
char* LoadText(const char* path)
{
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile(path, 5, &len);
	char* text = new char[(data && len > 0 ? len : 0) + 1];
	if (data && len > 0)
		memcpy(text, data, len);
	text[data && len > 0 ? len : 0] = 0;
	if (data)
		gEngfuncs.COM_FreeFile(data);
	return text;
}

// Once (cl_ms_abilitybinds 0): each meter whose command has no key is given its default key, when no config leaves it bound
void GiveDefaultBinds()
{
	if (!s_cvBinds || s_cvBinds->value != 0)
		return;
	const char* names[] = {"config.cfg", "userconfig.cfg", "autoexec.cfg"};
	const int n = (int)(sizeof(names) / sizeof(names[0]));
	char* texts[n];
	for (int i = 0; i < n; i++)
		texts[i] = LoadText(names[i]);
	bool hasKey[METERS];
	for (int i = 0; i < METERS; i++)
		hasKey[i] = KeyFor(i) != nullptr;
	int bind[METERS];
	const int count = PlanBinds(texts, n, hasKey, bind);
	for (int i = 0; i < n; i++)
		delete[] texts[i];
	char line[96];
	for (int i = 0; i < count; i++)
	{
		BindLine(bind[i], line, sizeof(line));
		gEngfuncs.pfnClientCmd(line);
		gEngfuncs.Con_Printf("The %s key now runs %s.\n", DefaultKey(bind[i]), Command(bind[i]));
	}
	gEngfuncs.pfnClientCmd("cl_ms_abilitybinds 1\n");
	s_keysAt = -1; // the new keys on the meters
}

int __MsgFunc_MSAbil(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	// the grenade's key alone is one of objpanel_calc.h's FreeKeys
	if (Decode((const unsigned char*)pbuf, iSize, Now(), s_state) && s_state.shown && s_state.cls != NO_CLASS)
		GiveDefaultBinds();
	return 1;
}

void Fill(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w > 0 && h > 0)
		FillRGBA(x, y, w, h, r, g, b, a);
}

void DrawMeter(const Box& bx, int cls, int meter, float now)
{
	int hr, hg, hb;
	TSHud_Color(hr, hg, hb);
	const View v = ViewOf(s_state, meter, now);
	const int wR = 0xc3, wG = 0x2d, wB = 0x2d; // TS's red
	const int gR = 0x2d, gG = 0xc3, gB = 0x2d; // TS's green (its powerup label)

	// the box, as the melee bar's frame; red while nothing can be used
	if (v.blocked)
		Fill(bx.x, bx.y, bx.w, bx.h, wR, wG, wB, 0x1e);
	else
		Fill(bx.x, bx.y, bx.w, bx.h, hr, hg, hb, v.ready ? 0x2d : 0x1e);
	// the fill: the cooldown or the charge in half the colour, full once ready
	const int inner = bx.w - 4;
	const int fw = (int)(inner * v.fill + 0.5f);
	if (v.ready)
	{
		// ready: a slow breath, so that it shows from the corner of the eye
		const float breath = 0.5f + 0.5f * sinf(now * 4.0f);
		Fill(bx.x + 2, bx.y + 2, fw, bx.h - 4, hr, hg, hb, 0x50 + (int)(0x30 * breath));
	}
	else
		Fill(bx.x + 2, bx.y + 2, fw, bx.h - 4, hr / 2, hg / 2, hb / 2, 0x60);
	// the effect while it runs: a green line along the bottom, shrinking with its time
	if (v.active)
		Fill(bx.x + 2, bx.B() - 4, (int)(inner * v.activeFrac + 0.5f), 2, gR, gG, gB, 0xc0);

	// the words: the name at the left; at the right the key once ready, else the seconds or the charge
	char right[24];
	right[0] = 0;
	if (v.ready)
	{
		if (s_keys[meter][0])
			snprintf(right, sizeof(right), "%s", s_keys[meter]);
	}
	else if (meter == M_SUPER)
		snprintf(right, sizeof(right), "%d%%", v.percent);
	else if (v.seconds > 0)
		snprintf(right, sizeof(right), "%d", v.seconds);
	int tr = v.ready ? hr : hr / 2, tg = v.ready ? hg : hg / 2, tb = v.ready ? hb : hb / 2;
	if (v.blocked)
		tr = wR, tg = wG, tb = wB;
	else if (v.active)
		tr = gR, tg = gG, tb = gB;
	const int rw = right[0] ? TSHud_StringWidth(right) : 0;
	const int rx = bx.R() - 4 - rw;
	char name[32];
	if (v.count >= 0)
		snprintf(name, sizeof(name), "%s x%d", Name(cls, meter), v.count);
	else
		snprintf(name, sizeof(name), "%s", Name(cls, meter));
	TSHud_DrawString(bx.x + 4, bx.y, (right[0] ? rx - 4 : bx.R() - 2), name, tr, tg, tb);
	if (right[0])
		TSHud_DrawString(rx, bx.y, bx.R(), right, tr, tg, tb);
}

int s_iWin = -1; // H9Win_Add

class CHudMSAbility : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the server shows the meters again if it has them
		s_keysAt = -1;
		return true;
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		if (!s_state.shown || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL))
			return true;
		if (TSHud_NoHud() || TSHud_PlayerPartsHidden() || MSCharSel_IsUp())
			return true;
		const float now = Now();
		if (s_keysAt < 0 || now - s_keysAt >= KEYS_EVERY || now < s_keysAt)
			ReadKeys();
		Box b[METERS];
		msabil::Beside has;
		if (int top; H9StHud_StoryEdges(has.left, has.right, top))
			has.tall = ScreenHeight - top;
		Layout(ScreenWidth, ScreenHeight, b, has);
		// the meters are moved as one
		h9win::Box all = {0, 0, 0, 0};
		for (int i = 0; i < METERS; i++)
			if (Drawn(s_state.cls, i))
			{
				const Box& m = b[Place(s_state.cls, i)];
				all = all.w ? h9win::Around(all, {m.x, m.y, m.w, m.h}) : h9win::Box{m.x, m.y, m.w, m.h};
			}
		int x = all.x, y = all.y;
		if (all.w)
			H9Win_Show(s_iWin, all.w, all.h, x, y);
		for (int i = 0; i < METERS; i++)
			if (Drawn(s_state.cls, i))
			{
				Box m = b[Place(s_state.cls, i)];
				m.x += x - all.x;
				m.y += y - all.y;
				DrawMeter(m, s_state.cls, i, now);
			}
		return true;
	}
};
CHudMSAbility s_Hud;
} // namespace

void MSAbilityHud_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	s_cvInfo = CVAR_CREATE("_msabil", want, 0); // the protocol of msscript's ability meters this game reads (MSAbil); 0: the server sends none
	s_cvBinds = CVAR_CREATE("cl_ms_abilitybinds", "0", FCVAR_ARCHIVE); // 1 once the ability keys' defaults (J, L, N) have been given where free; 0 gives them again at the next adventure map
	gEngfuncs.pfnHookUserMsg("MSAbil", __MsgFunc_MSAbil);
	s_state.Clear();
	s_iWin = H9Win_Add("abilities", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSAbilityHud_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

bool MSKeys_GiveFree(const char* key, const char* command)
{
	const char* has = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(command) : nullptr;
	if (has && has[0] && strcmp(has, "<NOT BOUND>"))
		return false;
	const char* names[] = {"config.cfg", "userconfig.cfg", "autoexec.cfg"};
	for (const char* name : names)
	{
		char* text = LoadText(name);
		const bool taken = ConfigBindsKey(text, key);
		delete[] text;
		if (taken)
			return false;
	}
	char line[96];
	snprintf(line, sizeof(line), "bind \"%s\" \"%s\"\n", key, command);
	gEngfuncs.pfnClientCmd(line);
	gEngfuncs.Con_Printf("The %s key now runs %s.\n", key, command);
	return true;
}

int MSAbilityHud_Shown()
{
	return !s_state.shown ? 0 : s_state.cls == NO_CLASS ? 1 : 2;
}
