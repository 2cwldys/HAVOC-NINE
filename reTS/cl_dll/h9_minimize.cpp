// ---- H9 minimized and rolled-up windows: the engine's part ----------------------------------------------------------------------------
// h9_minimize.h is the outline, h9_minimize_calc.h the rules. The tabs at the top of the screen are drawn by a HUD element of their own,
// with FillRGBA and the HUD font as the inventory window is, in the colour the player gives H9's panels; with cl_h9_arp_ui on, in
// Roleplay and Adventure, in the new look of the windows (h9_minimize_v2.h).

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "h9_theme.h"
#include "h9_minimize.h"
#include "h9_freemouse.h" // the key that frees the mouse
#include "h9_minimize_v2.h"
#include "h9_vgui.h"    // H9Vgui_MinimizeAll
#include "h9_arphud.h"  // H9ArpHud_RollAll
#include "ms/objpanel.h" // MSObjPanel_RollAll
#include "h9_cmdui_engine.h" // H9CmdUi_ArpFrame
#include "vgui_H9Panel.h"    // H9PanelV2_Arp

#include <ctype.h>
#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up

namespace
{
h9min::Shelf s_Shelf;
H9MinOwner s_Owners[h9min::KINDS];
cvar_t* s_cvOn;

// what came up last, of each kind, for h9_minimize and h9_rollup: when, and which one
int s_iOpened[h9min::KINDS];
char s_szOpened[h9min::KINDS][h9min::ID_LEN];
int s_iClock = 0;

// the tabs as they were drawn last, for a click on one
h9min::Rect s_Tabs[h9min::MAX];
int s_iTabs = 0;
float s_flTabsAt = -100.0f;

// what the player left rolled up or minimized (h9min::Memo), as cl_h9_minimized last read or wrote it, and a count of its changes
h9min::Memo s_Memo;
cvar_t* s_cvMemo;
char s_szMemo[h9min::MEMO_TEXT];
int s_iMemoGen = 0;

// each kind's window as H9Min_Frame saw it last: the opening it has applied the memo to, up then, and rolled up then
int s_iApplied[h9min::KINDS];
bool s_bWasUp[h9min::KINDS];
bool s_bWasRolled[h9min::KINDS];

void Copy(char* out, int size, const char* in)
{
	h9min::CopyText(out, size, in ? in : "");
}

// cl_h9_minimized's text, when it is not what was read or written last (the config sets it after the client's Init)
void MemoRead()
{
	const char* now = s_cvMemo && s_cvMemo->string ? s_cvMemo->string : "";
	if (!strcmp(now, s_szMemo))
		return;
	Copy(s_szMemo, sizeof(s_szMemo), now);
	s_Memo.Read(s_szMemo);
	s_iMemoGen++;
}

void MemoWrite()
{
	s_Memo.Write(s_szMemo, sizeof(s_szMemo));
	gEngfuncs.Cvar_Set("cl_h9_minimized", s_szMemo);
	s_iMemoGen++;
}

// A window's key in the memo: its kind and its title now
void KeyOf(int kind, const char* id, char* out, int size)
{
	const H9MinOwner& o = s_Owners[kind];
	h9min::WindowKey(kind, o.title ? o.title(id ? id : "") : "", out, size);
}

bool Keeps(int kind, const char* id, int what)
{
	return !s_Owners[kind].keeps || (s_Owners[kind].keeps(id ? id : "") & what) != 0;
}

// The one at i on the strip is shown again; forget: the player restored it (not cl_h9_minimize 0), so it is no longer kept minimized
void RestoreAt(int i, bool forget)
{
	const h9min::Entry* e = s_Shelf.At(i);
	if (!e)
		return;
	const int kind = e->kind;
	char id[h9min::ID_LEN], key[h9min::MEMO_KEY];
	Copy(id, sizeof(id), e->id);
	h9min::WindowKey(kind, e->title, key, sizeof(key));
	s_Shelf.Remove(kind, id);
	if (forget)
		H9Min_Remember(h9min::MARK_MINIMIZED, key, false);
	H9Min_Opened(kind, id);
	if (s_Owners[kind].show)
		s_Owners[kind].show(id, true);
}

// Every frame: a window that has come up is minimized or rolled up as the memo keeps it; a window the player rolls up or down is kept so
void ApplyMemo()
{
	for (int k = h9min::NONE + 1; k < h9min::KINDS; k++)
	{
		const H9MinOwner& o = s_Owners[k];
		const char* id = s_szOpened[k];
		const bool up = s_iOpened[k] && o.up && o.up(id) && !s_Shelf.Has(k, id);
		if (!up)
		{
			s_bWasUp[k] = false;
			continue;
		}
		char key[h9min::MEMO_KEY];
		KeyOf(k, id, key, sizeof(key));
		if (!s_bWasUp[k] || s_iApplied[k] != s_iOpened[k])
		{
			s_bWasUp[k] = true;
			s_iApplied[k] = s_iOpened[k];
			if (o.show && Keeps(k, id, 1) && s_Memo.Has(h9min::MARK_MINIMIZED, key) && H9Min_Minimize(k, id))
			{
				s_bWasUp[k] = false;
				continue;
			}
			if (o.roll && o.rolled && Keeps(k, id, 2) && s_Memo.Has(h9min::MARK_ROLLED, key) && !o.rolled(id))
				o.roll(id, true);
			s_bWasRolled[k] = o.rolled && o.rolled(id);
			continue;
		}
		const bool rolled = o.rolled && o.rolled(id);
		if (rolled != s_bWasRolled[k])
		{
			s_bWasRolled[k] = rolled;
			if (Keeps(k, id, 2))
				H9Min_Remember(h9min::MARK_ROLLED, key, rolled);
		}
	}
}

bool Up(int k)
{
	const H9MinOwner& o = s_Owners[k];
	return o.up && s_iOpened[k] && o.up(s_szOpened[k]) && !s_Shelf.Has(k, s_szOpened[k]);
}

// h9_minimize: the newest window that is up, not minimized, and can be
void CmdMinimize()
{
	if (!H9Min_On())
		return;
	bool can[h9min::KINDS] = {};
	for (int k = 1; k < h9min::KINDS; k++)
		can[k] = s_Owners[k].show && Up(k);
	const int best = h9min::Newest(s_iOpened, can, h9min::KINDS);
	if (best != h9min::NONE)
		H9Min_Minimize(best, s_szOpened[best]);
}

// h9_rollup: the newest window that is up and not minimized is rolled up, or down when it is rolled up
void CmdRollup()
{
	if (!H9Min_On())
		return;
	bool can[h9min::KINDS] = {};
	for (int k = 1; k < h9min::KINDS; k++)
		can[k] = s_Owners[k].roll && s_Owners[k].rolled && Up(k);
	const int best = h9min::Newest(s_iOpened, can, h9min::KINDS);
	if (best != h9min::NONE)
		s_Owners[best].roll(s_szOpened[best], !s_Owners[best].rolled(s_szOpened[best]));
}

// h9_restore: the window minimized last is shown again
void CmdRestore()
{
	if (H9Min_On() && s_Shelf.Newest() >= 0)
		H9Min_Restore(s_Shelf.Newest());
}

// h9_minimize_all: every window on the screen goes to its tab (one that has no "_" is rolled up), and every HUD panel to its title row. Not a menu: it waits for a key,
// and the one this was picked in (M, HUD options) is about to go by itself
void CmdMinimizeAll()
{
	if (!H9Min_On())
	{
		gEngfuncs.Con_Printf("h9_minimize_all: cl_h9_minimize is 0, nothing is minimized.\n");
		return;
	}
	H9Vgui_MinimizeAll();
	for (int k = h9min::NONE + 1; k < h9min::KINDS; k++)
	{
		if (k == h9min::MENU || k == h9min::PANEL || !Up(k))
			continue;
		const H9MinOwner& o = s_Owners[k];
		if (o.show)
			H9Min_Minimize(k, s_szOpened[k]);
		else if (o.roll && o.rolled && !o.rolled(s_szOpened[k]))
			o.roll(s_szOpened[k], true);
	}
	H9ArpHud_RollAll();
	MSObjPanel_RollAll();
}

// h9_restore_all: every minimized window comes back where it was, and whatever is rolled up is rolled down. What an X has closed stays closed (h9_hud_reopen)
void CmdRestoreAll()
{
	if (!H9Min_On())
		return;
	while (s_Shelf.n > 0)
		RestoreAt(0, true);
	for (int k = h9min::NONE + 1; k < h9min::KINDS; k++)
		if (k != h9min::PANEL && s_Owners[k].roll && s_Owners[k].rolled && Up(k) && s_Owners[k].rolled(s_szOpened[k]))
			s_Owners[k].roll(s_szOpened[k], false);
	H9Vgui_RollDownAll();
	H9Min_ForgetMark(h9min::MARK_HUD);
}

// ---- the tabs at the top of the screen -------------------------------------------------------------------------------------------

void Fill(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w <= 0 || h <= 0)
		return;
	h9theme::Tint(r, g, b);
	if (gEngfuncs.pfnFillRGBABlend)
		gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
	else
		FillRGBA(x, y, w, h, r, g, b, a);
}

