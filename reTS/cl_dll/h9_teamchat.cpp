// ---- H9 team chat window ------------------------------------------------------------------------------------------------------------------
// h9_teamchat.h is the outline. The window is drawn as ARP's OOC panel is (h9_arphud.cpp, SetupOoc and paint): the "#panel" art at the HUD
// panels' scale, the textscheme's first font, a title row with the rail under it, the frame's width and lines from cl_h9_arphud_ooc_wide,
// _lines and _msglines; one row more at its foot is the line being typed. It stands in the left column (h9st::ChatPlace).

#include "hud.h"
#include "cl_util.h"
#include "keydefs.h"
#include "ts_hud.h"
#include "player_info.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"
#include "h9_customvgui.h"
#include "h9_strategy_calc.h"
#include "h9_strategy_hud.h"
#include "h9_teamchat.h"

#include <stdio.h>
#include <string.h>

namespace
{
using namespace h9st;

const float PANEL_SCALE = 0.40f; // the HUD panels' art scale at cl_h9_vgui_scale 1 (h9_arphud.cpp)
const int MAX_ROWS = 16;

// H9's purples (h9_arphud.cpp's): the title, a detail, the rail
const int LIT_R = 182, LIT_G = 145, LIT_B = 234;
const int DET_R = 166, DET_G = 154, DET_B = 192;
const int RAIL_R = 133, RAIL_G = 98, RAIL_B = 178;

cvar_t* s_cvOn;     // cl_h9_teamchat: the team chat window, 1 in Strategy, 2 in every team mode too, 0 never
cvar_t* s_cvGlobal; // cl_h9_teamchat_global: 1 global chat in the window too, in team colours; 0 team chat only
ChatLog s_log;
bool s_bTyping;
bool s_bShift;
char s_typed[TYPE_LEN + 1];
char s_level[64];
bool s_bInited;
float s_flLineAt = -1.0f; // the client's time the last line came into the window, -1 none this map

inline int Max(int a, int b) { return a > b ? a : b; }
inline int Round(float f) { return (int)(f + 0.5f); }

float UserScale()
{
	float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	return f <= 0.0f ? 1.0f : (f < 0.5f ? 0.5f : (f > 2.0f ? 2.0f : f));
}

void TextColour(int& r, int& g, int& b)
{
	r = 223;
	g = 213;
	b = 245;
	if (h9customvgui::PanelText(r, g, b))
		return;
	if (gViewPort)
	{
		CSchemeManager* sm = gViewPort->GetSchemeManager();
		int a = 0;
		sm->getFgColor(sm->getSchemeHandle("Primary Button Text"), r, g, b, a);
	}
}

// The local player's team, 0 for none.
int LocalTeam()
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (!local || local->index < 1 || local->index > MAX_PLAYERS_HUD)
		return 0;
	return g_PlayerExtraInfo[local->index].teamnumber;
}

bool WindowUp()
{
	if (!s_bInited)
		return false;
	const float on = s_cvOn ? s_cvOn->value : 1.0f;
	const int team = LocalTeam();
	return WindowWanted(on, H9Strategy_Active(), team == 1 || team == 2);
}

// A new map: the log goes with the last one.
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	memset(&s_log, 0, sizeof(s_log));
	s_bTyping = false;
	s_flLineAt = -1.0f;
}

// Seconds since the last line came into the window, -1 for none (or a clock that went back: a new map's).
float SinceLine()
{
	if (s_flLineAt < 0.0f)
		return -1.0f;
	const float since = gEngfuncs.GetClientTime() - s_flLineAt;
	return since < 0.0f ? -1.0f : since;
}

bool s_bShown; // drawn this frame (H9TeamChat_Rect)

class CH9TeamChatPanel : public CH9Surface
{
public:
	CH9TeamChatPanel() : m_pFont(nullptr), m_iRowTall(16), m_iRows(0), m_iTitleTall(16) { m_bPlainBox = true; }

