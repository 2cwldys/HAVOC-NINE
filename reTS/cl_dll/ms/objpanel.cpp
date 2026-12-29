// ---- MS objective panel and the key list: the engine's part ------------------------------------------------------------------------
// objpanel.h is the outline; the message, the popups' times and the keys named are objpanel_calc.h. Here: the hooks and the panels, on
// H9's art and in its fonts (vgui_H9Panel.h), in the colours of Apollo RP's HUD panels (h9_arphud.cpp).

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_vgui.h"
#include "vgui_H9Panel.h"
#include "h9_customvgui.h"
#include "ms_charsel.h"
#include "abilityhud.h"
#include "objpanel.h"
#include "objpanel_calc.h"
#include "h9_windows.h" // where it lies among H9's windows
#include "h9_minimize.h" // its "^" and "X"
#include "h9_arpinv.h" // H9ArpUi_On
#include "objpanel_v2.h" // the three panels in the new look (cl_h9_arp_ui)

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up

namespace
{
using namespace msobj;

const char* const KEY_LIST = "Objectives"; // what h9min's memo calls the two, as Apollo RP's panels by their titles
const char* const KEY_KEYS = "Keys";

// The look: h9_arphud.cpp's colours
const int LIT_R = 182, LIT_G = 145, LIT_B = 234;   // a heading
const int DET_R = 166, DET_G = 154, DET_B = 192;   // what is secondary
const int RAIL_R = 133, RAIL_G = 98, RAIL_B = 178; // the line under a heading, a bar's frame
const int OK_R = 96, OK_G = 200, OK_B = 120;	   // done
const float PANEL_SCALE = 0.40f;				   // the art's scale at cl_h9_vgui_scale 1, of the screen height / 480
const int MARGIN = 8;
const float FADE = 0.25f;
const int DRAW_ROWS = 40;

enum
{
	RS_HEAD,   // a heading, with the line under it
	RS_TEXT,   // an objective
	RS_DIM,	   // a hint
	RS_DONE,   // a finished part
	RS_COUNT,  // a bar and "1 of 2"
	RS_KEY,	   // what, and its key at the right
	RS_GAP,
};

int Max(int a, int b) { return a > b ? a : b; }
int Min(int a, int b) { return a < b ? a : b; }
int Round(float f) { return (int)(f + 0.5f); }

float UserScale()
{
	const float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	return f <= 0.0f ? 1.0f : (f < 0.5f ? 0.5f : (f > 2.0f ? 2.0f : f));
}

bool s_bNewLook = false; // the panels are laid out in the new look (H9ArpUi_On at the last frame)

// A panel's width: so much of the screen's, and as much larger as the player has H9's panels
int PanelWide(int widePercent, int wideMin)
{
	const int wide = Max(Round(ScreenWidth * widePercent / 100.0f * UserScale()), wideMin);
	return Min((wide + 15) / 16 * 16, ScreenWidth * 60 / 100); // few widths: the art keeps a bitmap for each size, for good
}

void TextColour(int& r, int& g, int& b)
{
	r = 223, g = 213, b = 245;
	if (h9customvgui::PanelText(r, g, b) || !gViewPort)
		return;
	CSchemeManager* sm = gViewPort->GetSchemeManager();
	int a = 0;
	sm->getFgColor(sm->getSchemeHandle("Primary Button Text"), r, g, b, a);
}

class CMSPanel : public CH9Surface
{
public:
	explicit CMSPanel(bool banner) : m_bBanner(banner), m_pFont(nullptr), m_iRowTall(16), m_iRows(0), m_iAvail(0), m_fAlpha(0)
	{
	}

