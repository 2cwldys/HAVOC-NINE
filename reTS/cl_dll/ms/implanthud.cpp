// ---- MS implant meters: the engine's part ----------------------------------------------------------------------------------------
// implanthud.h is the outline; the message, the meters' rules and their places are implanthud_calc.h. Here: the hook, the drawing with
// FillRGBA and the HUD font in TS's HUD colour, as the ability meters (abilityhud.cpp) are drawn.

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "implanthud.h"
#include "implanthud_calc.h"
#include "h9_windows.h" // where it lies among H9's windows

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../h9_sthud.h" // H9StHud_StoryEdges, H9StHud_OverVitals

namespace
{
using namespace msimp;

const float KEYS_EVERY = 1.0f; // seconds between looks at the keys bound to the commands

State s_state;
cvar_t* s_cvInfo;
cvar_t* s_cvBinds;
bool s_bInited = false;
char s_keys[METERS][16]; // the key on each meter
float s_keysAt = -1;
MSImplantFxFn s_pfnFx = nullptr;
MSImplantShowFn s_pfnUseShow = nullptr; // the implant gestures (h9_implantpose.cpp): a SHOW against the one before
MSImplantFxFn s_pfnUseFx = nullptr;     // and FX, beside the effects' handler
int s_iWin = -1; // H9Win_Add

float Now()
{
	return gEngfuncs.GetClientTime();
}

const char* KeyFor(int meter)
{
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(Command(meter)) : nullptr;
	return (k && k[0] && strcmp(k, "<NOT BOUND>")) ? k : nullptr;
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

// Once (cl_ms_implantbinds 0): each meter whose command has no key is given its default key, when no config leaves it bound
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
	gEngfuncs.pfnClientCmd("cl_ms_implantbinds 1\n");
	s_keysAt = -1; // the new keys on the meters
}

void ReadKeys()
{
	for (int i = 0; i < METERS; i++)
	{
		const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(Command(i)) : nullptr;
		msabil::KeyLabel((k && k[0] && strcmp(k, "<NOT BOUND>")) ? k : nullptr, s_keys[i], sizeof(s_keys[i]));
	}
	s_keysAt = Now();
}

int __MsgFunc_MSImp(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Fx fx;
	const State before = s_state;
	const int op = Decode((const unsigned char*)pbuf, iSize, Now(), s_state, &fx);
	if (op == OP_SHOW && s_pfnUseShow)
		s_pfnUseShow(before, s_state);
	if (op == OP_FX && s_pfnUseFx)
		s_pfnUseFx(fx.effect, fx.on, fx.rate, fx.seconds);
	if (op == OP_FX && s_pfnFx)
		s_pfnFx(fx.effect, fx.on, fx.rate, fx.seconds);
	else if (op == OP_SHOW && s_state.shown && s_state.n > 0)
		GiveDefaultBinds();
	return 1;
}

void Fill(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w > 0 && h > 0)
		FillRGBA(x, y, w, h, r, g, b, a);
}

const int RED_R = 0xc3, RED_G = 0x2d, RED_B = 0x2d;	  // TS's red
const int GREEN_R = 0x2d, GREEN_G = 0xc3, GREEN_B = 0x2d; // TS's green (its powerup label)

// One meter, as abilityhud.cpp's DrawMeter draws an ability's
void DrawMeter(const Box& bx, int i, float now)
{
	int hr, hg, hb;
	TSHud_Color(hr, hg, hb);
	const View v = ViewOf(s_state, i, now);
	if (v.blocked)
		Fill(bx.x, bx.y, bx.w, bx.h, RED_R, RED_G, RED_B, 0x1e);
	else
		Fill(bx.x, bx.y, bx.w, bx.h, hr, hg, hb, v.ready ? 0x2d : 0x1e);
	const int inner = bx.w - 4;
	const int fw = (int)(inner * v.fill + 0.5f);
	if (v.ready)
	{
		const float breath = 0.5f + 0.5f * sinf(now * 4.0f);
		Fill(bx.x + 2, bx.y + 2, fw, bx.h - 4, hr, hg, hb, 0x50 + (int)(0x30 * breath));
	}
	else
		Fill(bx.x + 2, bx.y + 2, fw, bx.h - 4, hr / 2, hg / 2, hb / 2, 0x60);
	if (v.active)
		Fill(bx.x + 2, bx.B() - 4, (int)(inner * v.activeFrac + 0.5f), 2, GREEN_R, GREEN_G, GREEN_B, 0xc0);

	char right[24];
	right[0] = 0;
	if (v.ready)
	{
		if (s_keys[i][0])
			snprintf(right, sizeof(right), "%s", s_keys[i]);
	}
	else if (v.seconds > 0)
		snprintf(right, sizeof(right), "%d", v.seconds);
	int tr = v.ready ? hr : hr / 2, tg = v.ready ? hg : hg / 2, tb = v.ready ? hb : hb / 2;
	if (v.blocked)
		tr = RED_R, tg = RED_G, tb = RED_B;
	else if (v.active)
		tr = GREEN_R, tg = GREEN_G, tb = GREEN_B;
	const int rw = right[0] ? TSHud_StringWidth(right) : 0;
	const int rx = bx.R() - 4 - rw;
	TSHud_DrawString(bx.x + 4, bx.y, (right[0] ? rx - 4 : bx.R() - 2), s_state.m[i].name, tr, tg, tb);
	if (right[0])
		TSHud_DrawString(rx, bx.y, bx.R(), right, tr, tg, tb);
}

