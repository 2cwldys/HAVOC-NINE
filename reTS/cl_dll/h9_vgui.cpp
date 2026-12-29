// ---- H9 VGUI ---------------------------------------------------------------------------------
// The H9Vgui message, what it opens, and the client's own limits on it. h9_vgui.h is the outline;
// docs\H9_VGUI.txt, section 4, the protocol.

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "keydefs.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_vgui.h"
#include "h9_stplates.h"
#include "h9_respawn.h" // H9Respawn_OwnsWatch: Strategy's own strip for one who watches
#include "h9_sthud.h" // H9StHud_ObjectiveShown, H9StHud_ObjectiveBottom: Strategy's cluster at the top
#include "h9_teamsel.h" // the side menu on a Strategy map is the team select window
#include "h9_arpinv.h" // H9ArpInv_Wanted: the protocol a game says
#include "h9_arpradar.h" // H9ArpRadar_Wanted
#include "h9_arpshop.h" // H9ArpShop_Tell
#include "h9_faction.h"
#include "h9_arpctx.h" // H9ArpCtx_Wanted: and whether it has the context menu
#include "vgui_H9Panel.h"
#include "h9_matchui.h"      // H9MatchUi_On: the match modes in the new look
#include "h9_matchhud_v2.h"  // the match bar, the marks
#include "h9_cmdui_engine.h" // H9CmdUi_On, H9CmdUi_Frame: the UI v2 look
#include "h9_sttab.h"       // H9StTab_Box: the notices at the top stay off the Strategy window
#include "h9_strategy_hud.h" // H9Strategy_OnMap: where it is worn
#include "h9_theme.h" // the colour the player gives the panels: h9theme::Init makes the cvars
#include "h9_windows.h" // where the panels lie: H9Win_Init makes cl_h9_windows
#include "h9_usehint.h" // a notice's "Press use (default e) to ..." goes beside the crosshair
#include "h9_minimize.h" // a menu's "_": minimized, and its tab at the top brings it back; its "^": rolled up
#include "h9_arphud.h" // H9ArpHud_RollClick: the "^" of the ARP HUD panels
#include "ms/objpanel.h" // MSObjPanel_Click: the "^" and the "X" of an adventure's objectives
#include "triangleapi.h" // WorldToScreen: a mark's place on the screen
#include "h9_vgui_mouse.h" // a double-click on a menu's choice or a panel's button
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned int __stdcall GetDoubleClickTime(void); // user32: the system's double-click time, ms
#endif

#include <string.h>
#include <stdio.h>
#include <math.h>

extern Vector v_origin, v_angles; // view.cpp: the view of this frame
void IN_GetMousePos(int* mx, int* my);
extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up
bool TS_VGUIMenuUp(); // vgui_TeamFortressViewport.cpp: a VGUI window that owns the cursor is up
void H9Vgui_MinRegister(); // below: the menu is a kind of minimized window (h9_minimize.h)

namespace
{
cvar_t* s_cvEnabled; // cl_h9_vgui: 0 refuses every server panel
cvar_t* s_cvInfo;    // _h9vgui: the userinfo key the server reads, the protocol version or 0
cvar_t* s_cvArp;     // cl_h9_arpvgui: 0 keeps Apollo RP's menus as the text menu, 1 draws them as panels
cvar_t* s_cvArpInfo; // _h9arpvgui: the userinfo key the server reads for it, 1 or 0; 2: it draws the radio's plates too (h9_radiomsg.cpp); 3: and the radar (h9_arpradar.cpp)
cvar_t* s_cvTop;     // cl_h9_vgui_top: where the safe area starts, in pixels from the top, 0 for the default
cvar_t* s_cvMarks;   // cl_h9_marks: 0 draws no mark, on the world or in the row
cvar_t* s_cvStrip;   // cl_h9_marks_strip: 0 draws no row of marks under the top stack
cvar_t* s_cvReinforce; // cl_h9_show_reinforce: 0 hides the line that counts down this side's next respawn wave and the list of who waits for it
cvar_t* s_cvZones;   // tsm_show_zones: 0 draws no mark on the world, through the walls; the row under the top stack stays
cvar_t* s_cvAim;     // cl_h9_aimplaque: 0 draws TS's aim names always and shows no "aim" notice
cvar_t* s_cvTwoClicks; // cl_h9_menu_doubleclick
float s_flMenuUpAt = -100.0f; // when the menu that is up came (h9vmouse::ClickOnce)
cvar_t* s_cvMouse;   // cl_h9_vgui_mouse: 0 takes no click on a menu's choice or a panel's button (only the title boxes'), and no menu brings the cursor up
cvar_t* s_cvNpcCursor; // cl_h9_npc_cursor: 0 keeps a menu that asks for the mouse (an ARP salesman's) keys-only, with no cursor

static_assert(h9vmouse::kRowGap == H9V_ROW_GAP && h9vmouse::kRowOff == H9V_ROW_OFF, "h9_vgui_mouse.h's row flags are h9_vgui.h's");
h9vmouse::Clicks s_Clicks;      // the menu row or panel button a first click marked (a menu row: its key; a button: 1000 + 100 * slot + control)
float s_flMenuCursorUntil = -1; // a menu that asked for the mouse holds the cursor up until then (a moment past its close, for the next page)
bool s_bMenuCursor = false;     // it did at the last frame

bool s_bInited = false;

// The mouse may pick: the cursor is up and the player has not turned it off (cl_h9_vgui_mouse 0)
bool MouseOn()
{
	return g_iVisibleMouse && (!s_cvMouse || s_cvMouse->value != 0.0f);
}

// A menu's row or a panel's button is picked by the second click on it, as it was before 2026-12-28 (cl_h9_menu_doubleclick 1); 0: by the first
bool TwoClicks()
{
	return s_cvTwoClicks && s_cvTwoClicks->value != 0.0f;
}

double ClickWindow()
{
#ifdef _WIN32
	return h9vmouse::Window(GetDoubleClickTime());
#else
	return h9vmouse::Window(0);
#endif
}

// LOOK: the server's word on the names TS draws over the player the crosshair is on (H9Look).
bool s_bLookMate = false;       // the teammate's name is left out: the server shows a plaque of him
bool s_bLookAll = false;        // no name is drawn
bool s_bLookDots = false;       // the green dots over the teammates are left out (a roleplay map)
float s_flLookAt = -100.0f;     // when the server last said it
const float LOOK_LIFE = 15.0f;  // seconds its word holds with nothing to renew it

// MENU, ROWS and TWIN.
H9MenuDef s_Menus[H9V_MAX_MENUS];
struct Twin
{
	bool valid;
	char id[H9V_ID_LEN];
	int keys;
	int crc;
	float at;
};
Twin s_Pending;      // the TWIN waiting for its ShowMenu
bool s_bSkinned;     // a menu panel stands for CHudMenu's menu now
bool s_bMenuMin;     // that menu is minimized (h9_minimize.h): hidden, its number keys the weapons', CHudMenu's menu kept for when it comes back
bool s_bMenuRolled;  // it is rolled up to its title's row: shown, its number keys the weapons' until it is rolled down
int s_iMinButtons;   // the mouse buttons as H9Vgui_MinClick last saw them
int s_iMenuOrder;    // when it opened, so ESC closes the newest thing
int s_iMenuWin = -1; // H9Win_Add
int s_iMenuX, s_iMenuY; // the menu panel's own place
H9MenuDef s_Twinned; // the menu it shows

// NOTICE and STATUS.
H9NoticeDef s_Notices[H9V_MAX_NOTICES];
bool s_bNoticeDirty[H9V_MAX_NOTICES];
int s_iNoticeOrder[H9V_MAX_NOTICES]; // when its slot first came: the stack's order, kept across updates
int s_iNoticeLeft[H9V_MAX_NOTICES];  // the clock its panel shows, -1 for none
int s_iNoticeWin[H9V_MAX_NOTICES];   // H9Win_Add, for one away from the top
int s_iStackWin = -1;                // the stack at the top is one window

// MARK: the points of the world the server shows, by slot 1-32.
struct H9Mark
{
	bool used;
	int owner; // 0 nobody's, 1 and 2 a side's
	int state; // 0 quiet, 1 being taken, 2 contested
	int side;  // the side taking it while state is 1
	int pct;   // how far the capture has got, 0-100
	float x, y, z;
	char label[H9V_MARK_TEXT];
	float at; // when it last arrived: a mark nothing refreshes goes after H9V_MARK_LIFE
};
H9Mark s_Marks[H9V_MAX_MARKS + 1];
bool s_bMarksShown = false;                 // Frame() decided this frame's marks are drawn
int s_iStripY = 0, s_iStripTall = 0, s_iStripWide = 0; // the row of marks, Frame()'s place for it; 0 tall for none

// PANEL, CTRL, SET, SHOW, HIDE, CLOSE, COMMIT.
struct PanelSlot
{
	bool used;
	bool committed;
	bool building;
	bool shown;
	bool dirty;
	float opened;
	int order;
	int win;  // H9Win_Add
	bool min, rolled; // minimized, rolled up (h9_minimize.h): Windowed() ones alone
	int x, y; // its own place
	int rx, ry; // where it stood as it was rolled up: it stays there
	H9PanelDef live;
	H9PanelDef build;
};
PanelSlot s_Panels[H9V_MAX_PANELS];

// The VGUI panels, children of the viewport, made when the viewport first exists.
CH9MenuPanel* s_pMenuPanel = nullptr;
CH9NoticePanel* s_pNoticePanels[H9V_MAX_NOTICES];
CH9ServerPanel* s_pServerPanels[H9V_MAX_PANELS];
vgui::Panel* s_pParent = nullptr;

int s_iOrder = 0;
float s_flLastHudDraw = -100.0f;
int s_iScreenWide = 0, s_iScreenTall = 0;
float s_flV2 = 0.0f; // the scale the panels are in the UI v2 look at; 0: their own look
int s_iStackBottom = 0; // H9Vgui_StackBottom: where the top stack ends, 0 while it shows nothing
float s_flRateStart = 0.0f;
int s_iRateCount = 0;
bool s_bRateWarned = false;

inline int Max(int a, int b) { return a > b ? a : b; }
inline int Min(int a, int b) { return a < b ? a : b; }
inline int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool Enabled()
{
	return s_cvEnabled && s_cvEnabled->value != 0.0f;
}

bool AimPlaqueOn()
{
	return s_cvAim == nullptr || s_cvAim->value != 0.0f;
}

// CRC-16/CCITT-FALSE (polynomial 0x1021, start 0xFFFF): what a TWIN carries of its menu's text.
int Crc16(const char* text)
{
	unsigned int crc = 0xFFFF;
	for (const unsigned char* p = (const unsigned char*)text; *p; p++)
	{
		crc ^= (unsigned int)(*p) << 8;
		for (int b = 0; b < 8; b++)
			crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1);
		crc &= 0xFFFF;
	}
	return (int)crc;
}

// An id: 1-23 characters of a-z 0-9 . _ -, and, where a wildcard is allowed, one '*' at the end.
bool ReadId(char* out, bool wildcard)
{
	const char* s = READ_STRING();
	const int n = (int)strlen(s);
	if (n < 1 || n >= H9V_ID_LEN)
		return false;
	for (int i = 0; i < n; i++)
	{
		const char c = s[i];
		const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' ||
						(wildcard && c == '*' && i == n - 1);
		if (!ok)
			return false;
	}
	memcpy(out, s, n + 1);
	return true;
}

// A text: cut to its room, every character below 32 dropped (line breaks too, unless kept),
// and a titles.txt token looked up unless it names an art.
void ReadText(char* out, int size, bool lines, bool localise = true)
{
	const char* s = READ_STRING();
	int o = 0;
	for (; *s && o < size - 1; s++)
	{
		const unsigned char c = (unsigned char)*s;
		if (c < 32 && !(lines && c == '\n'))
			continue;
		out[o++] = (char)c;
	}
	out[o] = 0;
	if (localise && out[0] == '#')
	{
		// A titles.txt token, looked up as menu and HUD text are.
		char buf[H9V_CTRL_TEXT];
		CHudTextMessage::LocaliseTextString(out, buf, sizeof(buf));
		buf[sizeof(buf) - 1] = 0;
		strncpy(out, buf, size - 1);
		out[size - 1] = 0;
	}
}