	// The rows are laid out in a panel of a set width (percent of the screen's), its height after them, at most maxTall. The fonts are
	// tried from the largest until the rows fit.
	void Begin(int widePercent, int wideMin, int maxTall)
	{
		const CH9Art* art = CH9Art::Find(m_bBanner ? "#banner" : "#panel");
		const float s = (float)ScreenHeight / 480.0f * PANEL_SCALE * UserScale();
		SetArt(art, s);
		m_inL = 8, m_inT = 6, m_inR = 8, m_inB = 6, m_corner = 0;
		if (art)
		{
			m_inL = Round(art->insetL * s), m_inT = Round(art->insetT * s);
			m_inR = Round(art->insetR * s), m_inB = Round(art->insetB * s);
			m_corner = Round(art->corner * s);
		}
		m_iWide = Max(PanelWide(widePercent, wideMin), 2 * m_corner + 8);
		m_iMaxTall = maxTall;
		m_iAvail = Max(40, m_iWide - m_inL - m_inR);
	}
	void Font(int step)
	{
		m_pFont = H9Font(H9V_FONT_TEXT, step);
		m_iRowTall = H9FontTall(m_pFont) + H9FontTall(m_pFont) / 5;
		m_iRows = 0;
	}
	bool Fits() const { return Height() + m_inT + m_inB <= m_iMaxTall; }
	// rolled: rolled up, it ends under its heading's line
	void End(bool rolled = false)
	{
		while (m_iRows > 1 && !Fits())
			m_iRows--;
		int tall = Max(Height() + m_inT + m_inB, m_corner ? 2 * m_corner + 4 : 8);
		tall = (tall + 7) / 8 * 8;
		m_iFullTall = rolled ? tall : 0;
		setSize(m_iWide, rolled ? Min(tall, m_inT + m_iRowTall + m_iRowTall / 8 + 2 * Max(1, m_iRowTall / 14)) : tall);
	}

	void Add(int style, const char* text, const char* right = "", int have = 0, int need = 0)
	{
		if (m_iRows >= DRAW_ROWS)
			return;
		DrawRow& r = m_Rows[m_iRows++];
		r.style = style;
		r.have = have;
		r.need = need;
		snprintf(r.text, sizeof(r.text), "%s", text);
		snprintf(r.right, sizeof(r.right), "%s", right);
	}

	// A text as rows no wider than the panel, broken at its spaces; a word wider than a row is cut
	void Wrap(int style, const char* text)
	{
		char cur[TEXT_MAX] = "";
		int n = 0;
		for (const char* p = text; *p;)
		{
			while (*p == ' ')
				p++;
			const char* w = p;
			while (*p && *p != ' ')
				p++;
			const int wl = (int)(p - w);
			if (!wl)
				break;
			char next[TEXT_MAX * 2];
			snprintf(next, sizeof(next), "%s%s%.*s", cur, n ? " " : "", wl, w);
			if (n && (H9TextWide(m_pFont, next) > m_iAvail || (int)strlen(next) >= TEXT_MAX))
			{
				Add(style, cur);
				snprintf(next, sizeof(next), "%.*s", wl, w);
			}
			snprintf(cur, sizeof(cur), "%s", next);
			n = (int)strlen(cur);
			while (n > 1 && H9TextWide(m_pFont, cur) > m_iAvail)
				cur[--n] = 0;
		}
		if (n)
			Add(style, cur);
	}

	// Fades towards shown or hidden; strength (0 to 1) is the most it comes to
	void Show(bool show, float dt, float strength = 1.0f)
	{
		m_fAlpha += (show ? dt : -dt) / FADE;
		m_fAlpha = m_fAlpha < 0 ? 0 : (m_fAlpha > 1 ? 1 : m_fAlpha);
		const int a = Round(255.0f * (m_fAlpha < strength ? m_fAlpha : strength));
		SetAlpha(a);
		setVisible(a > 0 && m_iRows > 0);
	}
	void Hide()
	{
		m_fAlpha = 0;
		setVisible(false);
	}
	bool Up() const { return m_fAlpha > 0; }
	int RowTall() const { return m_iRowTall; }