// The thin load bar: a dim track, the load in the HUD's colour (red above 75), the whole bar flashing red in an overload with the
// seconds left over it
void DrawLoad(const Box& bx, float now)
{
	const LoadView v = LoadOf(s_state, now);
	if (!v.drawn)
		return;
	int hr, hg, hb;
	TSHud_Color(hr, hg, hb);
	Fill(bx.x, bx.y, bx.w, bx.h, hr / 3, hg / 3, hb / 3, 0x50);
	int r = hr, g = hg, b = hb;
	if (v.red)
		r = RED_R, g = RED_G, b = RED_B;
	int a = 0xc0;
	if (v.overload)
		a = FlashOn(now) ? 0xff : 0x40;
	Fill(bx.x, bx.y, (int)(bx.w * v.fill + 0.5f), bx.h, r, g, b, a);
	if (v.overload)
	{
		char text[32];
		OverloadText(v.seconds, text, sizeof(text));
		const int tw = TSHud_StringWidth(text);
		const int ch = gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 16;
		TSHud_DrawString(bx.x + (bx.w - tw) / 2, bx.y - ch - 1, bx.R(), text, RED_R, RED_G, RED_B);
	}
}

class CHudMSImplant : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the server shows them again if the character has implants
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
		const LoadView lv = LoadOf(s_state, now);
		if (s_state.n <= 0 && !lv.drawn)
			return true;
		if (s_keysAt < 0 || now - s_keysAt >= KEYS_EVERY || now < s_keysAt)
			ReadKeys();
		msabil::Beside has;
		if (int top; H9StHud_StoryEdges(has.left, has.right, top))
			has.tall = ScreenHeight - top;
		const Places p = Layout(ScreenWidth, ScreenHeight, has);
		int x = p.all.x, y = p.all.y;
		H9Win_Show(s_iWin, p.all.w, p.all.h, x, y);
		const int dx = x - p.all.x, dy = y - p.all.y;
		Box load = p.load;
		load.x += dx;
		load.y += dy;
		DrawLoad(load, now);
		for (int i = 0; i < s_state.n && i < METERS; i++)
		{
			Box m = p.meter[i];
			m.x += dx;
			m.y += dy;
			DrawMeter(m, i, now);
		}
		return true;
	}
};
CHudMSImplant s_Hud;
} // namespace

void MSImplantHud_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	s_cvInfo = CVAR_CREATE("_msimp", want, 0); // the protocol of msscript's implants this game reads (MSImp, MSInv's implant column); 0: the server sends none
	s_cvBinds = CVAR_CREATE("cl_ms_implantbinds", "0", FCVAR_ARCHIVE); // 1 once the implant keys' defaults (MOUSE4, MOUSE5) have been given where free; 0 gives them again at the next adventure map
	gEngfuncs.pfnHookUserMsg("MSImp", __MsgFunc_MSImp);
	s_state.Clear();
	s_iWin = H9Win_Add("implants", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSImplantHud_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

bool MSImplantHud_Shown()
{
	return s_state.shown;
}

void MSImplantHud_SetFxHandler(MSImplantFxFn fn)
{
	s_pfnFx = fn;
}

void MSImplantHud_SetUseListeners(MSImplantShowFn show, MSImplantFxFn fx)
{
	s_pfnUseShow = show;
	s_pfnUseFx = fx;
}