	// Lays the window out for the log and the line being typed; its size is the frame's whatever the text says.
	void Setup()
	{
		const CH9Art* art = CH9Art::Find("#panel");
		const float s = ((float)ScreenHeight / 480.0f) * PANEL_SCALE * UserScale();
		SetArt(art, s);
		int inL = 8, inT = 6, inR = 8, inB = 6, corner = 0;
		if (art)
		{
			inL = Round(art->insetL * s);
			inT = Round(art->insetT * s);
			inR = Round(art->insetR * s);
			inB = Round(art->insetB * s);
			corner = Round(art->corner * s);
		}
		m_pFont = H9Font(H9V_FONT_TEXT, 0);
		m_iRowTall = H9FontTall(m_pFont) + H9FontTall(m_pFont) / 5;
		m_iTitleTall = m_iRowTall + m_iRowTall / 3;
		const int widePercent = h9hud::OocWidePercent(CVAR_GET_FLOAT("cl_h9_arphud_ooc_wide"));
		const int lines = h9hud::OocLines(CVAR_GET_FLOAT("cl_h9_arphud_ooc_lines"));
		const int msgLines = h9hud::OocMsgLines(CVAR_GET_FLOAT("cl_h9_arphud_ooc_msglines"));
		int wide = h9hud::OocWide(ScreenWidth, CHAT_MARGIN, widePercent);
		if (art)
			wide = Max(wide, 2 * corner + 8);
		m_iAvail = Max(40, wide - inL - inR - 2);
		int shown = lines;
		// the frame, with one row more at its foot for the line being typed
		int tall = h9hud::OocTall(m_iRowTall, m_iTitleTall, inT, inB + m_iRowTall, lines, ScreenHeight * 55 / 100, &shown);
		if (art)
			tall = Max(tall, 2 * corner + 4);
		vgui::Font* font = m_pFont;
		auto textWide = [font](const char* t) { return H9TextWide(font, t); };
		m_iRows = ChatRows(s_log, m_iAvail, shown, msgLines, textWide, m_Rows, MAX_ROWS);
		setSize(Max(8, wide), Max(8, tall));
		int x, y;
		ChatPlace(ScreenWidth, ScreenHeight, wide, tall, x, y);
		setPos(x, y);
	}

protected:
	void paint() override
	{
		int x0, y0, x1, y1;
		ContentBox(x0, y0, x1, y1);
		int tr, tg, tb;
		TextColour(tr, tg, tb);
		const int fontTall = H9FontTall(m_pFont);
		const int line = Max(1, m_iRowTall / 14);
		int y = y0;
		Text(m_pFont, x0, y + (m_iRowTall - fontTall) / 2, "[TEAM]", LIT_R, LIT_G, LIT_B);
		Box(x0, y + m_iRowTall + m_iRowTall / 8, x1, y + m_iRowTall + m_iRowTall / 8 + line, RAIL_R, RAIL_G, RAIL_B, 255);
		y += m_iTitleTall;
		for (int i = 0; i < m_iRows; i++)
		{
			const ChatRow& r = m_Rows[i];
			const int ty = y + (m_iRowTall - fontTall) / 2;
			int x = x0;
			x = Part(x, ty, r.text, r.tagLen, DET_R, DET_G, DET_B);
			const Rgb c = SideColour(r.team);
			x = Part(x, ty, r.text + r.tagLen, r.nameLen, c.r, c.g, c.b);
			Part(x, ty, r.text + r.tagLen + r.nameLen, (int)strlen(r.text) - r.tagLen - r.nameLen, tr, tg, tb);
			y += m_iRowTall;
		}
		// the line being typed, at the foot, on a faint band; a hint while nothing is typed
		const int by = y1 - m_iRowTall;
		Box(x0 - 2, by, x1 + 2, y1, RAIL_R, RAIL_G, RAIL_B, s_bTyping ? 70 : 25);
		char shown[TYPE_LEN + 8];
		if (s_bTyping)
		{
			// the end of what is typed, when it is wider than the row
			const char* from = s_typed;
			char probe[TYPE_LEN + 8];
			for (;;)
			{
				snprintf(probe, sizeof(probe), "> %s_", from);
				if (!*from || H9TextWide(m_pFont, probe) <= x1 - x0)
					break;
				from++;
			}
			snprintf(shown, sizeof(shown), "%s", probe);
			Text(m_pFont, x0, by + (m_iRowTall - fontTall) / 2, shown, tr, tg, tb);
		}
		else
			Text(m_pFont, x0, by + (m_iRowTall - fontTall) / 2, "say_team key: type here", DET_R, DET_G, DET_B);
	}

private:
	// n characters of text at x in a colour; the x after them
	int Part(int x, int y, const char* text, int n, int r, int g, int b)
	{
		if (n <= 0)
			return x;
		char part[h9hud::OOC_ROW_LEN];
		snprintf(part, sizeof(part), "%.*s", n, text);
		Text(m_pFont, x, y, part, r, g, b);
		// the width of the part with the character after it, less that character: so a trailing space counts
		char more[h9hud::OOC_ROW_LEN + 2];
		snprintf(more, sizeof(more), "%sx", part);
		return x + H9TextWide(m_pFont, more) - H9TextWide(m_pFont, "x");
	}

	vgui::Font* m_pFont;
	int m_iRowTall, m_iRows, m_iTitleTall, m_iAvail = 40;
	ChatRow m_Rows[MAX_ROWS];
};

CH9TeamChatPanel* s_pPanel = nullptr;
vgui::Panel* s_pParent = nullptr;
bool s_bDirty = true;

bool EnsurePanel()
{
	if (!gViewPort)
		return false;
	if (s_pParent == gViewPort && s_pPanel)
		return true;
	s_pParent = gViewPort;
	s_pPanel = new CH9TeamChatPanel();
	s_pPanel->setParent(gViewPort);
	s_pPanel->setVisible(false);
	s_bDirty = true;
	return true;
}