	// The new look (objpanel_v2.h): the same rows, laid out and drawn there; the panel keeps its place, its size and how strong it shows
	void SetupV2(const msobj2::Rows& rows, int widePercent, int wideMin, int maxTall, bool rolled)
	{
		msobj2::Fit(H9PanelV2_ArpFrame(), rows, m_bBanner, PanelWide(widePercent, wideMin), (float)maxTall, rolled, !m_bBanner && H9Min_On(), m_Look);
		m_iRows = m_Look.n;
		setSize(Max(8, m_Look.w), Max(8, m_Look.h));
	}
	// The box of the title (TB_*) at a place of the screen, 0 none
	int BoxHit(int mx, int my)
	{
		if (!s_bNewLook)
			return TitleBoxHit(mx, my);
		int px = 0, py = 0;
		getPos(px, py);
		const auto in = [&](const h9arphud2::Box4& b) { return mx >= px + b.x0 && mx < px + b.x1 && my >= py + b.y0 && my < py + b.y1; };
		if (!m_Look.boxes || !isVisible())
			return 0;
		return in(m_Look.close) ? TB_CLOSE : (in(m_Look.roll) ? TB_ROLL : 0);
	}

protected:
	// rolled up: the art as tall as it must be, which the panel's own box cuts under the heading's line, as Apollo RP's HUD panels are
	void paintBackground() override
	{
		if (s_bNewLook)
			return;
		int wide, tall;
		getSize(wide, tall);
		CH9ArtBitmap* bitmap = m_iFullTall > tall && m_pArt ? H9ArtBitmap(m_pArt, wide, m_iFullTall, m_flScale) : nullptr;
		if (!bitmap)
		{
			CH9Surface::paintBackground();
			return;
		}
		bitmap->SetAlpha(m_iAlpha);
		bitmap->setPos(0, 0);
		bitmap->doPaint(this);
	}
	void paint() override
	{
		if (s_bNewLook)
		{
			int px = 0, py = 0;
			getPos(px, py);
			cmdui::Ui& ui = H9PanelV2_ArpFrame();
			ui.Fade(m_iAlpha / 255.0f);
			msobj2::Paint(ui, m_Look, (float)px, (float)py, m_iTbHot == TB_ROLL, m_iTbHot == TB_CLOSE, g_iVisibleMouse);
			ui.Fade(1.0f);
			return;
		}
		if (!m_pFont)
			return;
		int x0, y0, x1, y1;
		ContentBox(x0, y0, x1, y1);
		int tr, tg, tb;
		TextColour(tr, tg, tb);
		const int fontTall = H9FontTall(m_pFont);
		const int line = Max(1, m_iRowTall / 14);
		PaintTitleBoxes();
		int y = m_bBanner ? y0 + Max(0, (y1 - y0 - Height()) / 2) : y0;
		for (int i = 0; i < m_iRows; i++)
		{
			const DrawRow& r = m_Rows[i];
			const int ty = y + (m_iRowTall - fontTall) / 2;
			const int x = m_bBanner ? x0 + Max(0, (x1 - x0 - H9TextWide(m_pFont, r.text)) / 2) : x0;
			switch (r.style)
			{
			case RS_HEAD:
				if (r.have) // a finished one's heading
					Text(m_pFont, x, ty, r.text, OK_R, OK_G, OK_B);
				else
					Text(m_pFont, x, ty, r.text, LIT_R, LIT_G, LIT_B);
				if (!m_bBanner)
					Box(x0, y + m_iRowTall + m_iRowTall / 8, x1, y + m_iRowTall + m_iRowTall / 8 + line, RAIL_R, RAIL_G, RAIL_B, 255);
				break;
			case RS_TEXT:
				Text(m_pFont, x, ty, r.text, tr, tg, tb);
				break;
			case RS_DIM:
				Text(m_pFont, x, ty, r.text, DET_R, DET_G, DET_B);
				break;
			case RS_DONE:
				Text(m_pFont, x, ty, r.text, OK_R, OK_G, OK_B);
				break;
			case RS_KEY:
				Text(m_pFont, x0, ty, r.text, DET_R, DET_G, DET_B);
				Text(m_pFont, x1 - H9TextWide(m_pFont, r.right), ty, r.right, tr, tg, tb);
				break;
			case RS_COUNT:
			{
				const int nw = H9TextWide(m_pFont, r.text), gap = Max(6, m_iRowTall / 3), tall = Max(6, fontTall * 60 / 100);
				const int full = x1 - x0 - nw - gap;
				const int w = m_bBanner ? full / 2 : full;
				const int bx = m_bBanner ? x0 + (full - w) / 2 : x0, by = y + (m_iRowTall - tall) / 2;
				if (w > 8 && r.need > 0)
				{
					Box(bx, by, bx + w, by + tall, 0, 0, 0, 160);
					Box(bx, by, bx + w * r.have / r.need, by + tall, OK_R, OK_G, OK_B, 255);
					Frame(bx, by, bx + w, by + tall, RAIL_R, RAIL_G, RAIL_B, 255);
				}
				Text(m_pFont, bx + w + gap, ty, r.text, tr, tg, tb);
				break;
			}
			}
			y += RowHeight(i);
		}
	}

private:
	struct DrawRow
	{
		int style, have, need;
		char text[TEXT_MAX];
		char right[32];
	};
	int RowHeight(int i) const
	{
		if (m_Rows[i].style == RS_GAP)
			return m_iRowTall / 2;
		return m_iRowTall + (m_Rows[i].style == RS_HEAD && !m_bBanner ? m_iRowTall / 3 : 0);
	}
	int Height() const
	{
		int h = 0;
		for (int i = 0; i < m_iRows; i++)
			h += RowHeight(i);
		return h;
	}