void Frame(const h9min::Rect& r, int cr, int cg, int cb, int a)
{
	Fill(r.x, r.y, r.w, 1, cr, cg, cb, a);
	Fill(r.x, r.y + r.h - 1, r.w, 1, cr, cg, cb, a);
	Fill(r.x, r.y, 1, r.h, cr, cg, cb, a);
	Fill(r.x + r.w - 1, r.y, 1, r.h, cr, cg, cb, a);
}

// A text in the middle of a box, cut with ".." where it is wider than room
void Words(const h9min::Rect& r, const char* s, int room, int cr, int cg, int cb, int ch)
{
	char t[h9min::TITLE_LEN + 40];
	snprintf(t, sizeof(t), "%s", s);
	for (int len = (int)strlen(t); len > 2 && TSHud_StringWidth(t) > room; len--)
	{
		t[len - 2] = '.';
		t[len - 1] = '.';
		t[len] = 0;
	}
	int x = r.x + (r.w - TSHud_StringWidth(t)) / 2;
	if (x < r.x)
		x = r.x;
	h9theme::Tint(cr, cg, cb);
	TSHud_DrawString(x, r.y + (r.h - ch) / 2, r.x + r.w, t, cr, cg, cb);
}

// The key bound to h9_restore, in capitals; false when none is
bool RestoreKey(char* out, int size)
{
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding("h9_restore") : nullptr;
	if (!k || !k[0] || !strcmp(k, "<NOT BOUND>"))
		return false;
	int i = 0;
	for (; k[i] && i + 1 < size; i++)
		out[i] = (char)toupper((unsigned char)k[i]);
	out[i] = 0;
	return true;
}

