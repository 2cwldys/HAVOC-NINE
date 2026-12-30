// ---- H9 team chat window ------------------------------------------------------------------------------------------------------------------
// h9_teamchat.h is the outline. The window is drawn as ARP's OOC panel is (h9_arphud.cpp, SetupOoc and paint): the "#panel" art at the HUD
// panels' scale, the textscheme's first font, a title row with the rail under it, the frame's width and lines from cl_h9_arphud_ooc_wide,
// _lines and _msglines; one row more at its foot is the line being typed. It stands in the left column (h9st::ChatPlace).
// On a Strategy map with the command UI on (cl_h9_st_ui 1) the chat is drawn in the UI v2 look instead (h9_teamchat_v2.h, client.dll item
// 256): the newest lines on plates above the vitals while reading, the console with the ALL | TEAM switch, the scrollback and the input
// while typing; the say key types to everyone there and the say_team key to the side, TAB switches, PGUP / PGDN scroll.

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
#include "h9_vidinit.h"
#include "h9_teamchat_v2.h"     // the chat in Strategy's UI v2 look (client.dll item 256)
#include "h9_cmdui_engine.h"    // H9CmdUi_On, H9CmdUi_Frame
#include "h9_commander_view.h"  // H9Commander_IsUp: the commander's own lines
#include "voice_status.h"       // whom the player has muted

#include <stdio.h>
#include <string.h>

bool CL_IsDead();
bool H9Board_IsBot(int slot); // vgui_ScorePanel.cpp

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
cvar_t* s_cvPing;   // cl_h9_st_chatsound: a ping for a player's line in Strategy, 1 all chat, 2 team chat only, 0 the game's own sound
cvar_t* s_cvPingVol; // cl_h9_st_chatsound_volume
cvar_t* s_cvGlobal; // cl_h9_teamchat_global: 1 global chat in the window too, in team colours; 0 team chat only
ChatLog s_log;
bool s_bTyping;
bool s_bShift;
char s_typed[h9chat::TYPE_MAX + 1]; // TYPE_LEN in the old look, TYPE_MAX in the new
char s_level[64];
bool s_bInited;
float s_flLineAt = -1.0f; // the client's time the last line came into the window, -1 none this map
// the UI v2 look's: the lines kept for its scrollback, the channel typed in, how far back it is scrolled, its box this frame, and each side's
// commander as the radar feed last showed him (0 none seen)
h9chat::History s_hist;
int s_chan = CHAT_TEAM;
int s_scroll;
h9chat::Box s_box;
int s_cmdr[h9st::MAX_SIDES + 1];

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
	return WindowWanted(on, H9Strategy_Active(), team >= 1 && team <= H9Strategy_Model().sides);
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
	s_hist.Clear();
	s_scroll = 0;
	memset(s_cmdr, 0, sizeof(s_cmdr));
}

// The chat in the UI v2 look: the command UI on, on a Strategy map. Elsewhere the window is the old one, and outside it the chat as it was.
bool V2()
{
	return H9CmdUi_On() && H9Strategy_Active();
}

int TypeMax()
{
	return V2() ? h9chat::TYPE_MAX : TYPE_LEN;
}

// Whether global chat comes into the window too (cl_h9_teamchat_global).
bool Global()
{
	return !s_cvGlobal || s_cvGlobal->value != 0.0f;
}

// Whether a speaker is his side's commander: the radar feed's commander arrow (the side's own; kept once seen), or the player himself while
// the commander's view is up.
bool IsCommander(int clientIndex, int team)
{
	const Model& m = H9Strategy_Model();
	for (int i = 0; i < m.nUnits && i < MAX_UNITS; i++)
		if (m.units[i].kind == UNIT_COMMANDER && m.units[i].player > 0 && m.units[i].side >= 1 && m.units[i].side <= m.sides)
			s_cmdr[m.units[i].side] = m.units[i].player;
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local && local->index == clientIndex && team >= 1 && team <= m.sides && H9Commander_IsUp())
		s_cmdr[team] = clientIndex;
	return clientIndex > 0 && team >= 1 && team <= m.sides && s_cmdr[team] == clientIndex;
}