	bool m_bBanner; // the banner's art, its rows centred
	vgui::Font* m_pFont;
	int m_iRowTall, m_iRows, m_iAvail, m_iWide = 64, m_iMaxTall = 64;
	int m_inL = 0, m_inT = 0, m_inR = 0, m_inB = 0, m_corner = 0;
	int m_iFullTall = 0; // rolled up: the art's height
	float m_fAlpha;
	DrawRow m_Rows[DRAW_ROWS];
	msobj2::Look m_Look;
};

State s_state;
cvar_t* s_cvMode;	 // cl_ms_objectives
cvar_t* s_cvKeyHelp; // cl_h9_keyhelp
cvar_t* s_cvFreeKeys; // cl_h9_freekeys
cvar_t* s_cvInfo;	 // _msobj
cvar_t* s_cvVgui;
bool s_bInited = false;

CMSPanel* s_pList = nullptr;
CMSPanel* s_pPopup = nullptr;
CMSPanel* s_pKeys = nullptr;
vgui::Panel* s_pParent = nullptr;

int s_serverMode = 0;	  // H9Adv's byte
bool s_keysSeen[3];		  // by MODE_*: the list has come up by itself in this run of the game
float s_keysLeft = 0;	  // seconds the key list still shows
bool s_keysDirty = false; // to be laid out
bool s_listDirty = true;
int s_popHave = -1, s_popNeed = -1;
float s_lastDraw = -1, s_lastThink = 0, s_playFor = 0;
int s_w = 0, s_h = 0;
float s_scale = 0, s_newStep = 0;

bool PanelsOn()
{
	if (!s_cvVgui)
		s_cvVgui = gEngfuncs.pfnGetCvarPointer("cl_h9_vgui");
	return !s_cvVgui || s_cvVgui->value != 0.0f;
}

bool ObjectivesOn()
{
	return PanelsOn() && s_cvMode && s_cvMode->value != 0.0f;
}

int KeyMode()
{
	if (RoleplayMap(gEngfuncs.pfnGetLevelName()))
		return MODE_ROLEPLAY;
	return s_serverMode != 0 ? MODE_ADVENTURE : MODE_NONE;
}

bool EnsurePanels()
{
	if (!gViewPort)
		return false;
	if (s_pParent == gViewPort && s_pList)
		return true;
	s_pParent = gViewPort;
	s_pList = new CMSPanel(false);
	s_pPopup = new CMSPanel(true);
	s_pKeys = new CMSPanel(false);
	s_pList->setParent(gViewPort);
	s_pPopup->setParent(gViewPort);
	s_pKeys->setParent(gViewPort);
	s_listDirty = s_keysDirty = true;
	return true;
}

int s_iListWin = -1, s_iPopupWin = -1, s_iKeysWin = -1; // H9Win_Add

// A panel that shows lies at x, y, its own place, or where there is room or the player has put it; one that fades out stays where it was
void Put(CMSPanel* p, int win, bool show, int x, int y)
{
	if (!show)
		return;
	int w, h;
	p->getSize(w, h);
	H9Win_Panel(win, p);
	H9Win_Show(win, w, h, x, y);
	p->setPos(x, y);
}

bool Rolled(const char* key)
{
	return H9Min_On() && H9Min_Remembered(h9min::MARK_HUD, key);
}

// Its boxes, and the one the mouse is on lit
void Chrome(CMSPanel* p, const char* key)
{
	p->SetTitleBoxes(CH9Surface::TB_CLOSE | CH9Surface::TB_ROLL, p->RowTall(), Rolled(key), false);
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	p->SetTitleBoxHot(g_iVisibleMouse ? p->BoxHit(mx, my) : 0);
}

void LayoutList()
{
	if (s_bNewLook)
	{
		msobj2::Rows rows;
		char counts[ROWS_MAX][32];
		rows.Add(msobj2::R_HEAD, "Objectives");
		for (int i = 0; i < s_state.count && i < ROWS_MAX; i++)
		{
			const Row& r = s_state.rows[i];
			if (r.kind == 'O')
			{
				if (i > 0)
					rows.Add(msobj2::R_GAP, "");
				rows.Add(msobj2::R_TEXT, r.text);
			}
			else if (r.kind == 'D')
				rows.Add(msobj2::R_DONE, r.text);
			else
			{
				snprintf(counts[i], sizeof(counts[i]), "%d of %d", r.have, r.need);
				rows.Add(msobj2::R_COUNT, counts[i], "", r.have, r.need);
			}
		}
		s_pList->SetupV2(rows, 20, 200, ScreenHeight * 45 / 100, Rolled(KEY_LIST));
		return;
	}
	s_pList->Begin(20, 200, ScreenHeight * 45 / 100);
	for (int step = 0; step < 4; step++)
	{
		s_pList->Font(step);
		s_pList->Add(RS_HEAD, "Objectives");
		for (int i = 0; i < s_state.count && !Rolled(KEY_LIST); i++)
		{
			const Row& r = s_state.rows[i];
			if (r.kind == 'O')
			{
				if (i > 0)
					s_pList->Add(RS_GAP, "");
				s_pList->Wrap(RS_TEXT, r.text);
			}
			else if (r.kind == 'D')
				s_pList->Wrap(RS_DONE, r.text);
			else
			{
				char t[32];
				snprintf(t, sizeof(t), "%d of %d", r.have, r.need);
				s_pList->Add(RS_COUNT, t, "", r.have, r.need);
			}
		}
		if (s_pList->Fits())
			break;
	}
	s_pList->End(Rolled(KEY_LIST));
}

void LayoutPopup(const Popup& p)
{
	if (s_bNewLook)
	{
		msobj2::Rows rows;
		char count[32];
		rows.Add(msobj2::R_HEAD, Heading(p), "", p.kind == PK_DONE ? 1 : 0);
		rows.Add(msobj2::R_TEXT, p.text);
		if (p.need > 1)
		{
			snprintf(count, sizeof(count), "%d of %d", p.have, p.need);
			rows.Add(msobj2::R_COUNT, count, "", p.have, p.need);
		}
		s_pPopup->SetupV2(rows, 30, 260, ScreenHeight * 25 / 100, false);
		s_popHave = p.have;
		s_popNeed = p.need;
		return;
	}
	s_pPopup->Begin(30, 260, ScreenHeight * 25 / 100);
	for (int step = 0; step < 4; step++)
	{
		s_pPopup->Font(step);
		s_pPopup->Add(RS_HEAD, Heading(p), "", p.kind == PK_DONE ? 1 : 0);
		s_pPopup->Wrap(RS_TEXT, p.text);
		if (p.need > 1)
		{
			char t[32];
			snprintf(t, sizeof(t), "%d of %d", p.have, p.need);
			s_pPopup->Add(RS_COUNT, t, "", p.have, p.need);
		}
		if (s_pPopup->Fits())
			break;
	}
	s_pPopup->End();
	s_popHave = p.have;
	s_popNeed = p.need;
}

void LayoutKeys()
{
	const int mode = KeyMode();
	int n;
	const KeyDef* defs = KeyDefs(n);
	if (s_bNewLook)
	{
		msobj2::Rows rows;
		rows.Add(msobj2::R_HEAD, "Keys");
		for (int i = 0; i < n; i++)
		{
			const char* key = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(defs[i].command) : nullptr;
			if (key && !strcmp(key, "<NOT BOUND>"))
				key = nullptr;
			char right[32];
			if (KeyRow(defs[i], mode, MSAbilityHud_Shown(), key, right, sizeof(right)))
				rows.Add(msobj2::R_KEY, defs[i].what, right);
		}
		rows.Add(msobj2::R_GAP, "");
		rows.Add(msobj2::R_DIM, "Type h9_keys in the console to see this again.");
		s_pKeys->SetupV2(rows, 22, 220, ScreenHeight * 60 / 100, Rolled(KEY_KEYS));
		return;
	}
	s_pKeys->Begin(22, 220, ScreenHeight * 60 / 100);
	for (int step = 0; step < 4; step++)
	{
		s_pKeys->Font(step);
		s_pKeys->Add(RS_HEAD, "Keys");
		const bool rolled = Rolled(KEY_KEYS);
		for (int i = 0; i < n && !rolled; i++)
		{
			const char* key = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(defs[i].command) : nullptr;
			if (key && !strcmp(key, "<NOT BOUND>"))
				key = nullptr;
			char right[32];
			if (KeyRow(defs[i], mode, MSAbilityHud_Shown(), key, right, sizeof(right)))
				s_pKeys->Add(RS_KEY, defs[i].what, right);
		}
		if (!rolled)
		{
			s_pKeys->Add(RS_GAP, "");
			s_pKeys->Wrap(RS_DIM, "Type h9_keys in the console to see this again.");
		}
		if (s_pKeys->Fits())
			break;
	}
	s_pKeys->End(Rolled(KEY_KEYS));
}

// Once each, before the key list comes up: no key the player has bound is changed
void GiveFreeKeys(int mode)
{
	const int given = s_cvFreeKeys ? (int)s_cvFreeKeys->value : -1;
	const int due = FreeKeysDue(mode, given);
	if (!due)
		return;
	int n;
	const FreeKey* k = FreeKeys(n);
	for (int i = 0; i < n; i++)
		if (due & (1 << i))
			MSKeys_GiveFree(k[i].key, k[i].command);
	char want[8];
	snprintf(want, sizeof(want), "%d", given | due);
	gEngfuncs.Cvar_Set("cl_h9_freekeys", want);
}

void SyncUserinfo()
{
	char want[8];
	snprintf(want, sizeof(want), "%d", ObjectivesOn() ? PROTOCOL : 0);
	if (s_cvInfo && (!s_cvInfo->string || strcmp(s_cvInfo->string, want)))
		gEngfuncs.Cvar_Set("_msobj", want);
}

void Frame()
{
	SyncUserinfo();
	if (!EnsurePanels())
		return;
	const float now = gHUD.m_flTime;
	float dt = now - s_lastThink;
	s_lastThink = now;
	if (dt < 0.0f || dt > 0.2f)
		dt = 0.0f;
	const float scale = UserScale();
	static int s_memo = -1; // what is rolled up or closed, as the panels were last laid out by it
	const int memo = H9Min_On() ? H9Min_MemoGen() : -2;
	const bool newLook = H9ArpUi_On();
	const float step = newLook ? H9PanelV2_ArpFrame().Scale() : 0.0f; // cl_h9_st_uiscale moves the new look too
	const bool relayout = s_w != ScreenWidth || s_h != ScreenHeight || s_scale != scale || s_memo != memo || newLook != s_bNewLook || step != s_newStep;
	s_w = ScreenWidth, s_h = ScreenHeight, s_scale = scale, s_memo = memo, s_bNewLook = newLook, s_newStep = step;

	const bool drawn = PanelsOn() && now - s_lastDraw < 0.5f && now >= s_lastDraw && !gHUD.m_iIntermission && !gViewPort->IsScoreBoardVisible() &&
		!TSHud_NoHud() && !MSCharSel_IsUp() && !gHUD.m_TSBuyMenu.IsUp();
	if (!drawn)
	{
		s_pList->Hide();
		s_pPopup->Hide();
		s_pKeys->Hide();
		return;
	}
	int sx0, sy0, sx1, sy1, w, h;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);