int NextOrder()
{
	return ++s_iOrder;
}

// 255 through a notice's hold, then down to 0 over its fade; a status stays at 255.
int NoticeAlpha(const H9NoticeDef& n, float now)
{
	if (n.status)
		return 255;
	const float t = now - n.start;
	if (t < 0.0f || t <= n.hold)
		return 255;
	if (n.fade <= 0.0f)
		return 0;
	const float k = 1.0f - (t - n.hold) / n.fade;
	return k <= 0.0f ? 0 : Clamp((int)(k * 255.0f), 0, 255);
}

// A notice comes up over this many seconds from when its slot began to show; a status shows at once.
const float NOTICE_RISE = 0.35f;

// What the panel is drawn at: NoticeAlpha, less the rise at the start. NoticeAlpha alone says when a notice is over.
int NoticeDrawAlpha(const H9NoticeDef& n, float now)
{
	const int a = NoticeAlpha(n, now);
	if (n.status || a <= 0)
		return a;
	const float up = now - n.shown;
	if (up >= NOTICE_RISE)
		return a;
	return up <= 0.0f ? 0 : Clamp((int)(a * (up / NOTICE_RISE)), 0, 255);
}

// A status's clock now: its seconds at the start less the whole seconds since; -1 for none.
int NoticeClock(const H9NoticeDef& n, float now)
{
	if (!n.status || n.clock < 0)
		return -1;
	const float t = now > n.start ? now - n.start : 0.0f;
	return Max(0, n.clock - (int)t);
}

// A status's text with its clock in place of {t} (m:ss) and {s} (seconds); without a clock, the
// two are left out.
void FormatClock(char* out, int size, const char* text, int left)
{
	int o = 0;
	for (const char* p = text; *p && o < size - 1; p++)
	{
		if (p[0] == '{' && (p[1] == 't' || p[1] == 's') && p[2] == '}')
		{
			char num[16] = "";
			if (left >= 0 && p[1] == 't')
				snprintf(num, sizeof(num), "%d:%02d", left / 60, left % 60);
			else if (left >= 0)
				snprintf(num, sizeof(num), "%d", left);
			for (const char* q = num; *q && o < size - 1; q++)
				out[o++] = *q;
			p += 2;
			continue;
		}
		out[o++] = *p;
	}
	out[o] = 0;
}

void SendReply(const char* id, int ctl, const char* value)
{
	char cmd[96];
	snprintf(cmd, sizeof(cmd), "h9vgui %s %d %s", id, ctl, value);
	gEngfuncs.pfnServerCmd(cmd);
}

// ---- menus ------------------------------------------------------------------------------------

H9MenuDef* FindMenu(const char* id)
{
	for (H9MenuDef& m : s_Menus)
	{
		if (m.used && 0 == strcmp(m.id, id))
			return &m;
	}
	return nullptr;
}

H9MenuDef* NewMenu(const char* id)
{
	H9MenuDef* m = FindMenu(id);
	if (!m)
	{
		// A free slot, else the oldest.
		m = &s_Menus[0];
		for (H9MenuDef& c : s_Menus)
		{
			if (!c.used)
			{
				m = &c;
				break;
			}
			if (c.stamp < m->stamp)
				m = &c;
		}
	}
	memset(m, 0, sizeof(*m));
	m->used = true;
	strncpy(m->id, id, H9V_ID_LEN - 1);
	m->stamp = gHUD.m_flTime;
	return m;
}

void OpMenu()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	const int keys = READ_SHORT() & 0x3FF;
	const int time = READ_CHAR();
	const int style = READ_BYTE();
	const int flags = READ_BYTE();
	char title[H9V_TITLE_LEN], footer[H9V_TITLE_LEN];
	ReadText(title, sizeof(title), false);
	ReadText(footer, sizeof(footer), false);
	if (!READ_OK())
		return;
	H9MenuDef* m = NewMenu(id);
	m->keys = keys;
	m->time = time;
	m->style = Clamp(style, 0, 2);
	m->flags = flags;
	strncpy(m->title, title, H9V_TITLE_LEN - 1);
	strncpy(m->footer, footer, H9V_TITLE_LEN - 1);
}

void OpRows()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	H9MenuDef* m = FindMenu(id);
	const int count = READ_BYTE();
	H9MenuRow rows[H9V_MAX_ROWS];
	int got = 0;
	for (int i = 0; i < count && i < H9V_MAX_ROWS; i++)
	{
		H9MenuRow& row = rows[got++];
		row.key = READ_BYTE();
		row.flags = READ_BYTE();
		ReadText(row.label, sizeof(row.label), false);
		ReadText(row.detail, sizeof(row.detail), false);
		if (row.key < 0 || row.key > 10)
			row.key = 0;
	}
	if (!READ_OK() || !m)
		return;
	for (int i = 0; i < got && m->numRows < H9V_MAX_ROWS; i++)
		m->rows[m->numRows++] = rows[i];
}

void OpTwin()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	const int keys = READ_SHORT() & 0x3FF;
	const int crc = READ_SHORT() & 0xFFFF;
	if (!READ_OK())
		return;
	s_Pending.valid = true;
	memcpy(s_Pending.id, id, sizeof(id));
	s_Pending.keys = keys;
	s_Pending.crc = crc;
	s_Pending.at = gHUD.m_flTime;
}

// ---- notices ----------------------------------------------------------------------------------

void StoreNotice(const char* slot, H9NoticeDef& n);

void OpNotice()
{
	char slot[H9V_ID_LEN];
	if (!ReadId(slot, false))
		return;
	if (0 == strcmp(slot, "aim") && (!AimPlaqueOn() || H9StPlates_On())) // Strategy's plates say it over his head
		return;
	H9NoticeDef n;
	memset(&n, 0, sizeof(n));
	n.style = Clamp(READ_BYTE(), 0, 3);
	n.anchor = READ_BYTE();
	n.y = READ_SHORT();
	n.r = READ_BYTE();
	n.g = READ_BYTE();
	n.b = READ_BYTE();
	n.hold = READ_BYTE() / 10.0f;
	n.fade = READ_BYTE() / 10.0f;
	n.value = READ_SHORT();
	ReadText(n.text, sizeof(n.text), true);
	if (!READ_OK())
		return;
	// After the text, the colours of its lines when the server sends them; a message that ends at the text has none.
	h9noticelines::Read(n.lines, READ_BYTE, READ_OK);
	n.clock = -1;
	StoreNotice(slot, n);
}

// A status (protocol 2): a notice that stays, its clock counted here. Slot, style, colour, the
// clock's seconds (-1 for none), text.
void OpStatus()
{
	char slot[H9V_ID_LEN];
	if (!ReadId(slot, false))
		return;
	H9NoticeDef n;
	memset(&n, 0, sizeof(n));
	n.style = Clamp(READ_BYTE(), 0, 3);
	n.r = READ_BYTE();
	n.g = READ_BYTE();
	n.b = READ_BYTE();
	n.clock = Max(-1, READ_SHORT());
	ReadText(n.text, sizeof(n.text), true);
	if (!READ_OK())
		return;
	h9noticelines::Read(n.lines, READ_BYTE, READ_OK);
	n.status = true;
	n.anchor = H9V_T;
	n.y = -1;
	n.value = -1;
	StoreNotice(slot, n);
}

// A notice or a status into its slot.
void StoreNotice(const char* slot, H9NoticeDef& n)
{
	H9UseHint_FromText(n.text, n.status ? 3600.0f : n.hold, false);
	// cl_h9_show_reinforce 0: the wave countdown (the server's "tsm.wave" notice) is never shown; its slot is cleared as an empty notice does
	if (s_cvReinforce && s_cvReinforce->value == 0.0f && 0 == strcmp(slot, "tsm.wave"))
		n.text[0] = 0;
	n.used = true;
	strncpy(n.slot, slot, H9V_ID_LEN - 1);
	n.slot[H9V_ID_LEN - 1] = 0;
	n.start = gHUD.m_flTime;

	// The same slot replaces, as a hudmessage channel does; else a free one, else the oldest.
	int at = -1;
	for (int i = 0; i < H9V_MAX_NOTICES && at < 0; i++)
	{
		if (s_Notices[i].used && 0 == strcmp(s_Notices[i].slot, slot))
			at = i;
	}
	const bool replaces = at >= 0;
	if (n.text[0] == 0)
	{
		// An empty notice clears its slot.
		if (replaces)
			s_Notices[at].used = false;
		return;
	}
	// A notice that replaces one still showing keeps that one's rise (a bar sent every tick must not come up again each time);
	// any other comes up from now.
	n.shown = (replaces && NoticeAlpha(s_Notices[at], n.start) > 0) ? s_Notices[at].shown : n.start;
	for (int i = 0; i < H9V_MAX_NOTICES && at < 0; i++)
	{
		if (!s_Notices[i].used)
			at = i;
	}
	if (at < 0)
	{
		// All taken: the oldest notice goes, and a status only when there are nothing but.
		for (int i = 0; i < H9V_MAX_NOTICES; i++)
		{
			if (at < 0 || (s_Notices[at].status && !s_Notices[i].status) ||
				(s_Notices[at].status == s_Notices[i].status && s_Notices[i].start < s_Notices[at].start))
				at = i;
		}
	}
	s_Notices[at] = n;
	s_bNoticeDirty[at] = true;
	s_iNoticeLeft[at] = -2;
	if (!replaces)
		s_iNoticeOrder[at] = NextOrder();
	if (n.anchor == H9V_C)
	{
		char key[h9win::KEY_LEN];
		snprintf(key, sizeof(key), "n.%s", n.slot);
		s_iNoticeWin[at] = H9Win_Add(key, h9win::NOTE);
	}
}

// ---- panels -----------------------------------------------------------------------------------

PanelSlot* FindPanel(const char* id)
{
	for (PanelSlot& p : s_Panels)
	{
		if (p.used && 0 == strcmp(p.live.id, id))
			return &p;
	}
	return nullptr;
}

// A server's panel that is a window, with a "^", a "_" and an "X": the adventure's skills, its travel vote and the talk with somebody. Its character
// window is not one: something has to be chosen there.
bool Windowed(const char* id)
{
	return 0 == strncmp(id, "ms.", 3) && 0 != strcmp(id, "ms.char");
}

void ClosePanel(PanelSlot& p)
{
	if (p.used)
		H9Min_Gone(h9min::PANEL, p.live.id);
	p.min = p.rolled = false;
	p.used = false;
	p.committed = false;
	p.building = false;
	p.shown = false;
}

void OpPanel()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	const int flags = READ_BYTE();
	const int anchor = READ_BYTE();
	const int x = READ_SHORT();
	const int y = READ_SHORT();
	const int w = READ_SHORT();
	const int h = READ_SHORT();
	char art[H9V_CTRL_TEXT];
	ReadText(art, sizeof(art), false, false);
	const int timeout = READ_BYTE();
	if (!READ_OK())
		return;
	// Duel's question is a window of the new look: with TS's own look the server is told to put it as text (src/ts_duel.sma)
	if (0 == strcmp(id, "duel.ask") && h9customvgui::Stock())
	{
		SendReply(id, 9, "1");
		return;
	}

	PanelSlot* p = FindPanel(id);
	if (!p)
	{
		for (PanelSlot& c : s_Panels)
		{
			if (!c.used)
			{
				p = &c;
				break;
			}
		}
		if (!p)
			return; // eight open already: the client's limit
		memset(p, 0, sizeof(*p));
		p->used = true;
		memcpy(p->live.id, id, sizeof(id));
	}
	memset(&p->build, 0, sizeof(p->build));
	p->build.used = true;
	memcpy(p->build.id, id, sizeof(id));
	p->build.flags = flags;
	p->build.anchor = Clamp(anchor, 0, 8);
	p->build.x = x;
	p->build.y = y;
	p->build.w = Max(0, w);
	p->build.h = Max(0, h);
	strncpy(p->build.art, art, sizeof(p->build.art) - 1);
	p->build.timeout = timeout;
	p->building = true;
}