// Whether a speaker is dead: the player himself by his health; another by the scoreboard's flag, where a server sends it.
bool IsDead(int clientIndex)
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local && local->index == clientIndex)
		return CL_IsDead();
	return clientIndex > 0 && clientIndex <= MAX_PLAYERS_HUD && g_PlayerExtraInfo[clientIndex].dead;
}

// Players on the channel: the side's for team chat, everyone's for global.
int Online(int team, bool sideOnly)
{
	int n = 0;
	for (int i = 1; i <= MAX_PLAYERS_HUD; i++)
	{
		gEngfuncs.pfnGetPlayerInfo(i, &g_PlayerInfoList[i]);
		if (!g_PlayerInfoList[i].name || !g_PlayerInfoList[i].name[0])
			continue;
		if (!sideOnly || g_PlayerExtraInfo[i].teamnumber == team)
			n++;
	}
	return n;
}

// The UI v2 look's frame: the console while typing, the newest lines while reading.
void DrawV2()
{
	cmdui::Ui& ui = H9CmdUi_Frame();
	h9chat::Painter p(ui);
	s_scroll = h9chat::ClampScroll(s_scroll, s_hist);
	if (s_bTyping)
	{
		const int team = LocalTeam();
		h9chat::Console c;
		c.chan = s_chan;
		c.scroll = s_scroll;
		c.typed = s_typed;
		c.side = team >= 1 && team <= H9Strategy_Model().sides ? team : 0;
		c.sideName = SideName(H9Strategy_Model(), c.side);
		c.online = Online(team, s_chan == CHAT_TEAM);
		s_box = p.Typing(s_hist, c);
	}
	else
		s_box = p.Reading(s_hist, gEngfuncs.GetClientTime());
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
		char shown[sizeof(s_typed) + 8];
		if (s_bTyping)
		{
			// the end of what is typed, when it is wider than the row
			const char* from = s_typed;
			char probe[sizeof(s_typed) + 8];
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
		if (!H9VidInit_Resize())
			s_level[0] = 0; // CheckLevel empties the window, also when the same map begins again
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
		if (V2())
		{
			// the UI v2 look draws it with the command UI; the old window stays hidden
			if (s_pPanel)
				s_pPanel->setVisible(false);
			DrawV2();
			s_bShown = s_box.have;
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
	char safe[sizeof(s_typed)];
	SafeSay(s_typed, safe, sizeof(safe));
	if (safe[0])
	{
		char cmd[sizeof(s_typed) + 32];
		// the UI v2 look's ALL channel says to everyone; the team channel (and the old window, always) to the side
		snprintf(cmd, sizeof(cmd), "%s \"%s\"", V2() && s_chan == CHAT_ALL ? "say" : "say_team", safe);
		gEngfuncs.pfnClientCmd(cmd);
	}
	s_typed[0] = 0;
	s_bTyping = false;
	s_scroll = 0;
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
	const ChatRoute route = Route(line.kind, up, Global());
	if (!route.window)
		return false;
	ChatAdd(s_log, line);
	h9chat::Line kept;
	if (h9chat::FromSay(line, IsCommander(clientIndex, team), IsDead(clientIndex), gEngfuncs.GetClientTime(), gHUD.m_flTime, kept, H9Strategy_Model().sides))
	{
		s_hist.Add(kept);
		if (s_scroll > 0 && s_hist.l[s_hist.n - 1].count == 1)
			s_scroll++; // scrolled back, the view stays where it is
	}
	s_flLineAt = gEngfuncs.GetClientTime();
	s_bDirty = true;
	H9TeamChat_Sound(text, clientIndex);
	return !route.chatArea;
}

void H9TeamChat_Sound(const char* text, int clientIndex)
{
	static float last = -10.0f;
	int sound = SOUND_GAME, kind = CHAT_OTHER;
	if (H9Strategy_Active() && s_cvPing && text)
	{
		kind = ParseSay(text, clientIndex, nullptr, 0).kind;
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		const bool known = clientIndex > 0 && clientIndex <= MAX_PLAYERS_HUD;
		sound = ChatSound(kind, local && local->index == clientIndex, known && H9Board_IsBot(clientIndex),
			known && GetClientVoiceMgr()->IsPlayerBlocked(clientIndex), (int)s_cvPing->value, (H9Strategy_Model().flags & FLAG_QUIETCHAT) != 0,
			gEngfuncs.GetClientTime(), last);
	}
	if (sound == SOUND_GAME)
		PlaySound("misc/talk.wav", 1);
	else if (sound == SOUND_PING)
	{
		float vol = s_cvPingVol ? s_cvPingVol->value : 0.5f;
		vol = vol < 0.0f ? 0.0f : (vol > 1.0f ? 1.0f : vol);
		gEngfuncs.pfnPlaySoundByNameAtPitch("arp/ooc.wav", vol, kind == CHAT_TEAM ? 106 : 100);
		gEngfuncs.Con_DPrintf("chat ping: player %d, %s, volume %.2f\n", clientIndex, kind == CHAT_TEAM ? "team" : "all", vol);
	}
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
		// the say_team key types in the window while it is shown (and opens the engine's own line where it is not); in the UI v2 look the say
		// key types in it too, to everyone (while global chat comes into it)
		if (down && binding && WindowUp())
		{
			const bool team = 0 == strcmp(binding, "messagemode2");
			const bool all = !team && 0 == strcmp(binding, "messagemode") && V2() && Global();
			if (team || all)
			{
				s_bTyping = true;
				s_typed[0] = 0;
				s_chan = team ? CHAT_TEAM : CHAT_ALL;
				s_scroll = 0;
				s_bDirty = true;
				return true;
			}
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
		s_scroll = 0;
		break;
	case K_TAB:
		// the UI v2 look's channel switch
		if (V2())
			s_chan = s_chan == CHAT_TEAM ? CHAT_ALL : CHAT_TEAM;
		break;
	case K_PGUP:
	case K_KP_PGUP:
	case K_MWHEELUP:
		if (V2())
			s_scroll = h9chat::ClampScroll(s_scroll + (keynum == K_MWHEELUP ? 1 : 3), s_hist);
		break;
	case K_PGDN:
	case K_KP_PGDN:
	case K_MWHEELDOWN:
		if (V2())
			s_scroll = h9chat::ClampScroll(s_scroll - (keynum == K_MWHEELDOWN ? 1 : 3), s_hist);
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
		if (c && (int)n < TypeMax())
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
	if (s_bShown && s_box.have && V2())
	{
		x = (int)s_box.x;
		y = (int)s_box.y;
		w = (int)(s_box.w + 0.5f);
		h = (int)(s_box.h + 0.5f);
		return true;
	}
	if (!s_bShown || !s_pPanel || !s_pPanel->isVisible())
		return false;
	s_pPanel->getPos(x, y);
	s_pPanel->getSize(w, h);
	return true;
}

// CHud::VidInit calls this by name (hud.cpp): it does not walk the list the H9 elements are in. The last map's lines stay behind.
void H9TeamChat_VidInit()
{
	s_Hud.VidInit();
}

void H9TeamChat_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	memset(&s_log, 0, sizeof(s_log));
	s_hist.Clear();
	s_cvOn = CVAR_CREATE("cl_h9_teamchat", "1", FCVAR_ARCHIVE);
	s_cvPing = CVAR_CREATE("cl_h9_st_chatsound", "1", FCVAR_ARCHIVE);
	s_cvPingVol = CVAR_CREATE("cl_h9_st_chatsound_volume", "0.5", FCVAR_ARCHIVE);
	s_cvGlobal = CVAR_CREATE("cl_h9_teamchat_global", "1", FCVAR_ARCHIVE);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 team chat window ------------------------------------------------------------------------------------------------------------