	// the list, at the right under TS's kill lines and the needs of Apollo RP's HUD
	const bool list = ObjectivesOn() && s_state.count > 0 && !(H9Min_On() && H9Min_Remembered(h9min::MARK_CLOSED, KEY_LIST)) &&
		(s_cvMode->value != 2.0f || (s_state.changedAt >= 0 && now >= s_state.changedAt && now - s_state.changedAt < LIST_SHOW));
	if (s_state.count > 0 && (s_listDirty || relayout))
	{
		LayoutList();
		s_listDirty = false;
	}
	s_pList->getSize(w, h);
	Put(s_pList, s_iListWin, list, ScreenWidth - w - MARGIN, Min(Max(sy0, ScreenHeight * 28 / 100), Max(sy0, sy1 - h)));
	s_pList->Show(list, dt);
	Chrome(s_pList, KEY_LIST);

	// the popup, at the top in the middle, under the notices and the boss bar
	float strength;
	bool changed;
	const Popup* p = ObjectivesOn() ? Current(s_state, now, true, strength, changed) : nullptr;
	if (p)
	{
		if (changed || relayout || p->have != s_popHave || p->need != s_popNeed)
			LayoutPopup(*p);
		s_pPopup->getSize(w, h);
		Put(s_pPopup, s_iPopupWin, true, (ScreenWidth - w) / 2, Max(H9Vgui_StackBottom() + 6, ScreenHeight * 15 / 100));
		s_pPopup->Show(true, 1.0f, strength);
	}
	else
		s_pPopup->Hide();