void DrawTabs()
{
	s_iTabs = 0;
	const int n = H9Min_Count() < h9min::MAX ? H9Min_Count() : h9min::MAX;
	if (!n || gHUD.m_iIntermission)
		return;
	const int ch = gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12;
	const int h = ch + 8, pad = 8, gap = 4;
	int want[h9min::MAX];
	for (int i = 0; i < n; i++)
		want[i] = TSHud_StringWidth(H9Min_Title(i)) + pad * 2;

	// without a cursor the tabs cannot be clicked: the words after them name the key that brings the cursor up, and the one that brings the
	// newest back
	char hint[80] = "", key[24], mouse[24];
	if (!g_iVisibleMouse)
	{
		const bool restore = RestoreKey(key, sizeof(key));
		if (H9FreeMouse_Key(mouse, sizeof(mouse)))
			snprintf(hint, sizeof(hint), restore ? "%s FREES THE MOUSE, %s RESTORES" : "%s FREES THE MOUSE", mouse, key);
		else if (restore)
			snprintf(hint, sizeof(hint), "%s RESTORES", key);
		else
			snprintf(hint, sizeof(hint), "BIND A KEY TO h9_restore");
	}
	int mx = -1, my = -1;
	if (g_iVisibleMouse)
		IN_GetMousePos(&mx, &my);
	if (H9PanelV2_Arp()) // where the windows have it: Roleplay and Adventure, no other mode
	{
		const char* title[h9min::MAX];
		for (int i = 0; i < n; i++)
			title[i] = H9Min_Title(i);
		s_iTabs = h9min::DrawTabsNew(H9CmdUi_ArpFrame(), title, n, hint, mx, my, s_Tabs);
		s_flTabsAt = gHUD.m_flTime;
		return;
	}
	const int hintW = hint[0] ? TSHud_StringWidth(hint) + pad * 2 : 0;
	int hidden = 0;
	h9min::Rect hr;
	s_iTabs = h9min::TabLayout(ScreenWidth, 2, h, want, n, ch * 4, ScreenWidth / 5, gap, 8, hintW, s_Tabs, &hidden, &hr);
	s_flTabsAt = gHUD.m_flTime;

	for (int i = 0; i < s_iTabs; i++)
	{
		const h9min::Rect& r = s_Tabs[i];
		const bool hot = g_iVisibleMouse && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h;
		Fill(r.x, r.y, r.w, r.h, 16, 12, 28, 200);
		Fill(r.x, r.y, r.w, r.h, 133, 98, 178, hot ? 120 : 60);
		Frame(r, 182, 145, 234, hot ? 255 : 200);
		Words(r, H9Min_Title(i), r.w - pad * 2, 235, 230, 245, ch);
	}
	if (hr.w > 0)
	{
		Fill(hr.x, hr.y, hr.w, hr.h, 16, 12, 28, 200);
		Words(hr, hint, hr.w, 166, 154, 192, ch);
	}
}

class CHudH9MinTabs : public CHudBase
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
		DrawTabs();
		return true;
	}
};
CHudH9MinTabs s_Hud;
} // namespace