void OpCtrl()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	H9CtrlDef c;
	memset(&c, 0, sizeof(c));
	const int number = READ_BYTE();
	c.type = READ_BYTE();
	c.anchor = Clamp(READ_BYTE(), 0, 8);
	c.x = READ_SHORT();
	c.y = READ_SHORT();
	c.w = Max(0, READ_SHORT());
	c.h = Max(0, READ_SHORT());
	c.font = Clamp(READ_BYTE(), 0, 3);
	c.align = Clamp(READ_BYTE(), 0, 2);
	c.r = READ_BYTE();
	c.g = READ_BYTE();
	c.b = READ_BYTE();
	c.a = READ_BYTE();
	c.flags = READ_BYTE();
	c.key = READ_BYTE();
	ReadText(c.text, sizeof(c.text), false, c.type != H9V_CTRL_IMAGE);
	if (!READ_OK())
		return;
	if (number < 1 || number > H9V_MAX_CTRLS || c.type < H9V_CTRL_LABEL || c.type > H9V_CTRL_PROGRESS)
		return; // a text entry, or nothing this client draws
	if (c.key < 0 || c.key > 10)
		c.key = 0;
	c.used = true;

	PanelSlot* p = FindPanel(id);
	if (!p)
		return;
	if (!p->building)
	{
		// A control after the COMMIT: the panel is built again from what it shows.
		p->build = p->live;
		p->building = true;
	}
	p->build.ctrls[number] = c;
}

void ApplySet(H9PanelDef& d, int number, int what, int value, const char* text, int r, int g, int b, int a)
{
	H9CtrlDef& c = d.ctrls[number];
	if (!c.used)
		return;
	switch (what)
	{
	case 1:
		strncpy(c.text, text, sizeof(c.text) - 1);
		c.text[sizeof(c.text) - 1] = 0;
		break;
	case 2:
		c.flags = value ? (c.flags & ~1) : (c.flags | 1);
		break;
	case 3:
		c.flags = value ? (c.flags & ~2) : (c.flags | 2);
		break;
	case 4:
		c.value = Clamp(value, 0, 1000);
		break;
	case 5:
		c.r = r;
		c.g = g;
		c.b = b;
		c.a = a;
		break;
	case 6:
		if (c.type == H9V_CTRL_IMAGE)
		{
			strncpy(c.text, text, sizeof(c.text) - 1);
			c.text[sizeof(c.text) - 1] = 0;
		}
		break;
	default:
		break;
	}
}

void OpSet()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false))
		return;
	const int number = READ_BYTE();
	const int what = READ_BYTE();
	int value = 0, r = 0, g = 0, b = 0, a = 0;
	char text[H9V_CTRL_TEXT];
	text[0] = 0;
	switch (what)
	{
	case 1:
	case 6:
		ReadText(text, sizeof(text), false, what == 1);
		break;
	case 2:
	case 3:
		value = READ_BYTE();
		break;
	case 4:
		value = READ_SHORT();
		break;
	case 5:
		r = READ_BYTE();
		g = READ_BYTE();
		b = READ_BYTE();
		a = READ_BYTE();
		break;
	default:
		return;
	}
	if (!READ_OK() || number < 1 || number > H9V_MAX_CTRLS)
		return;
	PanelSlot* p = FindPanel(id);
	if (!p)
		return;
	if (p->committed)
	{
		ApplySet(p->live, number, what, value, text, r, g, b, a);
		p->dirty = true;
	}
	if (p->building)
		ApplySet(p->build, number, what, value, text, r, g, b, a);
}

void OpShowHide(bool show)
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false) || !READ_OK())
		return;
	PanelSlot* p = FindPanel(id);
	if (p && p->committed)
	{
		if (show && !p->shown)
			p->order = NextOrder();
		p->shown = show;
	}
}

void OpClose()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, true) || !READ_OK())
		return;
	const int n = (int)strlen(id);
	const bool all = id[n - 1] == '*';
	for (PanelSlot& p : s_Panels)
	{
		if (!p.used)
			continue;
		if (all ? 0 == strncmp(p.live.id, id, n - 1) : 0 == strcmp(p.live.id, id))
			ClosePanel(p);
	}
}

void OpCommit()
{
	char id[H9V_ID_LEN];
	if (!ReadId(id, false) || !READ_OK())
		return;
	PanelSlot* p = FindPanel(id);
	if (!p || !p->building)
		return;
	p->live = p->build;
	p->building = false;
	if (!p->committed || !p->shown)
	{
		p->opened = gHUD.m_flTime;
		p->order = NextOrder();
		if (Windowed(id))
			H9Min_Opened(h9min::PANEL, id);
	}
	p->committed = true;
	p->shown = true;
	p->dirty = true;
	char key[h9win::KEY_LEN];
	snprintf(key, sizeof(key), "p.%s", id);
	p->win = H9Win_Add(key, h9win::MENU);
}

// MARK: BYTE slot (0 takes every mark down), BYTE owner (3 takes this one down), BYTE state, BYTE side, BYTE pct,
// SHORT x, y, z, STRING label.
void OpMark()
{
	const int slot = READ_BYTE();
	const int owner = READ_BYTE();
	const int state = READ_BYTE();
	const int side = READ_BYTE();
	const int pct = READ_BYTE();
	const int x = READ_SHORT();
	const int y = READ_SHORT();
	const int z = READ_SHORT();
	char label[H9V_MARK_TEXT];
	ReadText(label, sizeof(label), false, false);
	if (!READ_OK() || slot < 0 || slot > H9V_MAX_MARKS || owner > 3)
		return;
	if (slot == 0)
	{
		for (H9Mark& m : s_Marks)
			m.used = false;
		return;
	}
	H9Mark& m = s_Marks[slot];
	if (owner == 3)
	{
		m.used = false;
		return;
	}
	m.used = true;
	m.owner = owner;
	m.state = Clamp(state, 0, 2);
	m.side = Clamp(side, 0, 4);
	m.pct = Clamp(pct, 0, 100);
	m.x = (float)x;
	m.y = (float)y;
	m.z = (float)z;
	memcpy(m.label, label, sizeof(m.label));
	m.label[sizeof(m.label) - 1] = 0;
	m.at = gHUD.m_flTime;
}

// ---- the message ------------------------------------------------------------------------------

// H9Look (protocol 5): byte 1, byte flags (bit 0: no teammate's name, the server shows a plaque of him; bit 1: no name at all; bit 2: no green dot over a
// teammate; bit 4: the server says with bit 3 whether the match mode plays on this map). The server says it again every few seconds.
int __MsgFunc_H9Look(const char* pszName, int iSize, void* pbuf)
{
	if (iSize < 2)
		return 1;
	BEGIN_READ(pbuf, iSize);
	if (READ_BYTE() != 1)
		return 1;
	const int flags = READ_BYTE();
	if (!READ_OK())
		return 1;
	s_bLookMate = (flags & 1) != 0;
	s_bLookAll = (flags & 2) != 0;
	s_bLookDots = (flags & 4) != 0;
	if ((flags & 16) != 0) // this server says whether the match mode plays here (bit 3)
		H9MatchUi_Heard((flags & 8) != 0);
	s_flLookAt = gHUD.m_flTime;
	return 1;
}

int __MsgFunc_H9Vgui(const char* pszName, int iSize, void* pbuf)
{
	if (iSize <= 0 || iSize > H9V_MAX_MSG || !Enabled())
		return 1;

	// At most H9V_MAX_RATE a second; the rest are dropped, and said once.
	const float now = gHUD.m_flTime;
	if (now - s_flRateStart >= 1.0f || now < s_flRateStart)
	{
		s_flRateStart = now;
		s_iRateCount = 0;
	}
	if (++s_iRateCount > H9V_MAX_RATE)
	{
		if (!s_bRateWarned)
		{
			s_bRateWarned = true;
			gEngfuncs.Con_Printf("H9 VGUI: the server sends more than %d panel messages a second; the rest are dropped\n", H9V_MAX_RATE);
		}
		return 1;
	}

	BEGIN_READ(pbuf, iSize);
	switch (READ_BYTE())
	{
	case H9V_OP_MENU:
		OpMenu();
		break;
	case H9V_OP_ROWS:
		OpRows();
		break;
	case H9V_OP_TWIN:
		OpTwin();
		break;
	case H9V_OP_PANEL:
		OpPanel();
		break;
	case H9V_OP_CTRL:
		OpCtrl();
		break;
	case H9V_OP_SET:
		OpSet();
		break;
	case H9V_OP_SHOW:
		OpShowHide(true);
		break;
	case H9V_OP_HIDE:
		OpShowHide(false);
		break;
	case H9V_OP_CLOSE:
		OpClose();
		break;
	case H9V_OP_COMMIT:
		OpCommit();
		break;
	case H9V_OP_NOTICE:
		OpNotice();
		break;
	case H9V_OP_STATUS:
		OpStatus();
		break;
	case H9V_OP_MARK:
		OpMark();
		break;
	default:
		break;
	}
	return 1;
}

// ---- every frame ------------------------------------------------------------------------------

void CloseAll(bool forgetMenus = true)
{
	s_bLookMate = false;
	s_bLookAll = false;
	s_bLookDots = false;
	s_flLookAt = -100.0f;
	s_bSkinned = false;
	s_bMenuRolled = false;
	if (s_pMenuPanel)
		s_pMenuPanel->SetRolled(false);
	s_Pending.valid = false;
	for (H9NoticeDef& n : s_Notices)
		n.used = false;
	for (PanelSlot& p : s_Panels)
		ClosePanel(p);
	if (forgetMenus)
		for (H9MenuDef& m : s_Menus)
			m.used = false;
	for (H9Mark& m : s_Marks)
		m.used = false;
	s_iStripTall = 0;
}

// ---- marks: where and how big ----------------------------------------------------------------

// One screen unit of a mark: the screen height over 480, and the player's cl_h9_vgui_scale, half of it.
float MarkUnit()
{
	float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	if (f < 0.5f)
		f = 0.5f;
	if (f > 2.0f)
		f = 2.0f;
	return ((float)ScreenHeight / 480.0f) * f * 0.5f;
}

// A mark's badge, in pixels across.
int MarkSize()
{
	return Max(16, (int)(30.0f * MarkUnit()));
}

// The frame round a badge, in pixels.
int MarkEdge(int size)
{
	return Max(2, size / 9);
}

bool MarksOn()
{
	return Enabled() && s_cvMarks && s_cvMarks->value != 0.0f;
}

// Whether the marks are drawn on the world, through the walls (tsm_show_zones, on until it is set to 0). The row of them under
// the top stack is cl_h9_marks_strip's.
bool ZonesOn()
{
	return !s_cvZones || s_cvZones->value != 0.0f;
}

// A badge's width in pixels: the square its size gives, or wider where its label (a word such as UPLINK) needs it, with room
// either side of the letters, so a long label sits inside its own frame and never runs into the next badge.
int BadgeWide(const H9Mark& m, int size)
{
	int text = 0;
	for (const char* p = m.label; *p; p++)
		text += gHUD.m_scrinfo.charWidths[(unsigned char)*p];
	if (text > 0)
		text++; // the label is drawn twice, a pixel apart
	return Max(size, text + 2 * Max(3, size / 5));
}

// The space between two badges of the row, frame to frame: a few pixels, so the frames of neighbours never touch.
int StripGap(int size)
{
	return 2 * MarkEdge(size) + Max(3, size / 5);
}