	// the keys, at the left in the middle: by themselves once a mode, when the player has been in play for a moment
	const int mode = KeyMode();
	const bool playing = mode != MODE_NONE && !TSHud_PlayerPartsHidden() && !gHUD.m_Menu.m_fMenuDisplayed;
	s_playFor = playing ? s_playFor + dt : 0.0f;
	if (s_playFor > 1.0f)
		GiveFreeKeys(mode);
	if (s_playFor > 2.0f && !s_keysSeen[mode] && s_cvKeyHelp && s_cvKeyHelp->value != 0.0f)
	{
		s_keysSeen[mode] = true;
		s_keysLeft = KEYS_SHOW;
		s_keysDirty = true;
	}
	if (s_keysLeft > 0.0f && (s_keysDirty || relayout))
	{
		LayoutKeys();
		s_keysDirty = false;
	}
	const bool keys = s_keysLeft > 0.0f && !gHUD.m_Menu.m_fMenuDisplayed; // a text menu stands in the same place; the time waits for it
	if (keys)
		s_keysLeft -= dt;
	s_pKeys->getSize(w, h);
	Put(s_pKeys, s_iKeysWin, keys, MARGIN, Max(sy0, (sy0 + sy1 - h) / 2));
	s_pKeys->Show(keys, dt);
	Chrome(s_pKeys, KEY_KEYS);
}