void H9Min_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_minimize", "1", FCVAR_ARCHIVE); // the "_" and "^" on ARP windows and menus, and the tabs of minimized windows (0: none)
	s_cvMemo = CVAR_CREATE("cl_h9_minimized", "", FCVAR_ARCHIVE); // what is kept rolled up, closed or minimized (h9min::Memo); "": nothing
	gEngfuncs.pfnAddCommand("h9_minimize", CmdMinimize);
	gEngfuncs.pfnAddCommand("h9_rollup", CmdRollup);
	gEngfuncs.pfnAddCommand("h9_restore", CmdRestore);
	gEngfuncs.pfnAddCommand("h9_minimize_all", CmdMinimizeAll);
	gEngfuncs.pfnAddCommand("h9_restore_all", CmdRestoreAll);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Min_Register(int kind, const H9MinOwner& owner)
{
	if (kind > h9min::NONE && kind < h9min::KINDS)
		s_Owners[kind] = owner;
}

bool H9Min_On()
{
	return s_cvOn && s_cvOn->value != 0.0f;
}

void H9Min_Opened(int kind, const char* id)
{
	if (kind <= h9min::NONE || kind >= h9min::KINDS)
		return;
	s_iOpened[kind] = ++s_iClock;
	Copy(s_szOpened[kind], h9min::ID_LEN, id);
}

bool H9Min_Minimize(int kind, const char* id)
{
	if (!H9Min_On() || kind <= h9min::NONE || kind >= h9min::KINDS || !s_Owners[kind].show)
		return false;
	if (s_Owners[kind].up && !s_Owners[kind].up(id ? id : ""))
		return false; // only a window that is up is minimized
	const char* title = s_Owners[kind].title ? s_Owners[kind].title(id ? id : "") : "";
	if (!s_Shelf.Add(kind, id ? id : "", title))
		return false;
	char key[h9min::MEMO_KEY];
	h9min::WindowKey(kind, title, key, sizeof(key));
	if (Keeps(kind, id, 1))
		H9Min_Remember(h9min::MARK_MINIMIZED, key, true);
	s_Owners[kind].show(id ? id : "", false);
	return true;
}

bool H9Min_IsMinimized(int kind, const char* id)
{
	return s_Shelf.Has(kind, id ? id : "");
}

void H9Min_Gone(int kind, const char* id)
{
	s_Shelf.Remove(kind, id ? id : "");
}

void H9Min_GoneKind(int kind)
{
	s_Shelf.RemoveKind(kind);
}

void H9Min_Frame()
{
	MemoRead();
	if (H9Min_On())
	{
		ApplyMemo();
		return;
	}
	// cl_h9_minimize 0: everything shown and rolled down, and the memo kept for when it is 1 again
	while (s_Shelf.n > 0)
		RestoreAt(0, false);
	for (int k = 1; k < h9min::KINDS; k++)
		if (s_Owners[k].roll && s_Owners[k].rolled && s_Owners[k].rolled(s_szOpened[k]))
			s_Owners[k].roll(s_szOpened[k], false);
}

int H9Min_Count()
{
	return H9Min_On() ? s_Shelf.n : 0;
}

const char* H9Min_Title(int i)
{
	const h9min::Entry* e = s_Shelf.At(i);
	return e ? e->title : "";
}

void H9Min_Restore(int i)
{
	RestoreAt(i, true);
}

bool H9Min_Remembered(char mark, const char* key)
{
	MemoRead();
	return s_Memo.Has(mark, key);
}

void H9Min_Remember(char mark, const char* key, bool on)
{
	MemoRead();
	if (s_Memo.Has(mark, key) == on)
		return;
	s_Memo.Set(mark, key, on);
	MemoWrite();
}

int H9Min_ForgetMark(char mark)
{
	MemoRead();
	const int gone = s_Memo.ClearMark(mark);
	if (gone)
		MemoWrite();
	return gone;
}

void H9Min_Forget()
{
	MemoRead();
	s_Memo.Clear();
	MemoWrite();
}

int H9Min_MemoGen()
{
	MemoRead();
	return s_iMemoGen;
}

bool H9Min_TabPress(int mx, int my)
{
	// the tabs answer only as they were drawn in this frame or the last
	if (!H9Min_On() || !g_iVisibleMouse || gHUD.m_flTime - s_flTabsAt > 0.5f || gHUD.m_flTime < s_flTabsAt)
		return false;
	for (int i = 0; i < s_iTabs; i++)
	{
		const h9min::Rect& r = s_Tabs[i];
		if (mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
		{
			s_iTabs = 0; // laid out again in the next frame
			H9Min_Restore(i);
			return true;
		}
	}
	return false;
}