// Where a point of the world lands on the screen, and whether it is in view. A point out of view (to a side, above, below
// or behind) is pinned to the screen's edge, in its direction from the middle.
void MarkScreen(const H9Mark& m, int& sx, int& sy, bool& inView)
{
	Vector pos(m.x, m.y, m.z);
	float screen[3] = {0, 0, 0};
	const bool behind = 0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&pos, screen);
	if (!behind && fabsf(screen[0]) <= 1.0f && fabsf(screen[1]) <= 1.0f)
	{
		sx = (int)((1.0f + screen[0]) * 0.5f * (float)ScreenWidth);
		sy = (int)((1.0f - screen[1]) * 0.5f * (float)ScreenHeight);
		inView = true;
		return;
	}
	inView = false;
	Vector fwd, right, up;
	AngleVectors(v_angles, fwd, right, up);
	const Vector rel = pos - v_origin;
	float dx = DotProduct(rel, right);
	float dy = DotProduct(rel, up);
	if (fabsf(dx) < 1.0f && fabsf(dy) < 1.0f)
	{
		dx = 0.0f; // straight behind the player: the bottom edge
		dy = -1.0f;
	}
	const float margin = (float)MarkSize();
	const float mx = (float)ScreenWidth * 0.5f - margin;
	const float my = (float)ScreenHeight * 0.5f - margin;
	const float k = (fabsf(dx) * my > fabsf(dy) * mx) ? mx / fabsf(dx) : my / fabsf(dy);
	sx = ScreenWidth / 2 + (int)(dx * k);
	sy = ScreenHeight / 2 - (int)(dy * k);
}

// ---- the match modes' bar in the new look (h9_matchhud_v2.h) ----------------------------------
// It stands for the server's "tsm.bar", its wave notice and the row of the marks; the rest of the stack goes under it, and the player moves all of
// it as one ("notices" in cl_h9_windows).

h9match::Tags s_BarTags;     // the sides' short names, as the bar last said them
int s_iBarX, s_iBarY, s_iBarW, s_iBarH; // where it was drawn last, before the player's own move
int s_iBarDx, s_iBarDy;      // that move
bool s_bBar;                 // it stands this frame
float s_flBarAt = -1.0f;     // when it was last drawn
int s_iWaveLongest, s_iWaveLast; // the wave's clock at its longest since it last began

const H9NoticeDef* NoticeOf(const char* slot)
{
	for (const H9NoticeDef& n : s_Notices)
		if (n.used && 0 == strcmp(n.slot, slot))
			return &n;
	return nullptr;
}

bool StripOn()
{
	return s_cvStrip && s_cvStrip->value != 0.0f;
}

int CopyMarks(h9match::Mark* out)
{
	int n = 0;
	for (int i = 1; i <= H9V_MAX_MARKS; i++)
	{
		const H9Mark& m = s_Marks[i];
		if (!m.used)
			continue;
		h9match::Mark& o = out[n++];
		snprintf(o.label, sizeof(o.label), "%s", m.label);
		o.owner = m.owner, o.state = m.state, o.side = m.side, o.pct = m.pct;
	}
	return n;
}

h9match::Bar BarNow(const H9NoticeDef& n, float now)
{
	h9match::Bar b = h9match::ReadBar(n.text, NoticeClock(n, now));
	s_BarTags.Learn(b);
	return b;
}

void DrawMatchBar(float now)
{
	const H9NoticeDef* n = NoticeOf("tsm.bar");
	if (!s_bBar || !n)
		return;
	cmdui::Ui& ui = H9PanelV2_Frame();
	h9match::Painter p(ui);
	p.ox = (float)s_iBarDx;
	h9match::Mark marks[H9V_MAX_MARKS];
	const h9match::Bar b = BarNow(*n, now);
	const int num = s_bMarksShown && StripOn() ? CopyMarks(marks) : 0;
	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	const float top = fmaxf((float)sy0, ui.S(18));
	float half = 0, y = p.DrawBar(b, marks, num >= 2 ? num : 0, H9MatchUi_Side(), h9match::Painter::Accent(n->r, n->g, n->b), now, top + s_iBarDy, &half);
	if (!b.sided && num >= 2)
		y = p.Row(marks, num, y, now);
	h9match::Wave w;
	const H9NoticeDef* wave = NoticeOf("tsm.wave");
	if (wave && h9match::ReadWave(wave->text, w))
	{
		if (w.secs > s_iWaveLast)
			s_iWaveLongest = w.secs;
		s_iWaveLast = w.secs;
		ui.Fade(NoticeDrawAlpha(*wave, now) / 255.0f);
		y = p.DrawWave(w, y, s_iWaveLongest);
		ui.Fade(1.0f);
		half = fmaxf(half, ui.S(150));
	}
	s_iBarW = (int)(2 * half + 0.5f);
	s_iBarX = ScreenWidth / 2 - s_iBarW / 2;
	s_iBarY = (int)(top - ui.S(10)); // the tab on its edge
	s_iBarH = (int)y - s_iBarDy - s_iBarY;
	s_flBarAt = now;
}

bool BarFresh()
{
	const float since = gHUD.m_flTime - s_flBarAt;
	return s_bBar && s_flBarAt >= 0.0f && since >= 0.0f && since < 0.25f;
}

// The panels, made under the viewport the first time it exists (and again if it was replaced).
bool EnsurePanels()
{
	if (!gViewPort)
		return false;
	if (s_pParent == gViewPort && s_pMenuPanel)
		return true;
	s_pParent = gViewPort;
	s_pMenuPanel = new CH9MenuPanel();
	s_pMenuPanel->setParent(gViewPort);
	for (int i = 0; i < H9V_MAX_NOTICES; i++)
	{
		s_pNoticePanels[i] = new CH9NoticePanel();
		s_pNoticePanels[i]->setParent(gViewPort);
	}
	for (int i = 0; i < H9V_MAX_PANELS; i++)
	{
		s_pServerPanels[i] = new CH9ServerPanel();
		s_pServerPanels[i]->setParent(gViewPort);
	}
	return true;
}

void SyncUserinfo()
{
	if (!s_cvInfo)
		return;
	char want[8];
	// the inventory window is Apollo RP's menu as a panel: a game that keeps those as text menus, or the inventory as text, says 5; the context menu comes with the
	// inventory window (its Trade and Search are the window's), and a game that does not want it says 9; the faction window comes with both, and a game that does not want it says 10
	const bool inventory = H9ArpInv_Wanted() && (!s_cvArp || s_cvArp->value != 0.0f);
	snprintf(want, sizeof(want), "%d", Enabled() ? (inventory ? (H9ArpCtx_Wanted() ? (H9Faction_Wanted() ? H9V_PROTOCOL : H9V_PROTOCOL_NO_FACTION) : H9V_PROTOCOL_NO_CTXMENU) : H9V_PROTOCOL_NO_INVENTORY) : 0);
	if (!s_cvInfo->string || 0 != strcmp(s_cvInfo->string, want))
		gEngfuncs.Cvar_Set("_h9vgui", want);
	H9Bank_Tell(Enabled() && (!s_cvArp || s_cvArp->value != 0.0f));
	H9ArpShop_Tell(Enabled() && (!s_cvArp || s_cvArp->value != 0.0f));
	if (s_cvArp && s_cvArpInfo)
	{
		char arp[4];
		snprintf(arp, sizeof(arp), "%d", s_cvArp->value != 0.0f ? (Enabled() && H9ArpUi_On() ? (H9ArpRadar_Wanted() ? 3 : 2) : 1) : 0);
		if (!s_cvArpInfo->string || 0 != strcmp(s_cvArpInfo->string, arp))
			gEngfuncs.Cvar_Set("_h9arpvgui", arp);
	}
}