void CmdKeys()
{
	if (s_keysLeft > 0.0f)
	{
		s_keysLeft = 0.0f;
		return;
	}
	if (!PanelsOn())
		gEngfuncs.Con_Printf("cl_h9_vgui is 0: the key list is one of H9's panels.\n");
	if (KeyMode() != MODE_NONE)
		s_keysSeen[KeyMode()] = true;
	s_keysLeft = KEYS_SHOW;
	s_keysDirty = true;
}

int __MsgFunc_MSObj(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	const unsigned char* buf = (const unsigned char*)pbuf;
	if (Decode(buf, iSize, gHUD.m_flTime, s_state))
		s_listDirty = true;
	// he asked for the list (ms_objective, /objective, "Objectives" in /menu): it comes back after its X, and unrolled
	if (iSize > 2 && buf[0] == OP_LIST && (buf[1] & PART_ASKED) && (buf[1] & PART_LAST) && H9Min_On())
	{
		H9Min_Remember(h9min::MARK_CLOSED, KEY_LIST, false);
		H9Min_Remember(h9min::MARK_HUD, KEY_LIST, false);
		s_listDirty = true;
	}
	return 1;
}

class CHudMSObjPanel : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the server sends its objectives again
		s_listDirty = true;
		s_serverMode = 0;
		s_keysLeft = 0;
		s_playFor = 0;
		s_lastDraw = -1;
		return true;
	}
	bool Draw(float flTime) override
	{
		s_lastDraw = flTime;
		return true;
	}
	void Think() override
	{
		Frame();
	}
};
CHudMSObjPanel s_Hud;
} // namespace