// Places and shows the window each frame while it is wanted; hides it otherwise.
class CHudH9TeamChat : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_bDirty = true;
		return true;
	}
	bool Draw(float flTime) override
	{
		CheckLevel();
		s_bShown = false;
		const bool up = WindowUp() && !TSHud_NoHud() && !gHUD.m_iIntermission && (!gViewPort || gViewPort->AllowedToPrintText());
		if (!up)
			s_bTyping = false;
		// in use, it is on the screen only while typing and for a while after a line (docs\STRATEGY.txt 15.4), never a box standing open
		if (!WindowShown(up, s_bTyping, SinceLine()))
		{
			if (s_pPanel)
				s_pPanel->setVisible(false);
			return true;
		}
		if (!EnsurePanel())
			return true;
		// laid out again when the text, the screen or the size cvars change; cheap enough to do on every change of what it shows
		static int s_w, s_h;
		if (s_bDirty || s_w != ScreenWidth || s_h != ScreenHeight || s_bTyping)
		{
			s_pPanel->Setup();
			s_w = ScreenWidth;
			s_h = ScreenHeight;
			s_bDirty = false;
		}
		s_pPanel->setVisible(true);
		s_bShown = true;
		return true;
	}
};
CHudH9TeamChat s_Hud;

void Send()
{
	char safe[TYPE_LEN + 1];
	SafeSay(s_typed, safe, sizeof(safe));
	if (safe[0])
	{
		char cmd[TYPE_LEN + 32];
		snprintf(cmd, sizeof(cmd), "say_team \"%s\"", safe);
		gEngfuncs.pfnClientCmd(cmd);
	}
	s_typed[0] = 0;
	s_bTyping = false;
	s_bDirty = true;
}
} // namespace

bool H9TeamChat_Take(const char* text, int clientIndex)
{
	if (!s_bInited || !text)
		return false;
	CheckLevel();
	const bool up = WindowUp();
	const char* name = nullptr;
	int team = 0;
	if (clientIndex > 0 && clientIndex <= MAX_PLAYERS_HUD)
	{
		gEngfuncs.pfnGetPlayerInfo(clientIndex, &g_PlayerInfoList[clientIndex]);
		name = g_PlayerInfoList[clientIndex].name;
		team = g_PlayerExtraInfo[clientIndex].teamnumber;
	}
	const ChatLine line = ParseSay(text, clientIndex, name, team);
	const ChatRoute route = Route(line.kind, up, !s_cvGlobal || s_cvGlobal->value != 0.0f);
	if (!route.window)
		return false;
	ChatAdd(s_log, line);
	s_flLineAt = gEngfuncs.GetClientTime();
	s_bDirty = true;
	PlaySound("misc/talk.wav", 1);
	return !route.chatArea;
}

bool H9TeamChat_KeyInput(bool down, int keynum, const char* binding)
{
	if (keynum == K_SHIFT)
	{
		s_bShift = down;
		return false; // the game sees shift as well
	}
	if (!s_bTyping)
	{
		// the say_team key types in the window while it is shown (and opens the engine's own line where it is not)
		if (down && binding && 0 == strcmp(binding, "messagemode2") && WindowUp())
		{
			s_bTyping = true;
			s_typed[0] = 0;
			s_bDirty = true;
			return true;
		}
		return false;
	}
	if (!down)
		return false; // a key held when typing began is let go in the game
	if (keynum == '`' || keynum == '~')
	{
		s_bTyping = false; // the console: typing stops
		return false;
	}
	switch (keynum)
	{
	case K_ESCAPE:
		s_bTyping = false;
		s_typed[0] = 0;
		break;
	case K_ENTER:
	case K_KP_ENTER:
		Send();
		break;
	case K_BACKSPACE:
	{
		const size_t n = strlen(s_typed);
		if (n)
			s_typed[n - 1] = 0;
		break;
	}
	default:
	{
		const int c = KeyChar(keynum, s_bShift);
		const size_t n = strlen(s_typed);
		if (c && n < TYPE_LEN)
		{
			s_typed[n] = (char)c;
			s_typed[n + 1] = 0;
		}
		break;
	}
	}
	s_bDirty = true;
	return true;
}

bool H9TeamChat_Rect(int& x, int& y, int& w, int& h)
{
	if (!s_bShown || !s_pPanel || !s_pPanel->isVisible())
		return false;
	s_pPanel->getPos(x, y);
	s_pPanel->getSize(w, h);
	return true;
}

void H9TeamChat_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	memset(&s_log, 0, sizeof(s_log));
	s_cvOn = CVAR_CREATE("cl_h9_teamchat", "1", FCVAR_ARCHIVE);
	s_cvGlobal = CVAR_CREATE("cl_h9_teamchat_global", "1", FCVAR_ARCHIVE);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 team chat window ------------------------------------------------------------------------------------------------------------