void Frame()
{
	s_iStackBottom = 0;
	SyncUserinfo();
	if (!Enabled())
		CloseAll();
	if (!EnsurePanels())
		return;

	const float now = gHUD.m_flTime;
	// H9 UI v2: on a Strategy map everything the server shows is in the command UI's look, drawn by DrawV2 from the HUD
	// on a Roleplay or an Adventure map too (cl_h9_arp_ui)
	const float ui = (H9CmdUi_On() && H9Strategy_OnMap()) || H9PanelV2_Arp() || H9MatchUi_On() ? H9PanelV2_Frame().Scale() : 0.0f;
	const bool look = ui != s_flV2;
	s_flV2 = ui;
	CH9Surface::SetV2(ui > 0.0f);
	H9TextWindow_Look(); // the message of the day's window has the same look
	const bool resized = look || ScreenWidth != s_iScreenWide || ScreenHeight != s_iScreenTall;
	s_iScreenWide = ScreenWidth;
	s_iScreenTall = ScreenHeight;

	// Drawn only while the HUD is: not in an intermission, not with the HUD hidden, not under the
	// scoreboard.
	const bool hud = (now - s_flLastHudDraw) < 0.5f && now >= s_flLastHudDraw && !gHUD.m_iIntermission;
	const bool board = gViewPort->IsScoreBoardVisible();
	const bool shown = Enabled() && hud && !board;

	// The menu: up while CHudMenu still has the menu it stands for. A minimized one goes off the strip when its time runs out, as
	// CHudMenu's own would.
	// A rolled-up one goes when its time runs out as well.
	if ((s_bMenuMin || s_bMenuRolled) && gHUD.m_Menu.m_flShutoffTime > 0 && gHUD.m_Menu.m_flShutoffTime <= gHUD.m_flTime)
	{
		if (s_bMenuRolled && !s_bMenuMin)
			s_bSkinned = false;
		s_bMenuMin = false;
		s_bMenuRolled = false;
		s_pMenuPanel->SetRolled(false);
		H9Min_GoneKind(h9min::MENU);
	}
	H9Min_Frame();
	if (s_bSkinned && !gHUD.m_Menu.m_fMenuDisplayed && !s_bMenuRolled)
		s_bSkinned = false;
	if (s_bSkinned && resized)
	{
		s_pMenuPanel->Layout();
		s_pMenuPanel->getPos(s_iMenuX, s_iMenuY);
	}
	const bool teamSel = s_bSkinned && H9TeamSel_Takes(s_Twinned.id); // drawn by the team select window, never by the panel
	if (shown && s_bSkinned && !teamSel)
	{
		int x = s_iMenuX, y = s_iMenuY, w, h;
		s_pMenuPanel->getSize(w, h);
		H9Win_Panel(s_iMenuWin, s_pMenuPanel);
		H9Win_Show(s_iMenuWin, w, h, x, y);
		s_pMenuPanel->setPos(x, y);
	}
	s_pMenuPanel->setVisible(shown && s_bSkinned && !teamSel);
	if (shown && s_bSkinned && !teamSel)
	{
		int mx = 0, my = 0, px = 0, py = 0, x0, y0, x1, y1;
		IN_GetMousePos(&mx, &my);
		s_pMenuPanel->getPos(px, py);
		s_pMenuPanel->SetMinHot(g_iVisibleMouse && s_pMenuPanel->MinBox(x0, y0, x1, y1) && mx >= px + x0 && mx < px + x1 && my >= py + y0 && my < py + y1);
		s_pMenuPanel->SetRollHot(g_iVisibleMouse && s_pMenuPanel->RollBox(x0, y0, x1, y1) && mx >= px + x0 && mx < px + x1 && my >= py + y0 && my < py + y1);
		// the choice under the mouse is lit, the one a first click marked more so (h9_vgui_mouse.h)
		s_pMenuPanel->SetRowHot(MouseOn() ? s_pMenuPanel->RowAt(mx, my) : 0);
		s_pMenuPanel->SetRowMarked(MouseOn() && s_Clicks.marked >= 1 && s_Clicks.marked <= 10 ? s_Clicks.marked : 0);
	}

	// A menu that asked for the mouse (an ARP salesman's) brings the cursor up while it is open, and a moment past its close, so a page that
	// replaces it keeps the cursor where it is; UpdateCursorState is the cursor's one owner, and M's or I's window keeps it up as ever.
	if (H9Vgui_MenuWantsCursor())
		s_flMenuCursorUntil = now + 0.6f;
	else if (s_flMenuCursorUntil > now + 0.6f)
		s_flMenuCursorUntil = -1.0f; // the clock went back (a new map)
	if (s_bMenuCursor != H9Vgui_WantsCursor())
	{
		s_bMenuCursor = !s_bMenuCursor;
		gViewPort->UpdateCursorState();
	}

	// The notices: gone when faded; the ones at the top stack from the top of the safe area, the
	// statuses first, then the rest, oldest first.
	const bool noHud = TSHud_NoHud();
	int order[H9V_MAX_NOTICES], count = 0;
	const H9NoticeDef* bar = H9MatchUi_On() && !teamSel ? NoticeOf("tsm.bar") : nullptr; // the match modes: drawn by DrawMatchBar
	s_bBar = bar && shown && !noHud;
	h9match::Wave wave;
	for (int i = 0; i < H9V_MAX_NOTICES; i++)
	{
		if (s_Notices[i].used && NoticeAlpha(s_Notices[i], now) <= 0)
			s_Notices[i].used = false;
		// Strategy's objective cluster shows the match bar's and the wave notice's lines itself (h9_sthud.h), and a vote's strip says that it is one
		const bool inCluster = (H9StHud_ObjectiveShown() || H9StHud_OwnsBar()) && (0 == strcmp(s_Notices[i].slot, "tsm.bar") || 0 == strcmp(s_Notices[i].slot, "tsm.wave"));
		const bool inStrip = H9Respawn_OwnsWatch() && 0 == strcmp(s_Notices[i].slot, "tsm.spec");
		const bool inBar = bar && (0 == strcmp(s_Notices[i].slot, "tsm.bar") || (0 == strcmp(s_Notices[i].slot, "tsm.wave") && h9match::ReadWave(s_Notices[i].text, wave)));
		if (!s_Notices[i].used || inCluster || inStrip || inBar || teamSel)
		{
			s_pNoticePanels[i]->setVisible(false);
			continue;
		}
		order[count++] = i;
	}
	auto before = [](int a, int b) {
		if (s_Notices[a].status != s_Notices[b].status)
			return s_Notices[a].status;
		return s_iNoticeOrder[a] < s_iNoticeOrder[b];
	};
	for (int a = 1; a < count; a++)
	{
		for (int b = a; b > 0 && before(order[b], order[b - 1]); b--)
		{
			const int t = order[b];
			order[b] = order[b - 1];
			order[b - 1] = t;
		}
	}
	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	sy0 = Max(sy0, H9StHud_ObjectiveBottom()); // under Strategy's objective cluster
	int stackY = sy0;
	int stackEnd = 0; // the lowest edge of what shows in the top stack
	int stackX0 = ScreenWidth, stackX1 = 0; // and its sides
	int stackTop = sy0;
	if (BarFresh()) // the match bar is the stack's first; where the player has put it, it is in the frame's own measure here
	{
		stackY = Max(stackY, s_iBarY + s_iBarH);
		stackTop = s_iBarY, stackEnd = s_iBarY + s_iBarH, stackX0 = s_iBarX, stackX1 = s_iBarX + s_iBarW;
	}
	bool first = true;
	int mx0, my0 = 0, mw, mh = 0;
	const bool stratWin = H9Strategy_OnMap() && H9CmdUi_On() && (H9StTab_Box(mx0, my0, mw, mh) || H9Vgui_MenuWindow(mx0, my0, mw, mh));
	for (int k = 0; k < count; k++)
	{
		const int i = order[k];
		CH9NoticePanel* p = s_pNoticePanels[i];
		const H9NoticeDef& n = s_Notices[i];
		// A status's clock counts down here, a second at a time, from the one message.
		const int left = NoticeClock(n, now);
		if (left != s_iNoticeLeft[i])
		{
			s_iNoticeLeft[i] = left;
			s_bNoticeDirty[i] = true;
		}
		if (s_bNoticeDirty[i] || resized)
		{
			H9NoticeDef shown = n;
			if (n.status)
				FormatClock(shown.text, sizeof(shown.text), n.text, left);
			p->SetNotice(shown);
			// The first banner at the top keeps above 0.25 of the height, where the engine's centre
			// print and a stats plugin's kill lines begin, where the band leaves it 40 px for that.
			const bool atTop = n.anchor != H9V_C;
			const int room = ScreenHeight / 4 - stackY;
			p->Layout(atTop && first && room >= 40 ? room : 0);
			s_bNoticeDirty[i] = false;
		}
		int wide, tall;
		p->getSize(wide, tall);
		if (stratWin && n.anchor != H9V_C && stackY + tall > my0 && stackY < my0 + mh)
		{
			p->setVisible(false); // it would stand on the Strategy window's head, which says the time itself
			continue;
		}
		int x = (ScreenWidth - wide) / 2, y;
		if (n.anchor == H9V_C)
		{
			y = Clamp(n.y, 0, 1000) * ScreenHeight / 1000 - tall / 2;
			// Not over the crosshair: above it if there is room, else below it.
			const int cy0 = ScreenHeight / 2 - ScreenHeight * 6 / 100, cy1 = ScreenHeight / 2 + ScreenHeight * 6 / 100;
			if (y < cy1 && y + tall > cy0)
				y = (cy0 - 4 - tall >= sy0) ? cy0 - 4 - tall : cy1 + 4;
			y = Clamp(y, sy0, Max(sy0, sy1 - tall));
		}
		else
		{
			// The stack goes on below the crosshair box when the next one would reach into it.
			y = stackY;
			const int cy0 = ScreenHeight / 2 - ScreenHeight * 6 / 100, cy1 = ScreenHeight / 2 + ScreenHeight * 6 / 100;
			const int cx0 = ScreenWidth / 2 - ScreenWidth * 12 / 100, cx1 = ScreenWidth / 2 + ScreenWidth * 12 / 100;
			if (y < cy1 && y + tall > cy0 && x < cx1 && x + wide > cx0)
				y = cy1 + 4;
			stackY = y + tall + 4;
			first = false;
		}
		if (shown && !noHud && n.anchor == H9V_C)
		{
			H9Win_Panel(s_iNoticeWin[i], p);
			H9Win_Show(s_iNoticeWin[i], wide, tall, x, y);
		}
		p->setPos(x, y);
		p->SetAlpha(NoticeDrawAlpha(n, now));
		p->setVisible(shown && !noHud);
		if (shown && !noHud && n.anchor != H9V_C)
		{
			H9Win_Panel(s_iStackWin, p, i);
			stackEnd = Max(stackEnd, y + tall);
			stackX0 = Min(stackX0, x);
			stackX1 = Max(stackX1, x + wide);
		}
	}
	if (stackEnd > 0)
	{
		// the stack is moved as one; away from its own place it is no more what the rest of the top stands under
		int x = stackX0, y = stackTop;
		H9Win_Show(s_iStackWin, stackX1 - stackX0, stackEnd - stackTop, x, y);
		s_iBarDx = x - stackX0, s_iBarDy = y - stackTop;
		if (x != stackX0 || y != stackTop)
		{
			for (int k = 0; k < count; k++)
			{
				if (s_Notices[order[k]].anchor == H9V_C)
					continue;
				int px, py;
				s_pNoticePanels[order[k]]->getPos(px, py);
				s_pNoticePanels[order[k]]->setPos(px + x - stackX0, py + y - stackTop);
			}
			stackEnd = 0;
		}
	}

	// The server panels: their time out, then each where its anchor puts it.
	for (int i = 0; i < H9V_MAX_PANELS; i++)
	{
		PanelSlot& s = s_Panels[i];
		CH9ServerPanel* p = s_pServerPanels[i];
		if (s.used && s.committed && s.live.timeout > 0 && now - s.opened > (float)s.live.timeout)
			ClosePanel(s);
		if (!s.used || !s.committed)
		{
			p->setVisible(false);
			continue;
		}
		if (s.dirty || resized)
		{
			p->SetDef(s.live);
			p->getPos(s.x, s.y);
			s.dirty = false;
		}
		const bool window = Windowed(s.live.id) && H9Min_On();
		p->SetChrome(window ? CH9Surface::TB_CLOSE | CH9Surface::TB_MIN | CH9Surface::TB_ROLL : 0, window && s.rolled);
		// cl_h9_show_reinforce 0: the list of teammates waiting for the wave (the server's "tsm.wait" panel) stays hidden
		const bool hidden = s_cvReinforce && s_cvReinforce->value == 0.0f && 0 == strcmp(s.live.id, "tsm.wait") || s.min ||
			(H9Strategy_OnMap() && 0 == strcmp(s.live.id, "tsm.wait")); // Strategy says how many wait, never who
		p->setVisible(shown && !noHud && s.shown && !hidden);
		if (shown && !noHud && s.shown && !hidden)
		{
			const bool stands = s.rolled && s.rx >= 0;
			int x = stands ? s.rx : s.x, y = stands ? s.ry : s.y, w, h;
			p->getSize(w, h);
			H9Win_Panel(s.win, p);
			H9Win_Show(s.win, w, h, x, y);
			p->setPos(x, y);
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			p->SetTitleBoxHot(g_iVisibleMouse ? p->TitleBoxHit(mx, my) : 0);
			p->SetButtonHot(MouseOn() ? p->ButtonAt(mx, my) : 0);
			p->SetButtonMarked(MouseOn() && s_Clicks.marked > 1000 + 100 * i && s_Clicks.marked < 1100 + 100 * i ? s_Clicks.marked - 1000 - 100 * i : 0);
		}
		// A panel anchored along the top, still in the top quarter and reaching into the middle half of the screen, where the stack is
		// centred, belongs to the top stack. One in a corner that stops short of the middle half (the Officer's waiting list at the top
		// right) is beside the stack and pushes nothing down: the row of marks keeps its place as the list grows and shrinks.
		if (shown && !noHud && s.shown && !hidden && s.live.anchor >= H9V_TL && s.live.anchor <= H9V_TR && !H9Win_Placed(s.win))
		{
			int px, py, pw, ph;
			p->getPos(px, py);
			p->getSize(pw, ph);
			if (py < ScreenHeight / 4 && px < ScreenWidth * 3 / 4 && px + pw > ScreenWidth / 4)
				stackEnd = Max(stackEnd, py + ph);
		}
	}

	// The marks: the ones nothing has refreshed go; the row of them goes under the notices, and TS's own notices beneath it.
	int marks = 0;
	for (int i = 1; i <= H9V_MAX_MARKS; i++)
	{
		if (s_Marks[i].used && now - s_Marks[i].at > H9V_MARK_LIFE)
			s_Marks[i].used = false;
		if (s_Marks[i].used)
			marks++;
	}
	s_bMarksShown = shown && !noHud && MarksOn() && marks > 0 && !(teamSel && H9MatchUi_On()); // the side window stands over them there
	s_iStripTall = 0;
	if (s_bMarksShown && marks >= 2 && StripOn() && H9MatchUi_On())
	{
		if (!bar) // else they stand in the bar
		{
			s_iStripTall = H9PanelV2_Frame().Si(h9match::Painter::ROW_H);
			s_iStripY = stackEnd > 0 ? stackEnd + 2 : Max(sy0, H9PanelV2_Frame().Si(18));
			stackEnd = s_iStripY + s_iStripTall;
		}
	}
	else if (s_bMarksShown && marks >= 2 && StripOn())
	{
		const int size = Max(12, MarkSize() * 3 / 4);
		const int gap = StripGap(size);
		int across = 0;
		for (int i = 1; i <= H9V_MAX_MARKS; i++)
			if (s_Marks[i].used)
				across += BadgeWide(s_Marks[i], size);
		s_iStripWide = across + (marks - 1) * gap;
		s_iStripTall = size + 2 * MarkEdge(size) + 2 + Max(3, size / 8) + 2; // the badge, its frame and the bar under it
		s_iStripY = stackEnd > 0 ? stackEnd + 2 : sy0;
		stackEnd = s_iStripY + s_iStripTall;
	}
	stackEnd = Max(stackEnd, H9StHud_ObjectiveBottom());
	s_iStackBottom = stackEnd > 0 ? stackEnd + 4 : 0;
}