void MSObjPanel_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvMode = CVAR_CREATE("cl_ms_objectives", "1", FCVAR_ARCHIVE); // an adventure's objectives: 1 a panel that stays, 2 for a while after a change or the command objective, 0 the server's plain text
	s_cvKeyHelp = CVAR_CREATE("cl_h9_keyhelp", "1", FCVAR_ARCHIVE); // 1: the key list comes up by itself the first time an adventure or roleplay map is played in a run of the game; 0: only with h9_keys
	s_cvFreeKeys = CVAR_CREATE("cl_h9_freekeys", "0", FCVAR_ARCHIVE); // which newer commands have been given their key where it was free: 1 ts_stats (P), 2 arp_storegun (O), 4 ms_ability grenade (J); 0 gives them again
	s_cvInfo = CVAR_CREATE("_msobj", "1", 0);			// the protocol of msscript's objectives this game reads (MSObj); 0: the server sends its text
	gEngfuncs.pfnHookUserMsg("MSObj", __MsgFunc_MSObj);
	gEngfuncs.pfnAddCommand("h9_keys", CmdKeys);
	s_state.Clear();
	s_iListWin = H9Win_Add("objectives", h9win::HUD);
	s_iPopupWin = H9Win_Add("objpopup", h9win::NOTE);
	s_iKeysWin = H9Win_Add("keys", h9win::MENU);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSObjPanel_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

void MSObjPanel_Mode(int mode)
{
	s_serverMode = mode;
}

bool MSObjPanel_Click(int mx, int my)
{
	if (!s_pList || !s_pKeys || !H9Min_On())
		return false;
	struct
	{
		CMSPanel* p;
		const char* key;
	} const both[2] = {{s_pList, KEY_LIST}, {s_pKeys, KEY_KEYS}};
	for (const auto& b : both)
	{
		const int box = b.p->Up() ? b.p->BoxHit(mx, my) : 0;
		if (box == CH9Surface::TB_ROLL)
			H9Min_Remember(h9min::MARK_HUD, b.key, !H9Min_Remembered(h9min::MARK_HUD, b.key));
		else if (box == CH9Surface::TB_CLOSE && b.p == s_pKeys)
			s_keysLeft = 0.0f;
		else if (box == CH9Surface::TB_CLOSE)
		{
			H9Min_Remember(h9min::MARK_CLOSED, b.key, true);
			gEngfuncs.Con_Printf("The objectives are closed: h9_hud_reopen shows them again.\n");
		}
		if (box)
			return true;
	}
	return false;
}

void MSObjPanel_RollAll()
{
	if (s_pList && s_pList->Up())
		H9Min_Remember(h9min::MARK_HUD, KEY_LIST, true);
	if (s_pKeys && s_pKeys->Up())
		H9Min_Remember(h9min::MARK_HUD, KEY_KEYS, true);
}

bool MSObjPanel_CharacterMap()
{
	return KeyMode() != MODE_NONE;
}