// The panels in the UI v2 look, each where Frame() put it: the notices, the server panels, the menu over them.
class CHudH9PanelsV2 : public CHudBase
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
		if (!CH9Surface::V2() || !s_pMenuPanel || !Enabled())
			return true;
		DrawMatchBar(gHUD.m_flTime);
		cmdui::Ui& ui = H9PanelV2_Frame();
		for (int i = 0; i < H9V_MAX_NOTICES; i++)
			if (s_pNoticePanels[i]->isVisible())
				s_pNoticePanels[i]->DrawV2(ui);
		for (int i = 0; i < H9V_MAX_PANELS; i++)
			if (s_pServerPanels[i]->isVisible())
				s_pServerPanels[i]->DrawV2(ui);
		if (s_pMenuPanel->isVisible())
			s_pMenuPanel->DrawV2(ui);
		return true;
	}
};
CHudH9PanelsV2 s_V2Hud;

// ---- marks: drawing --------------------------------------------------------------------------

void SideColour(int side, int& r, int& g, int& b)
{
	if (H9Strategy_TeamColour(side, r, g, b))
		return;
	if (side == 1)
	{
		r = 0;
		g = 170;
		b = 255;
	}
	else if (side == 2)
	{
		r = 255;
		g = 70;
		b = 60;
	}
	else
	{
		r = 225;
		g = 225;
		b = 225;
	}
}

// One badge centred on cx, cy: the label on the owner's colour (yellow and white by turns while it is contested), and under
// it, while a side is taking it, the bar of how far it has got in that side's colour.
void DrawBadge(int cx, int cy, int size, const H9Mark& m, bool blink, int alpha)
{
	int r, g, b;
	SideColour(m.owner, r, g, b);
	if (m.state == 2 && blink)
	{
		r = 255;
		g = 220;
		b = 80;
	}
	const int half = size / 2;
	const int edge = MarkEdge(size);
	const int across = BadgeWide(m, size);
	const int left = cx - across / 2;
	// The owner's colour as a frame round a dark fill of it: the label is drawn additively, so it shows only over a dark ground.
	gEngfuncs.pfnFillRGBABlend(left - edge, cy - half - edge, across + 2 * edge, size + 2 * edge, r, g, b, alpha);
	gEngfuncs.pfnFillRGBABlend(left, cy - half, across, size, r * 25 / 100, g * 25 / 100, b * 25 / 100, alpha);

	int wide = 0;
	for (const char* p = m.label; *p; p++)
		wide += gHUD.m_scrinfo.charWidths[(unsigned char)*p];
	// twice, a pixel apart, for a heavier letter
	const int tx = cx - wide / 2, ty = cy - gHUD.m_scrinfo.iCharHeight / 2;
	TSHud_DrawString(tx, ty, ScreenWidth, m.label, 255, 255, 255);
	TSHud_DrawString(tx + 1, ty, ScreenWidth, m.label, 255, 255, 255);

	if (m.state != 0 && m.pct > 0)
	{
		const int bar = Max(3, size / 8);
		int tr, tg, tb;
		SideColour(m.side, tr, tg, tb);
		const int by = cy + half + edge + 2;
		gEngfuncs.pfnFillRGBABlend(left, by, across, bar, 0, 0, 0, alpha * 190 / 255);
		gEngfuncs.pfnFillRGBABlend(left, by, across * m.pct / 100, bar, tr, tg, tb, alpha);
	}
}

// The marks, every HUD frame: each on its point of the world (or the edge of the screen), and the row under the stack.
void DrawMarks(float now)
{
	if (!s_bMarksShown)
		return;
	if (H9MatchUi_On())
	{
		h9match::Painter p(H9PanelV2_Frame());
		h9match::Mark list[H9V_MAX_MARKS];
		const int num = CopyMarks(list);
		int at = 0;
		for (int i = 1; i <= H9V_MAX_MARKS && ZonesOn(); i++)
		{
			if (!s_Marks[i].used)
				continue;
			const h9match::Mark& m = list[at++];
			int sx, sy;
			bool inView;
			MarkScreen(s_Marks[i], sx, sy, inView);
			const float room = p.MarkHalfW(m, inView) + 2;
			p.WorldMark(m, fminf(fmaxf((float)sx, room), ScreenWidth - room), (float)sy, inView, now);
		}
		if (s_iStripTall > 0)
			p.Row(list, num, (float)s_iStripY, now);
		return;
	}
	const bool blink = ((int)(now * 4.0f) & 1) != 0;
	const int size = MarkSize();
	for (int i = 1; i <= H9V_MAX_MARKS && ZonesOn(); i++)
	{
		const H9Mark& m = s_Marks[i];
		if (!m.used)
			continue;
		int sx, sy;
		bool inView;
		MarkScreen(m, sx, sy, inView);
		const int badge = inView ? size : size * 3 / 4;
		// a wide label keeps its whole frame on the screen
		const int room = BadgeWide(m, badge) / 2 + MarkEdge(badge);
		sx = Clamp(sx, room, ScreenWidth - room);
		DrawBadge(sx, sy, badge, m, blink, inView ? 235 : 180);
	}

	if (s_iStripTall > 0)
	{
		const int small = Max(12, size * 3 / 4);
		const int gap = StripGap(small);
		int left = (ScreenWidth - s_iStripWide) / 2;
		const int y = s_iStripY + MarkEdge(small) + small / 2;
		for (int i = 1; i <= H9V_MAX_MARKS; i++)
		{
			const H9Mark& m = s_Marks[i];
			if (!m.used)
				continue;
			const int across = BadgeWide(m, small);
			DrawBadge(left + across / 2, y, small, m, blink, 235);
			left += across + gap;
		}
	}
}

class CHudH9Vgui : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		return true;
	}
	bool Draw(float flTime) override
	{
		s_flLastHudDraw = flTime;
		DrawMarks(flTime);
		return true;
	}
	void Think() override
	{
		Frame();
	}
	void Reset() override
	{
		// A respawn closes the server panels that do not ask to stay (PANEL flag 2).
		for (PanelSlot& p : s_Panels)
		{
			if (p.used && (p.live.flags & 2) == 0)
				ClosePanel(p);
		}
	}
	void InitHUDData() override
	{
		// A new map, or a new server. The menu definitions stay: the server sends one once and re-offers the menu with only a TWIN while its
		// cache holds (h9_vgui.inc), and a map change keeps this game connected, so the first menu of the new map can arrive BEFORE this
		// InitHUD. Forgetting it here left that menu, and every re-offer, to the text menu. A new server starts with a cold cache and sends
		// each definition again before its first TWIN.
		CloseAll(false);
		s_BarTags = h9match::Tags();
		s_flBarAt = -1.0f;
		s_iWaveLongest = s_iWaveLast = 0;
	}
};
CHudH9Vgui s_Hud;
} // namespace

// ---- the hooks --------------------------------------------------------------------------------

void H9Vgui_Init()
{
	if (s_bInited)
		return;
	H9Min_Init();
	H9Vgui_MinRegister();
	s_bInited = true;
	s_cvEnabled = CVAR_CREATE("cl_h9_vgui", "1", FCVAR_ARCHIVE);
	CVAR_CREATE("cl_h9_vgui_scale", "1", FCVAR_ARCHIVE);
	h9theme::Init(); // cl_h9_vgui_r, _g, _b and cl_h9_vgui_color: the colour of the panels
	h9customvgui::Init(); // h9_customvgui: H9's purple, or TS 3.0's own colours (h9_customvgui.h)
	s_cvTop = CVAR_CREATE("cl_h9_vgui_top", "0", FCVAR_ARCHIVE);
	s_cvMarks = CVAR_CREATE("cl_h9_marks", "1", FCVAR_ARCHIVE);
	s_cvStrip = CVAR_CREATE("cl_h9_marks_strip", "1", FCVAR_ARCHIVE);
	s_cvZones = CVAR_CREATE("tsm_show_zones", "1", FCVAR_ARCHIVE);
	s_cvReinforce = CVAR_CREATE("cl_h9_show_reinforce", "1", FCVAR_ARCHIVE);
	s_cvInfo = CVAR_CREATE("_h9vgui", Enabled() ? "1" : "0", FCVAR_USERINFO);
	s_cvArp = CVAR_CREATE("cl_h9_arpvgui", "1", FCVAR_ARCHIVE);
	s_cvMouse = CVAR_CREATE("cl_h9_vgui_mouse", "1", FCVAR_ARCHIVE);
	s_cvTwoClicks = CVAR_CREATE("cl_h9_menu_doubleclick", "0", FCVAR_ARCHIVE); // 1: the first click on a menu's row or a panel's button marks it, the second picks it
	s_cvNpcCursor = CVAR_CREATE("cl_h9_npc_cursor", "1", FCVAR_ARCHIVE);
	s_cvArpInfo = CVAR_CREATE("_h9arpvgui", "1", FCVAR_USERINFO);
	s_cvAim = CVAR_CREATE("cl_h9_aimplaque", "1", FCVAR_ARCHIVE);
	gEngfuncs.pfnHookUserMsg("H9Vgui", __MsgFunc_H9Vgui);
	gEngfuncs.pfnHookUserMsg("H9Look", __MsgFunc_H9Look);
	H9Win_Init(); // cl_h9_windows and h9_windows_reset: where the player has put the windows (h9_windows.h)
	s_iStackWin = H9Win_Add("notices", h9win::HUD);
	s_iMenuWin = H9Win_Add("menu", h9win::MENU);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Vgui_InitV2()
{
	s_V2Hud.Init();
	gHUD.AddHudElem(&s_V2Hud);
}

const char* H9Vgui_MatchTag(int side)
{
	return side == 1 || side == 2 ? s_BarTags.tag[side - 1] : "";
}

bool H9Vgui_MatchBar(int& x, int& y, int& w, int& h)
{
	if (!BarFresh() || s_iBarDx != 0 || s_iBarDy != 0) // away from its own place nothing at the top stands under it
		return false;
	x = s_iBarX, y = 0, w = s_iBarW, h = s_iBarY + s_iBarH;
	return true;
}

bool H9Vgui_CentreText(const char* text)
{
	const float now = gHUD.m_flTime;
	if (!text || !Enabled() || !H9MatchUi_On() || TSHud_NoHud() || gHUD.m_iIntermission || now < s_flLastHudDraw || now - s_flLastHudDraw > 0.5f)
		return false;
	H9NoticeDef n;
	memset(&n, 0, sizeof(n));
	n.style = H9V_NOTICE_TEXT;
	n.anchor = H9V_C;
	n.y = 330; // the engine's own begins at 0.35 of the height
	n.hold = 2.5f;
	n.fade = 0.3f;
	n.value = n.clock = -1;
	size_t o = 0;
	for (const char* c = text; *c && o + 1 < sizeof(n.text); c++)
		if (*c == '\n' || (unsigned char)*c >= ' ')
			n.text[o++] = *c;
	while (o > 0 && (n.text[o - 1] == '\n' || n.text[o - 1] == ' '))
		n.text[--o] = 0;
	StoreNotice("centre", n);
	return true;
}

bool H9Look_HideAimName(bool teammate)
{
	if (!Enabled() || !AimPlaqueOn())
		return false;
	const float now = gHUD.m_flTime;
	if (now < s_flLookAt || now - s_flLookAt > LOOK_LIFE)
		return false;
	return s_bLookAll || (teammate && s_bLookMate);
}

bool H9Look_HideTeamDots()
{
	if (!Enabled() || !AimPlaqueOn())
		return false;
	const float now = gHUD.m_flTime;
	if (now < s_flLookAt || now - s_flLookAt > LOOK_LIFE)
		return false;
	return s_bLookDots;
}

bool H9Vgui_MenuArrived(int keys, const char* text)
{
	const bool pending = s_Pending.valid && gHUD.m_flTime - s_Pending.at < 2.0f && gHUD.m_flTime >= s_Pending.at;
	s_Pending.valid = false;
	const bool wasUp = s_bSkinned;
	s_bSkinned = false;
	// a new menu takes the place of one that was minimized or rolled up: that one is gone, and this one is shown whole
	s_bMenuMin = false;
	s_bMenuRolled = false;
	if (s_pMenuPanel)
		s_pMenuPanel->SetRolled(false);
	H9Min_GoneKind(h9min::MENU);
	const H9MenuDef* m = nullptr;
	if (pending && Enabled() && text && (keys & 0x3FF) == s_Pending.keys && Crc16(text) == s_Pending.crc)
		m = FindMenu(s_Pending.id);
	if (Enabled() && (!m || m->numRows <= 0) && H9TeamSel_IsSideText(text) && EnsurePanels())
	{
		// the side menu without its panel's rows (they came before this game could keep them): the team select window needs none
		memset(&s_Twinned, 0, sizeof(s_Twinned));
		s_Twinned.used = true;
		strncpy(s_Twinned.id, "tsm.side", H9V_ID_LEN - 1);
		s_Twinned.keys = keys & 0x3FF;
		s_bSkinned = true;
		s_iMenuOrder = NextOrder();
		return true;
	}
	if (!m || m->numRows <= 0 || !EnsurePanels())
		return false;
	s_Twinned = *m;
	s_pMenuPanel->SetMenu(s_Twinned);
	s_Clicks = h9vmouse::Clicks(); // a mark on the menu before is no mark on this one
	if (!wasUp) // one that only took its own place anew can be clicked at once
		s_flMenuUpAt = gHUD.m_flTime;
	s_pMenuPanel->getPos(s_iMenuX, s_iMenuY);
	s_bSkinned = true;
	s_iMenuOrder = NextOrder();
	if (!H9TeamSel_Takes(s_Twinned.id)) // that window is not minimized
		H9Min_Opened(h9min::MENU, "");
	return true;
}

// The lines of a text menu as a panel's rows: "3. Sandbags  40 cr" is the row of key 3, off where the menu does not take that key; the first
// other line is the title, the rest are plain rows; an empty line is a gap over the next.
static void RowsOfText(int keys, const char* text, H9MenuDef& m)
{
	memset(&m, 0, sizeof(m));
	m.used = true;
	m.keys = keys & 0x3FF;
	strncpy(m.id, "text", H9V_ID_LEN - 1);
	bool gap = false;
	while (*text && m.numRows < H9V_MAX_ROWS)
	{
		char line[96];
		int n = 0, tone = 0;
		for (; *text && *text != '\n'; text++)
		{
			if (*text == '\\' && text[1] && text[1] != '\n')
			{
				text++;
				if (n == 0 || *text == 'r') // the line's own colour is the one before its first letter
					tone = *text;
				continue;
			}
			if ((unsigned char)*text >= ' ' && n < (int)sizeof(line) - 1 && (n > 0 || *text != ' '))
				line[n++] = *text;
		}
		if (*text)
			text++;
		while (n > 0 && line[n - 1] == ' ')
			n--;
		line[n] = 0;
		if (n == 0)
		{
			gap = m.numRows > 0;
			continue;
		}
		H9MenuRow r;
		memset(&r, 0, sizeof(r));
		const char* s = line;
		int d = 0;
		while (d < 2 && line[d] >= '0' && line[d] <= '9')
			d++;
		if (d > 0 && line[d] == '.' && atoi(line) <= 10)
		{
			const int k = atoi(line);
			r.key = k == 0 ? 10 : k;
			if ((keys & (1 << (r.key - 1))) == 0)
				r.flags |= H9V_ROW_OFF;
			s = line + d + 1;
		}
		else if (line[0] == '#' && line[1] == '.')
			s = line + 2, r.flags |= H9V_ROW_OFF;
		while (*s == ' ')
			s++;
		if (r.key == 0 && !m.title[0] && m.numRows == 0)
		{
			strncpy(m.title, s, H9V_TITLE_LEN - 1);
			continue;
		}
		if (gap)
			r.flags |= H9V_ROW_GAP;
		gap = false;
		if (tone == 'd' && r.key == 0)
			r.flags |= H9V_ROW_DIM;
		if (tone == 'r' && r.key == 0)
			r.flags |= H9V_ROW_RED;
		// what does not fit the label goes to the row's right side, cut at a space
		int len = (int)strlen(s), cut = len;
		if (len > H9V_ROW_TEXT - 1)
		{
			cut = H9V_ROW_TEXT - 1;
			while (cut > 12 && s[cut] != ' ')
				cut--;
			if (s[cut] != ' ')
				cut = H9V_ROW_TEXT - 1;
			strncpy(r.detail, s + cut + (s[cut] == ' ' ? 1 : 0), H9V_ROW_TEXT - 1);
		}
		memcpy(r.label, s, cut);
		m.rows[m.numRows++] = r;
	}
	if (!m.title[0])
		strncpy(m.title, "Menu", H9V_TITLE_LEN - 1);
}

void H9Vgui_MenuText(int keys, const char* text)
{
	if (s_bSkinned || !text || !Enabled() || !((H9CmdUi_On() && H9Strategy_OnMap()) || H9MatchUi_On()) || !EnsurePanels())
		return;
	H9MenuDef m;
	RowsOfText(keys, text, m);
	if (m.numRows <= 0)
		return;
	s_Twinned = m;
	s_pMenuPanel->SetMenu(s_Twinned);
	s_Clicks = h9vmouse::Clicks();
	s_flMenuUpAt = gHUD.m_flTime;
	s_pMenuPanel->getPos(s_iMenuX, s_iMenuY);
	s_bSkinned = true;
	s_iMenuOrder = NextOrder();
	H9Min_Opened(h9min::MENU, "");
}

void H9Vgui_MenuGone()
{
	s_bSkinned = false;
	s_bMenuMin = false;
	s_bMenuRolled = false;
	if (s_pMenuPanel)
		s_pMenuPanel->SetRolled(false);
	H9Min_GoneKind(h9min::MENU);
}

// ---- a minimized or rolled-up menu (h9_minimize.h) -------------------------------------------------------------------------------------
// Minimized, the panel and CHudMenu's menu are put away as ESC puts them, but the menu is kept: shown again, its number keys answer it
// again. Rolled up, the panel is its title's row alone and CHudMenu's menu is put away the same way, so the number keys are the weapons'
// (h9min::MenuTakesKeys); rolled down, they answer it again. The server is told nothing either way.
namespace
{
// CHudMenu's menu answers its number keys, or not
void MenuKeys(bool take)
{
	gHUD.m_Menu.m_fMenuDisplayed = take;
	if (take)
		gHUD.m_Menu.m_iFlags |= HUD_ACTIVE;
	else
		gHUD.m_Menu.m_iFlags &= ~HUD_ACTIVE;
}

bool MenuTimeUp()
{
	return gHUD.m_Menu.m_flShutoffTime > 0 && gHUD.m_Menu.m_flShutoffTime <= gHUD.m_flTime;
}

void MenuMinShow(const char* id, bool shown)
{
	if (!shown)
	{
		if (!s_bSkinned || (!gHUD.m_Menu.m_fMenuDisplayed && !s_bMenuRolled))
			return;
		s_bMenuMin = true;
		s_bSkinned = false;
		MenuKeys(false);
		return;
	}
	if (!s_bMenuMin)
		return;
	s_bMenuMin = false;
	if (MenuTimeUp())
	{
		// its time ran out meanwhile
		s_bMenuRolled = false;
		if (s_pMenuPanel)
			s_pMenuPanel->SetRolled(false);
		return;
	}
	MenuKeys(h9min::MenuTakesKeys(true, s_bMenuRolled, false));
	s_bSkinned = true;
	s_iMenuOrder = NextOrder();
}

bool MenuMinUp(const char* id)
{
	return s_bSkinned && (gHUD.m_Menu.m_fMenuDisplayed || s_bMenuRolled) && Enabled();
}

const char* MenuMinTitle(const char* id)
{
	return s_Twinned.title[0] ? s_Twinned.title : "Menu";
}

bool MenuRolled(const char* id)
{
	return s_bMenuRolled;
}

void MenuRoll(const char* id, bool rolled)
{
	if (rolled == s_bMenuRolled || !s_bSkinned || !s_pMenuPanel)
		return;
	if (rolled && !gHUD.m_Menu.m_fMenuDisplayed)
		return;
	s_bMenuRolled = rolled;
	s_pMenuPanel->SetRolled(rolled);
	if (!rolled && MenuTimeUp())
	{
		s_bSkinned = false; // its time ran out while it was rolled up
		return;
	}
	MenuKeys(h9min::MenuTakesKeys(true, rolled, false));
}

// ---- a minimized or rolled-up window of the server's (Windowed). It is told nothing: it goes on as it was, and its number keys are the weapons'
// meanwhile. A panel is known by its id.
PanelSlot* UpPanel(const char* id)
{
	PanelSlot* p = id && id[0] ? FindPanel(id) : nullptr;
	return p && p->committed && p->shown && Windowed(id) ? p : nullptr;
}

void PanelMinShow(const char* id, bool shown)
{
	PanelSlot* p = UpPanel(id);
	if (!p)
		return;
	p->min = !shown;
	if (shown)
		p->order = NextOrder();
}

bool PanelMinUp(const char* id)
{
	const PanelSlot* p = UpPanel(id);
	return p && !p->min && Enabled();
}

const char* PanelMinTitle(const char* id)
{
	if (0 == strcmp(id, "ms.stats"))
		return "Skills";
	if (0 == strcmp(id, "ms.travel"))
		return "Travel";
	if (0 == strcmp(id, "ms.talk"))
		return "Talk";
	// another one: what its title says
	const PanelSlot* p = FindPanel(id);
	for (int i = 1; p && i <= H9V_MAX_CTRLS; i++)
		if (p->live.ctrls[i].used && p->live.ctrls[i].type == H9V_CTRL_LABEL && p->live.ctrls[i].font == H9V_FONT_TITLE)
			return p->live.ctrls[i].text;
	return id;
}

bool PanelRolled(const char* id)
{
	const PanelSlot* p = UpPanel(id);
	return p && p->rolled;
}

void PanelRoll(const char* id, bool rolled)
{
	PanelSlot* p = UpPanel(id);
	if (!p)
		return;
	p->rolled = rolled;
	p->rx = p->ry = -1; // its own place, when it has not been drawn yet
	CH9ServerPanel* panel = s_pServerPanels[p - s_Panels];
	if (panel && panel->isVisible() && !p->dirty)
		panel->getPos(p->rx, p->ry);
}

// The skills stay rolled up the next time; never minimized, as the key that opens them would show nothing. A vote or a talk always comes up whole:
// it waits for an answer.
int PanelKeeps(const char* id)
{
	return 0 == strcmp(id, "ms.stats") ? 2 : 0;
}

bool PanelClick(int mx, int my)
{
	for (int i = 0; i < H9V_MAX_PANELS; i++)
	{
		PanelSlot& s = s_Panels[i];
		if (!s.used || !s.committed || !s.shown || s.min || !s_pServerPanels[i])
			continue;
		const int box = s_pServerPanels[i]->TitleBoxHit(mx, my);
		if (!box)
			continue;
		char id[H9V_ID_LEN];
		memcpy(id, s.live.id, sizeof(id));
		if (box == CH9Surface::TB_ROLL)
		{
			H9Min_Opened(h9min::PANEL, id); // the newest: what is kept is kept of this one
			PanelRoll(id, !s.rolled);
			if (PanelKeeps(id) & 2)
			{
				char key[h9min::MEMO_KEY];
				h9min::WindowKey(h9min::PANEL, PanelMinTitle(id), key, sizeof(key));
				H9Min_Remember(h9min::MARK_ROLLED, key, s.rolled);
			}
		}
		else if (box == CH9Surface::TB_MIN)
			H9Min_Minimize(h9min::PANEL, id);
		else
		{
			ClosePanel(s); // as ESC closes it
			SendReply(id, 0, "close");
		}
		return true;
	}
	return false;
}

// The point is on a box of the menu panel
bool OnBox(bool have, int x0, int y0, int x1, int y1, int mx, int my)
{
	int px = 0, py = 0;
	s_pMenuPanel->getPos(px, py);
	return have && mx >= px + x0 && mx < px + x1 && my >= py + y0 && my < py + y1;
}
} // namespace

void H9Vgui_MinRegister()
{
	const H9MinOwner menu = {MenuMinShow, MenuMinUp, MenuMinTitle, MenuRolled, MenuRoll};
	H9Min_Register(h9min::MENU, menu);
	const H9MinOwner panel = {PanelMinShow, PanelMinUp, PanelMinTitle, PanelRolled, PanelRoll, PanelKeeps};
	H9Min_Register(h9min::PANEL, panel);
}

// h9_minimize_all and h9_restore_all (h9_minimize.cpp): the server's panels that are windows
void H9Vgui_MinimizeAll()
{
	for (PanelSlot& s : s_Panels)
	{
		if (!s.used || !s.committed || !s.shown || s.min || !Windowed(s.live.id))
			continue;
		char id[H9V_ID_LEN];
		memcpy(id, s.live.id, sizeof(id));
		H9Min_Minimize(h9min::PANEL, id);
	}
}

void H9Vgui_RollDownAll()
{
	for (PanelSlot& s : s_Panels)
	{
		if (!s.used || !s.committed || !s.shown || !s.rolled)
			continue;
		char id[H9V_ID_LEN];
		memcpy(id, s.live.id, sizeof(id));
		PanelRoll(id, false);
		if (PanelKeeps(id) & 2)
		{
			char key[h9min::MEMO_KEY];
			h9min::WindowKey(h9min::PANEL, PanelMinTitle(id), key, sizeof(key));
			H9Min_Remember(h9min::MARK_ROLLED, key, false);
		}
	}
}

bool H9Vgui_MinClick(int buttons)
{
	const bool press = (buttons & 1) && !(s_iMinButtons & 1);
	s_iMinButtons = buttons;
	if (!press)
		return false;
	int mx = 0, my = 0, x0, y0, x1, y1;
	IN_GetMousePos(&mx, &my);
	// the tabs of the minimized windows at the top of the screen
	if (g_iVisibleMouse && H9Min_TabPress(mx, my))
		return true;
	if (H9TeamSel_IsUp())
		return H9TeamSel_Click();
	if (s_bSkinned && s_pMenuPanel && s_pMenuPanel->isVisible())
	{
		bool have = s_pMenuPanel->RollBox(x0, y0, x1, y1);
		if (OnBox(have, x0, y0, x1, y1, mx, my))
		{
			MenuRoll("", !s_bMenuRolled);
			return true;
		}
		have = s_pMenuPanel->MinBox(x0, y0, x1, y1);
		if (OnBox(have, x0, y0, x1, y1, mx, my))
			return H9Min_Minimize(h9min::MENU, "");
		// a choice: a click picks it as its number key would (cl_h9_menu_doubleclick 1: the first marks it, a second within the double-click time picks it)
		const int key = MouseOn() && gHUD.m_Menu.m_fMenuDisplayed && !s_bMenuRolled ? s_pMenuPanel->RowAt(mx, my) : 0;
		if (key)
		{
			if (TwoClicks() ? h9vmouse::Click(s_Clicks, key, gHUD.m_flTime, ClickWindow()) : h9vmouse::ClickOnce(key, gHUD.m_flTime - s_flMenuUpAt))
				gHUD.m_Menu.SelectMenuItem(key);
			return true; // used up: never a shot, never a click on what lies under it
		}
	}
	// a server panel's button (a vote's, a talk's): the same, and a pick sends what its number key sends
	if (MouseOn() && Enabled())
	{
		int best = -1, bestCtl = 0, bestOrder = 0;
		for (int i = 0; i < H9V_MAX_PANELS; i++)
		{
			const PanelSlot& s = s_Panels[i];
			if (!s.used || !s.committed || !s.shown || s.min || s.rolled || !s_pServerPanels[i] || (best >= 0 && s.order < bestOrder))
				continue;
			const int ctl = s_pServerPanels[i]->ButtonAt(mx, my);
			if (ctl)
			{
				best = i;
				bestCtl = ctl;
				bestOrder = s.order;
			}
		}
		if (best >= 0)
		{
			if (TwoClicks() ? h9vmouse::Click(s_Clicks, 1000 + 100 * best + bestCtl, gHUD.m_flTime, ClickWindow()) : h9vmouse::ClickOnce(bestCtl, gHUD.m_flTime - s_Panels[best].opened))
				SendReply(s_Panels[best].live.id, bestCtl, "1");
			return true;
		}
	}
	if (H9Respawn_IsUp() && !TS_VGUIMenuUp()) // Strategy's spawn cards
		return H9Respawn_Click();
	// the boxes of the adventure's windows, its objectives and the key list, and the "^" of the ARP HUD panels
	return g_iVisibleMouse && (PanelClick(mx, my) || MSObjPanel_Click(mx, my) || H9ArpHud_RollClick(mx, my));
}

bool H9Vgui_MenuWantsCursor()
{
	return Enabled() && s_pMenuPanel && h9vmouse::MenuWantsCursor(s_Twinned.flags, s_bSkinned && gHUD.m_Menu.m_fMenuDisplayed && !s_bMenuRolled && !s_bMenuMin,
		s_cvNpcCursor ? s_cvNpcCursor->value : 1.0f, s_cvMouse ? s_cvMouse->value : 1.0f);
}

bool H9Vgui_WantsCursor()
{
	return H9TeamSel_IsUp() || H9Vgui_MenuWantsCursor() || (s_flMenuCursorUntil > 0.0f && gHUD.m_flTime < s_flMenuCursorUntil && Enabled() &&
		(!s_cvNpcCursor || s_cvNpcCursor->value != 0.0f) && (!s_cvMouse || s_cvMouse->value != 0.0f));
}

bool H9Vgui_MenuSkinned()
{
	return s_bSkinned && Enabled();
}

const H9MenuDef* H9Vgui_Menu(const char* id)
{
	return H9Vgui_MenuSkinned() && 0 == strcmp(s_Twinned.id, id) ? &s_Twinned : nullptr;
}

const char* H9Vgui_NoticeText(const char* slot)
{
	for (int i = 0; i < H9V_MAX_NOTICES; i++)
		if (s_Notices[i].used && 0 == strcmp(s_Notices[i].slot, slot))
			return s_Notices[i].text;
	return nullptr;
}

bool H9Vgui_MenuWindow(int& x, int& y, int& w, int& h)
{
	if (!H9Vgui_MenuSkinned() || s_pMenuPanel == nullptr || !s_pMenuPanel->isVisible())
		return false;
	s_pMenuPanel->getPos(x, y);
	s_pMenuPanel->getSize(w, h);
	return true;
}

bool H9Vgui_KeyInput(bool down, int keynum)
{
	if (!down || keynum != K_ESCAPE || !Enabled())
		return false;

	// The newest open thing: the menu, or a server panel.
	int best = -1, bestOrder = 0;
	if (s_bSkinned && (gHUD.m_Menu.m_fMenuDisplayed || s_bMenuRolled))
	{
		best = H9V_MAX_PANELS; // the menu, rolled up or not
		bestOrder = s_iMenuOrder;
	}
	for (int i = 0; i < H9V_MAX_PANELS; i++)
	{
		const PanelSlot& p = s_Panels[i];
		if (p.used && p.committed && p.shown && !p.min && (best < 0 || p.order > bestOrder))
		{
			best = i;
			bestOrder = p.order;
		}
	}
	if (best < 0)
		return false;
	if (best == H9V_MAX_PANELS)
	{
		// The menu goes, with the text menu under it: the number keys are the weapons' again. The
		// server is told nothing; its menu runs out as an ignored text menu would.
		s_bSkinned = false;
		s_bMenuRolled = false;
		s_pMenuPanel->SetRolled(false);
		gHUD.m_Menu.m_fMenuDisplayed = false;
		gHUD.m_Menu.m_iFlags &= ~HUD_ACTIVE;
		return true;
	}
	char id[H9V_ID_LEN];
	memcpy(id, s_Panels[best].live.id, sizeof(id));
	ClosePanel(s_Panels[best]);
	SendReply(id, 0, "close");
	return true;
}

bool H9Vgui_TakesSlot(int slot)
{
	if (!Enabled() || slot < 1 || slot > 10)
		return false;
	// The newest panel with an enabled, visible button on that key.
	int best = -1, bestCtl = 0, bestOrder = 0;
	for (int i = 0; i < H9V_MAX_PANELS; i++)
	{
		const PanelSlot& p = s_Panels[i];
		if (!p.used || !p.committed || !p.shown || (best >= 0 && p.order < bestOrder))
			continue;
		if (p.min || p.rolled)
			continue; // its buttons are not seen: the keys are the weapons' (h9min::MenuTakesKeys)
		if (!s_pServerPanels[i] || !s_pServerPanels[i]->isVisible())
			continue;
		for (int c = 1; c <= H9V_MAX_CTRLS; c++)
		{
			const H9CtrlDef& d = p.live.ctrls[c];
			if (d.used && d.type == H9V_CTRL_BUTTON && d.key == slot && (d.flags & 3) == 0)
			{
				best = i;
				bestCtl = c;
				bestOrder = p.order;
				break;
			}
		}
	}
	if (best < 0)
		return false;
	SendReply(s_Panels[best].live.id, bestCtl, "1");
	return true;
}

void H9Vgui_SafeArea(int& x0, int& y0, int& x1, int& y1)
{
	// The top is a thin margin, 1.5% of the height (16 px at 1080): the notice stack and the panels
	// anchored along the top start there, and TS's own top notices (32 px down, 16 px for each live
	// one) are drawn beneath whatever the stack holds (H9Vgui_StackBottom). The bottom band is the
	// chat, 60 px plus seven of the HUD font's lines above the bottom, and TS's HUD under it.
	int top = (s_cvTop && s_cvTop->value > 0.0f) ? (int)s_cvTop->value : Max(8, ScreenHeight * 15 / 1000);
	const int bottom = 60 + 7 * Max(12, gHUD.m_scrinfo.iCharHeight) + 10;
	top = Clamp(top, 0, ScreenHeight / 2);
	x0 = 0;
	y0 = top;
	x1 = ScreenWidth;
	y1 = Max(top + 32, ScreenHeight - bottom);
}

int H9Vgui_StackBottom()
{
	return s_iStackBottom;
}

// H9: what the H9 VGUI shows this frame (the notices, the server panels, the skinned menu), as screen rects x y w h, for the Strategy
// notices' column (h9_stnote.cpp), which stands clear of them. Read only.
int H9Vgui_ShownRects(int (*out)[4], int max)
{
	int n = 0;
	auto take = [&](vgui::Panel* p) {
		if (!p || !p->isVisible() || n >= max)
			return;
		int x, y, w, h;
		p->getPos(x, y);
		p->getSize(w, h);
		if (w <= 0 || h <= 0)
			return;
		out[n][0] = x;
		out[n][1] = y;
		out[n][2] = w;
		out[n][3] = h;
		n++;
	};
	if (!s_pParent)
		return 0;
	take(s_pMenuPanel);
	for (int i = 0; i < H9V_MAX_NOTICES; i++)
		take(s_pNoticePanels[i]);
	for (int i = 0; i < H9V_MAX_PANELS; i++)
		take(s_pServerPanels[i]);
	return n;
}
// ---- end H9 VGUI ------------------------------------------------------------------------------
