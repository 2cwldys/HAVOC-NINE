// ---- H9 Strategy notices: the engine's part ------------------------------------------------------------------------------------------------
// h9_stnote.h is the outline, h9_stnote_calc.h the message, the feed and the column, h9_stnote_draw.h the drawing. Here: the message hook, the
// cvars and _h9stn, the canvas (the engine's blended fill and the HUD font, in the player's theme colour, as the Strategy window draws), the
// screen's other parts the column keeps clear of (the radar, the kill feed, the H9 VGUI's panels, the team chat window, the Strategy window,
// the commander's view), the sounds, the history on st_notices and in the Strategy window, and the commands.

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "keydefs.h"
#include "player_info.h"       // g_PlayerInfoList: a SayText line's speaker
#include "cl_entity.h"
#include "h9_theme.h"
#include "h9_vgui.h"            // H9Vgui_SafeArea, H9Vgui_ShownRects
#include "h9_strategy_hud.h"    // H9Strategy_Active, H9Strategy_RadarRect, H9Strategy_FeedRight
#include "h9_commander_view.h"  // H9Commander_IsUp
#include "h9_commander_calc.h"  // h9cmd::Lay: the top-down view's HUD
#include "h9_sttab.h"           // H9StTab_IsUp
#include "h9_teamsel.h"
#include "h9_teamchat.h"        // H9TeamChat_Rect
#include "h9_stnote.h"
#include "h9_vehicle_view.h" // H9Veh_InSeat
#include "h9_stnote_draw.h"
#include "h9_stkeys.h"         // the key names in the texts
#include "h9_stnote_v2.h"      // the same in the UI v2 look (cl_h9_st_ui 1)
#include "h9_cmdui_engine.h"   // H9CmdUi_On, H9CmdUi_Frame
#include "h9_cmdhud_v2.h"      // h9cmd::v2::Lay: the same view in the UI v2 look
#include "h9_sthud.h"          // H9StHud_VoteMsg, H9StHud_ShieldMsg
#include "h9_sthud_v2.h"       // OP_SHIELD
#include "h9_stgoal_v2.h"      // his next goal and the hints
#include "h9_vote_v2.h"
#include "h9_stsum_v2.h"       // the match's summary
#include "h9_force_v2.h"
#include "h9_fullmap.h"
#include "h9_farfire.h"
#include "h9_callouts.h"
#include "h9_hitmark.h"
#include "h9_vehdes.h"         // the vehicle designer's messages
#include "h9_respawn.h"        // H9Respawn_Msg: a dead player's spawn points
#include "h9_sthud.h"          // H9StHud_ObjectiveShown, H9StHud_ObjectiveRect

#include <stdio.h>
#include <string.h>


namespace
{
using namespace h9note;

const char* const INFOKEY = "_h9stn";
const int MSG_RATE = 32;            // notices read a second; what a window or a panel is filled with (its own ops) is not counted: the designer opens with a burst
const float LIST_SECONDS = 12.0f;   // st_notices shows the history this long
const float DEMO_SECONDS = 25.0f;   // cl_h9_st_notices_demo draws this long off a Strategy map
const int LIST_ROWS = 8;            // lines of the history st_notices shows at most

Feed s_feed;
Status s_status;            // the side's status panel at the left (OP_STATUS)
Sides s_sides;              // both sides for the team select window (OP_SIDES)
Live s_live[LIVE_SLOTS];    // the live lines under the crosshair (OP_PROGRESS)
HudText s_hud[HUDTEXT_SLOTS]; // other plugins' HUD texts, drawn as H9 panels (the router, 15.10b)
KillFeed s_kills;             // the kill feed, in the column on a Strategy map (15.10d)
cvar_t* s_cvOn;    // cl_h9_st_notices: 1 the toasts (the server sends H9StNote), 0 the old chat and centre lines
cvar_t* s_cvSound; // cl_h9_st_notices_sound: 1 a soft sound for each new toast, by its priority
int s_iColX, s_iColY, s_iColBottom; // what the kill feed and the notices cover now (H9StNote_Covers); bottom 0: nothing
cvar_t* s_cvMax;   // cl_h9_st_notices_max: toasts on show at once, 1 to 6
cvar_t* s_cvInfo;  // _h9stn
cvar_t* s_cvHints;  // cl_h9_st_hints: 1 a card with the keys the first times something comes up
cvar_t* s_cvSeen;   // cl_h9_st_hints_seen: how often he has seen each, a digit a hint
cvar_t* s_cvSimple; // cl_h9_st_simple: 1 a plain soldier's screen without the commander's business
h9st::Squad s_squad;
h9goal::Goal s_goal;
h9goal::Cards s_cards;
int s_cardSeat = -1;        // the seat he sat in at the last frame (H9Veh_SeatNow), -1 none
bool s_bGoals;      // this map's server has named a goal
bool s_bInited;
char s_level[64];
float s_flLastDraw;
float s_flMsgStart;
int s_iMsgCount;
float s_flListUntil = -1.0f; // st_notices: the history in the column until then
float s_flDemoUntil = -1.0f;

// the Strategy window's part
h9note::Rect s_tabPanel, s_tabBody, s_tabButton;
float s_flTabAt = -100.0f;
bool s_bTabOpen; // the history over the window's body
int s_iTabFirst;

float Value(cvar_t* c, float dflt) { return c ? c->value : dflt; }

float UserScale()
{
	float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	if (f <= 0.0f)
		f = 1.0f;
	return f < 0.5f ? 0.5f : (f > 2.0f ? 2.0f : f);
}

struct EngineCanvas : Canvas
{
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		if (a <= 0 || w <= 0 || h <= 0)
			return;
		h9theme::TintHeld(r, g, b);
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		else
			FillRGBA(x, y, w, h, r, g, b, a);
	}
	// the HUD font is added: its fade is its colour going dark
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b, int a) override
	{
		if (a <= 0 || !s || !s[0])
			return;
		h9theme::TintHeld(r, g, b);
		if (a < 255)
		{
			r = r * a / 255;
			g = g * a / 255;
			b = b * a / 255;
		}
		TSHud_DrawString(x, y, maxX, s, r, g, b);
	}
	int TextW(const char* s) override { return TSHud_StringWidth(s); }
	int CharH() override { return gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12; }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
};
EngineCanvas s_Canvas;

// A canvas that draws nothing and measures as the HUD font does: a panel's height before it is drawn.
struct MeasureCanvas : Canvas
{
	void Fill(int, int, int, int, int, int, int, int) override {}
	void Text(int, int, int, const char*, int, int, int, int) override {}
	int TextW(const char* s) override { return s_Canvas.TextW(s); }
	int CharH() override { return s_Canvas.CharH(); }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
};
MeasureCanvas s_Measure;

Metrics CurrentMetrics()
{
	return MetricsFor(ScreenWidth, ScreenHeight, s_Canvas.CharH(), UserScale());
}

// A new map or server: the toasts and the history go.
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	s_feed.Clear();
	s_status = Status();
	s_sides = Sides();
	for (Live& l : s_live)
		l = Live();
	for (HudText& h : s_hud)
		h = HudText();
	s_kills.Clear();
	s_goal = h9goal::Goal();
	s_squad = h9st::Squad();
	s_cards = h9goal::Cards();
	H9StHud_SummaryGone();
	s_bGoals = false;
	s_bTabOpen = false;
	s_flListUntil = -1.0f;
}

bool On()
{
	return Value(s_cvOn, 1) != 0.0f;
}

float Now()
{
	return gHUD.m_flTime;
}

void PlayFor(int snd)
{
	if (snd == SND_NONE || Value(s_cvSound, 1) == 0.0f)
		return;
	switch (snd)
	{
	case SND_INFO: PlaySound("h9/strategy/note_info.wav", 0.45f); break;
	case SND_GOOD: PlaySound("h9/strategy/note_good.wav", 0.5f); break;
	case SND_WARN: PlaySound("h9/strategy/note_warn.wav", 0.6f); break;
	case SND_ALERT: PlaySound("h9/strategy/note_alert.wav", 0.75f); break;
	default: break;
	}
}

const char* KeyOf(const char* cmd)
{
	return gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(cmd) : nullptr;
}

bool s_bTaken[13]; // this F key was pressed and runs a command of the player's own

const char* LookKey(const char* cmd, void*)
{
	const char* k = KeyOf(cmd);
	int n;
	const h9keys::Own* own = h9keys::Owns(n);
	for (int i = 0; i < n; i++)
		if (0 == strcmp(cmd, own[i].cmd) && h9keys::IsDefault(s_bTaken[own[i].f] ? "x" : "", k))
			return own[i].name;
	return k;
}

void ExpandText(char* text, int cap)
{
	if (!strstr(text, "{key:"))
		return;
	char out[256];
	h9keys::Expand(text, out, sizeof(out), LookKey, nullptr);
	Copy(text, cap, out);
}

// The notices of a plain soldier: as H9StGoal_Simple, and before the match too, when no goal has come yet (32 "has joined the game" and both
// commanders' votes stood in three notices then).
bool PlainFeed()
{
	return Value(s_cvSimple, 1) != 0.0f && H9CmdUi_On() && H9Strategy_OnMap() && !(s_status.have && (s_status.flags & S_YOU_COMMAND) != 0);
}

void Receive(const Note& in)
{
	Note n = in;
	ExpandText(n.title, sizeof(n.title));
	ExpandText(n.detail, sizeof(n.detail));
	ExpandText(n.plural, sizeof(n.plural));
	s_feed.maxShown = ClampI((int)Value(s_cvMax, 3), 1, PlainFeed() ? 2 : SHOW_MAX); // a soldier in a fight reads two at most; the commander has them all
	if (PlainFeed() && h9goal::Quiet(n))
	{
		s_feed.received++;
		s_feed.AddHistory(n, Now()); // st_notices has it
		return;
	}
	const int snd = s_feed.Push(n, Now());
	// the console keeps a line of each, for a player who looks back (the screen's chat does not)
	gEngfuncs.Con_DPrintf("[ST] %s: %s\n", n.title, n.detail);
	PlayFor(snd);
}

void CountHint(int id)
{
	char store[h9goal::HINTS + 1];
	h9goal::Count(store, s_cvSeen ? s_cvSeen->string : "", id);
	gEngfuncs.Cvar_Set("cl_h9_st_hints_seen", store);
}

void Hint(const h9goal::Hint& in)
{
	if (Value(s_cvHints, 1) == 0.0f || !s_cvSeen || h9goal::Seen(s_cvSeen->string, in.id) >= in.most)
		return;
	h9goal::Hint h = in;
	h9goal::Keys(in.text, h.text, sizeof(h.text), LookKey, nullptr);
	if (s_cards.Push(h, Now()))
		CountHint(h.id);
}

int MsgNote(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	const float now = Now();
	const int first = iSize > 0 && pbuf ? *(const unsigned char*)pbuf : 0;
	if (H9Hitmark_Msg(first, pbuf, iSize)) // (whether the notices are on or not)
		return 1;
	if (H9Far_Msg(first, pbuf, iSize))
		return 1;
	if (first == h9st::OP_SQUAD) // the map and the radar show it, whether the notices are on or not
	{
		if (h9st::ParseSquad(pbuf, iSize, s_squad))
			s_squad.at = now;
		else
			s_feed.refused++;
		return 1;
	}
	if (H9Callouts_Msg(first, pbuf, iSize))
		return 1;
	if (!On())
		return 1;
	if (first == OP_STATUS)
	{
		Status st;
		if (ParseStatus(pbuf, iSize, st))
		{
			st.at = now;
			s_status = st;
		}
		else
			s_feed.refused++;
		return 1;
	}
	if (first == OP_STATUS_OFF)
	{
		s_status = Status();
		return 1;
	}
	if (H9Respawn_Msg(first, pbuf, iSize))
		return 1;
	if (first == h9vote::OP_VOTE)
	{
		if (!H9StHud_VoteMsg(pbuf, iSize))
			s_feed.refused++;
		return 1;
	}
	if (H9FullMap_Msg(first, pbuf, iSize))
		return 1;
	if (H9VehDes_Msg(first, pbuf, iSize))
		return 1;
	if (first == h9goal::OP_GOAL)
	{
		h9goal::Goal g;
		if (h9goal::ParseGoal(pbuf, iSize, g))
		{
			const bool same = g.kind == s_goal.kind && 0 == strcmp(g.title, s_goal.title);
			g.at = same ? s_goal.at : now;
			s_goal = g;
			s_bGoals = s_bGoals || g.Has();
		}
		else
			s_feed.refused++;
		return 1;
	}
	if (first == h9goal::OP_HINT)
	{
		h9goal::Hint h;
		if (h9goal::ParseHint(pbuf, iSize, h))
			Hint(h);
		else
			s_feed.refused++;
		return 1;
	}
	if (first == h9force::OP_FORCE)
	{
		if (!H9StHud_ForceMsg(pbuf, iSize))
			s_feed.refused++;
		return 1;
	}
	if (first == h9stsum::OP_SUMMARY)
	{
		if (!H9StHud_SummaryMsg(pbuf, iSize))
			s_feed.refused++;
		return 1;
	}
	if (first == h9sthud::OP_SHIELD)
	{
		if (!H9StHud_ShieldMsg(pbuf, iSize))
			s_feed.refused++;
		return 1;
	}
	if (first == OP_SIDES)
	{
		if (!ParseSides(pbuf, iSize, s_sides))
			s_feed.refused++;
		else
			s_sides.at = now, H9Strategy_SetKeyZone(s_sides.key);
		return 1;
	}
	if (first == OP_PROGRESS)
	{
		int slot = 0;
		Live l;
		if (ParseProgress(pbuf, iSize, slot, l))
		{
			if (l.used)
				PutLive(s_live, slot, l, now);
			else if (s_live[slot].used && s_live[slot].until > now)
				s_live[slot].until = now; // ended: it fades
		}
		else
			s_feed.refused++;
		return 1;
	}
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	if (++s_iMsgCount > MSG_RATE)
		return 1;
	int op = 0;
	Note n;
	if (!Parse(pbuf, iSize, op, n))
	{
		s_feed.refused++;
		return 1;
	}
	if (op == OP_CLEAR)
	{
		const int refused = s_feed.refused;
		s_feed.Clear();
		s_feed.refused = refused;
		return 1;
	}
	Receive(n);
	return 1;
}

// _h9stn is what the server reads: 1 while this game shows the toasts, 2 with the respawn screen and the UI v2 windows, 3 with {key:...} in the texts,
// 4 with the goal and the hints (ops 20 and 21).
void SyncUserinfo()
{
	if (!s_cvInfo)
		return;
	const char* want = On() ? (H9CmdUi_On() ? "4" : "1") : "0"; // 2 and more: the respawn screen too (h9_respawn.cpp)
	if (!s_cvInfo->string || 0 != strcmp(s_cvInfo->string, want))
		gEngfuncs.Cvar_Set(INFOKEY, want);
}

bool TabletFresh()
{
	return H9StTab_IsUp() && Now() - s_flTabAt < 0.5f && Now() >= s_flTabAt;
}

h9note::Rect R(const h9cmd::Rect& r)
{
	return MakeRect(r.x, r.y, r.w, r.h);
}

// The screen this frame, for the column.
Scene BuildScene()
{
	Scene sc;
	const int W = ScreenWidth, H = ScreenHeight;
	int x, y, w, h;
	if (H9Commander_IsUp())
	{
		const h9cmd::Layout l = H9CmdUi_On() ? h9cmd::v2::Lay(H9CmdUi_Frame()).l : h9cmd::Lay(W, H);
		if (H9StHud_ObjectiveRect(x, y, w, h))
			sc.Avoid(x, y, w, h);
		TopDown(sc, W, H, R(l.top), R(l.miniBox), R(l.bar), R(l.info));
		sc.Avoid(W / 2, 0, W / 2, FEED_LINES * FEED_LINE + 6); // the kill feed, at the right edge without the radar
	}
	else
	{
		h9note::Rect radar;
		const bool have = H9Strategy_RadarRect(radar.x, radar.y, radar.w, radar.h);
		const int feedRight = H9Strategy_FeedRight();
		OnFoot(sc, W, H, have ? &radar : nullptr, feedRight);
		int x0, y0, x1, y1;
		H9Vgui_SafeArea(x0, y0, x1, y1);
		sc.top = MaxI(sc.top, y0);
		sc.bottom = MinI(sc.bottom, y1);
		if (H9StHud_ObjectiveRect(x, y, w, h))
			sc.Avoid(x, y, w, h);
	}
	int rects[16][4];
	const int n = H9Vgui_ShownRects(rects, 16);
	for (int i = 0; i < n; i++)
		sc.Avoid(rects[i][0], rects[i][1], rects[i][2], rects[i][3]);
	if (H9TeamChat_Rect(x, y, w, h))
		sc.Avoid(x, y, w, h);
	if (TabletFresh())
		sc.Avoid(s_tabPanel.x - 4, s_tabPanel.y - 4, s_tabPanel.w + 8, s_tabPanel.h + 8); // with its corner brackets
	return sc;
}

bool Showing(float now)
{
	if (!s_bInited || !On() || TSHud_NoHud() || gHUD.m_iIntermission)
		return false;
	return H9Strategy_Active() || (s_flDemoUntil > now && now >= s_flDemoUntil - DEMO_SECONDS - 1.0f);
}

const char* const LIST_HINT = "st_notices closes";

// The player's own name, for the kill feed's "you" and "killed you".
const char* LocalName()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!me || me->index < 1 || me->index > MAX_PLAYERS_HUD)
		return "";
	gEngfuncs.pfnGetPlayerInfo(me->index, &g_PlayerInfoList[me->index]);
	return g_PlayerInfoList[me->index].name ? g_PlayerInfoList[me->index].name : "";
}

// The kill feed is ours on a Strategy map with the notices on (15.10d); TS's DeathNotice draws nothing there.
bool KillFeedOwned()
{
	return s_bInited && On() && H9Strategy_Active();
}

// The status panel at the left (not in the commander's view, whose strip says the same; not under the Strategy window) and the live lines
// under the crosshair.
void DrawLeftAndCentre(const Metrics& m, float now, cmdui::Ui* ui)
{
	Painter p(s_Canvas, m);
	if (s_flDemoUntil > now && s_status.have)
		s_status.at = now; // cl_h9_st_notices_demo holds its panel
	if (s_status.Shown(now) && !H9Commander_IsUp() && !H9StHud_ObjectiveShown()) // the clusters say the same
	{
		const int W = ScreenWidth, H = ScreenHeight;
		const int w = ClampI((int)(300.0f * m.s + 0.5f), 200, MaxI(200, W * 30 / 100));
		const int x = 10;
		int y = H * 20 / 100;
		// before the countdown a side has neither credits nor zones: a panel of zeros says nothing (the vote is on its own strip)
		bool show = s_status.zonesUs > 0 || s_status.zonesThem > 0; // nor are the last match's credits news in the next one's lobby
		if (TabletFresh() && s_tabPanel.x < x + w + 6)
			show = false;
		int cx, cy, cw, ch;
		if (show && H9TeamChat_Rect(cx, cy, cw, ch) && cx < x + w)
		{
			// the team chat window shows: the panel stands above it, or waits while there is no room
			Painter measure(s_Measure, m);
			const int h = ui ? (int)V2(*ui, m).StatusH(s_status) : measure.StatusPanel(s_status, x, y, w, now);
			if (cy < y + h + 6)
			{
				y = cy - h - 6;
				int x0, y0, x1, y1;
				H9Vgui_SafeArea(x0, y0, x1, y1);
				show = y >= y0;
			}
		}
		if (show && ui)
		{
			V2 v(*ui, m);
			v.StatusPanel(s_status, x, y, MaxI(w, ui->Si(360)));
		}
		else if (show)
			p.StatusPanel(s_status, x, y, w, now);
	}
	if (H9StTab_IsUp() || H9FullMap_IsUp() || H9VehDes_IsUp() || H9TeamSel_IsUp())
		return; // the lines under the crosshair wait behind an open window: they stood across its rows
	if (ui)
	{
		V2 v(*ui, m);
		v.LiveLines(s_live, now, ScreenWidth / 2.0f, ScreenHeight / 2.0f + ScreenHeight * 8 / 100.0f, H9StHud_ObjectiveShown() ? 1 << LIVE_ZONE : 0); // the zone's stands with the zones
		return;
	}
	p.LiveLines(s_live, now, ScreenWidth / 2, ScreenHeight / 2 + ScreenHeight * 7 / 100);
}

// The card with the keys: over the middle's lower part, away while a window or the commander's view is up.
void DrawHint(cmdui::Ui& ui, float now)
{
	const int seat = H9Veh_InSeat() ? H9Veh_SeatNow() : -1;
	if (seat != s_cardSeat)
	{
		if (s_cards.cur.now && now - s_cards.from > 0.6f)
			s_cards.End(now); // a seat's keys go with the seat, and another seat has its own (which may have come a moment before the seat)
		s_cardSeat = seat;
	}
	if (s_cards.cur.now && now - s_cards.from > 1.0f && seat < 0)
		s_cards.End(now);
	if (const int id = s_cards.Turn(now))
		CountHint(id);
	if (!s_cards.Up(now) || Value(s_cvHints, 1) == 0.0f)
		return;
	if (H9StTab_IsUp() || H9FullMap_IsUp() || H9VehDes_IsUp() || H9TeamSel_IsUp() || H9Commander_IsUp() || H9Respawn_IsUp() || H9StHud_SummaryUp())
	{
		s_cards.End(now);
		return;
	}
	h9goal::Painter card(ui);
	float bottom = ScreenHeight * 0.80f;
	if (H9Veh_InSeat()) // the vehicle seen from behind stands there: under the match bar and his goal's line, over the sky
		bottom = H9StHud_ObjectiveBottom() + ui.S(12) + card.CardH(s_cards.cur);
	card.Card(s_cards.cur, bottom, s_cards.Alpha(now));
}

class CHudH9StNote : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	void InitHUDData() override { s_level[0] = 0; }
	void Think() override { SyncUserinfo(); }
	bool Draw(float flTime) override
	{
		CheckLevel();
		const float now = Now();
		float dt = now - s_flLastDraw;
		s_flLastDraw = now;
		if (dt < 0.0f || dt > 0.25f)
			dt = 0.25f;
		if (!H9StTab_IsUp())
			s_bTabOpen = false;
		s_iColBottom = 0;
		if (!Showing(now))
			return true;
		h9theme::Refresh();
		// the UI v2 look (cl_h9_st_ui 1): the same layout with the new look's sizes, drawn through the command UI
		cmdui::Ui* ui = H9CmdUi_On() ? &H9CmdUi_Frame() : nullptr;
		const Metrics m = ui ? MetricsV2(CurrentMetrics(), *ui, ScreenWidth) : CurrentMetrics();
		H9CmdUiBatch batch;
		{
			// other plugins' HUD texts, as panels where they put them
			if (ui)
			{
				V2 hv(*ui, m);
				for (const HudText& h : s_hud)
					hv.HudTextPanel(h, now);
			}
			else
			{
				Painter hp(s_Canvas, m);
				for (const HudText& h : s_hud)
					hp.HudTextPanel(h, now);
			}
		}
		DrawLeftAndCentre(m, now, ui);
		if (ui && H9Strategy_Active())
			DrawHint(*ui, now);
		const Scene sc = BuildScene();
		const Column col = Place(sc, m);
		Painter p(s_Canvas, m);
		if (s_flListUntil > now && col.ok && !TabletFresh())
		{
			// st_notices: the history where the toasts stand
			if (ui)
			{
				V2 v(*ui, m);
				v.History(s_feed, MakeRect(col.x, col.y, col.w, MinI(v.HistoryHeight(LIST_ROWS), col.Room())), now, 0, LIST_HINT, true);
			}
			else
				p.History(s_feed, MakeRect(col.x, col.y, col.w, MinI(HistoryHeight(m, LIST_ROWS), col.Room())), now, 0, LIST_HINT, true);
			s_feed.Seen(now);
			return true;
		}
		// the kill feed first, at the column's top; the notices under it
		Column rest = col;
		if (KillFeedOwned())
		{
			const int kh = ui ? V2(*ui, m).KillRows(s_kills, col, now, LocalName(), H9StHud_KillPicture) : p.KillRows(s_kills, col, now);
			rest.y += kh;
			rest.ok = col.ok && rest.Room() >= ToastH(m, 1, true);
		}
		s_iColX = col.x, s_iColY = col.y, s_iColBottom = rest.y > col.y ? rest.y : 0;
		if (ui)
		{
			if (!H9StHud_SummaryUp()) // it says how the match ended, larger
				s_iColBottom = MaxI(s_iColBottom, V2(*ui, m).Stack(s_feed, rest, now, dt));
		}
		else
			p.Stack(s_feed, rest, now, dt);
		return true;
	}
};
CHudH9StNote s_Hud;

void CmdList()
{
	if (H9StTab_IsUp())
	{
		s_bTabOpen = !s_bTabOpen;
		s_iTabFirst = 0;
		return;
	}
	const float now = Now();
	s_flListUntil = s_flListUntil > now ? -1.0f : now + LIST_SECONDS;
	if (s_flListUntil > now)
		s_feed.Seen(now);
}

// Sample notices, one of each priority and a burst, for a look at them anywhere (off a Strategy map they show for DEMO_SECONDS).
void CmdDemo()
{
	s_flDemoUntil = Now() + DEMO_SECONDS;
	auto note = [](int kind, int flags, int side, const char* title, const char* detail, const char* plural) {
		Note n;
		memset(&n, 0, sizeof(n));
		n.kind = kind;
		n.flags = flags;
		n.side = side;
		Copy(n.title, sizeof(n.title), title);
		Copy(n.detail, sizeof(n.detail), detail);
		Copy(n.plural, sizeof(n.plural), plural);
		Receive(n);
	};
	note(K_RESEARCH, LEVEL_INFO | F_GOOD, 1, "Research done", "Composite armour: our vehicles take less damage.", "");
	note(K_ZONE, LEVEL_WARN, 2, "Zone under attack", "The enemy is taking zone C (Cooling Towers).", "");
	note(K_ATTACK, LEVEL_ALERT, 1, "Base under attack", "Our Vehicle Factory is under attack.", "# of our buildings under attack");
	note(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Buggy was destroyed.", "# of our vehicles destroyed");
	note(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Tank was destroyed.", "# of our vehicles destroyed");
	note(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our APC was destroyed by Enforcer 4.", "# of our vehicles destroyed");
	// the status panel and two live lines, held for the demo's time
	const float now = Now();
	Status st;
	st.have = true;
	st.at = now;
	st.side = 1;
	st.flags = S_YOU_COMMAND;
	st.pool = 10915;
	st.zonesUs = 4;
	st.zonesThem = 3;
	st.zones = 9;
	st.nodesUs = 2;
	st.nodesThem = 1;
	st.nodes = 6;
	st.mutiny = 21;
	st.holdThem = 47;
	Copy(st.commander, sizeof(st.commander), "Enforcer 1");
	s_status = st;
	Live a;
	a.used = true;
	a.kind = K_BUILDING;
	a.permille = 450;
	a.until = DEMO_SECONDS;
	Copy(a.text, sizeof(a.text), "Building the Barracks");
	PutLive(s_live, 0, a, now);
	Live b = a;
	b.kind = K_ZONE;
	b.flags = LEVEL_WARN;
	b.permille = 630;
	Copy(b.text, sizeof(b.text), "Taking zone C (Cooling Towers)");
	PutLive(s_live, 1, b, now);
}

void CmdState()
{
	const float now = Now();
	gEngfuncs.Con_Printf("Strategy notices: cl_h9_st_notices %d, _h9stn %s; %d received, %d merged, %d held back by the rate, %d refused; %d on show\n",
		On() ? 1 : 0, s_cvInfo && s_cvInfo->string ? s_cvInfo->string : "?", s_feed.received, s_feed.merged, s_feed.limited, s_feed.refused,
		s_feed.Live(now));
	for (int i = 0; i < s_feed.nHist; i++)
	{
		const Line& l = s_feed.hist[i];
		char age[12];
		Age(age, sizeof(age), now - l.last);
		gEngfuncs.Con_Printf("  %4s  kind %2d  level %d  side %d  x%-2d %s: %s\n", age, l.note.kind, l.note.Level(), l.note.side, l.count, l.note.title, l.shown);
	}
}
} // namespace

// The router (15.10b): on a Strategy map, with the notices on.
static bool Routing()
{
	return s_bInited && On() && H9Strategy_Active();
}

bool H9StNote_SayText(const char* text, int clientIndex)
{
	if (!Routing() || !text)
		return false;
	const char* name = nullptr;
	if (clientIndex > 0 && clientIndex <= MAX_PLAYERS_HUD)
	{
		gEngfuncs.pfnGetPlayerInfo(clientIndex, &g_PlayerInfoList[clientIndex]);
		name = g_PlayerInfoList[clientIndex].name;
	}
	if (IsPlayerSay(text, clientIndex, name))
		return false; // a player's chat stays chat
	Note n;
	if (RouteLine(text, false, n))
		Receive(n);
	return true;
}

// TS's own notices (the TSMessage: a headshot, a blade kill, the slow motion), localised by the caller.
bool H9StNote_TSMessage(const char* text)
{
	if (!Routing() || !text)
		return false;
	// the round game's own countdown to a respawn: Strategy's respawn screen says when he comes back
	const char* t = text;
	while (*t && (unsigned char)*t <= ' ')
		t++;
	const char* d = t;
	while ((*d >= '0' && *d <= '9') || (*d && (unsigned char)*d <= ' '))
		d++;
	if (!*d || 0 == strncmp(t, "Press Fire To Play", 18))
		return true;
	Note n;
	if (!RouteLine(text, false, n))
		return true;
	if (strstr(text, "eadshot") || strstr(text, "EADSHOT"))
	{
		n.kind = K_HEADSHOT;
		Copy(n.title, sizeof(n.title), "Headshot");
	}
	else if (0 == strcmp(n.title, "Server"))
	{
		n.kind = K_MATCH;
		Copy(n.title, sizeof(n.title), "The Specialists");
		// "Enforcer 12 is a Hard Target! 3 kills in a row!": in a battle of 48 that is another man's news. His own he keeps
		const int me = gEngfuncs.GetLocalPlayer() ? gEngfuncs.GetLocalPlayer()->index : 0;
		const char* own = me >= 1 && me <= MAX_PLAYERS_HUD ? LocalName() : nullptr;
		if (H9StGoal_Simple() && own && own[0] && !strstr(n.detail, own) && !strstr(n.detail, "You"))
		{
			s_feed.received++;
			s_feed.AddHistory(n, Now()); // st_notices has it
			return true;
		}
	}
	Receive(n);
	return true;
}

// The engine's own console lines from the server (svc_print, handed over by engine-h9-printhook.patch while this hooks H9Print: the server
// console's say, a player dropped), on a Strategy map while
// the console is closed: a line a player asked for in his console (a plugin's console_print) stays in the console.
static int MsgPrint(const char* pszName, int iSize, void* pbuf)
{
	if (!Routing() || !pbuf || iSize <= 0 || gEngfuncs.Con_IsVisible())
		return 1;
	char buf[512];
	const int n = iSize < (int)sizeof(buf) - 1 ? iSize : (int)sizeof(buf) - 1;
	memcpy(buf, pbuf, n);
	buf[n] = 0;
	char* line = buf;
	while (line && *line)
	{
		char* e = strchr(line, '\n');
		if (e)
			*e = 0;
		Note note;
		if (RouteLine(line, false, note))
		{
			if (0 == strcmp(note.title, "Server"))
				Copy(note.title, sizeof(note.title), "Server says");
			Receive(note);
		}
		line = e ? e + 1 : nullptr;
	}
	return 1;
}

bool H9StNote_KillFeed()
{
	return KillFeedOwned();
}

void H9StNote_Kill(const char* killer, int killerTeam, const char* victim, int victimTeam, const char* weapon, int flags)
{
	if (!KillFeedOwned())
		return;
	const float life = CVAR_GET_FLOAT("hud_deathnotice_time");
	const int sides = H9Strategy_Model().sides; // 2 until the server says more: a spectator's team 3 is no side then
	s_kills.Add(killer, killerTeam >= 1 && killerTeam <= sides ? killerTeam : 0, victim, victimTeam >= 1 && victimTeam <= sides ? victimTeam : 0, weapon, flags,
		Now(), life > 0.0f ? life : KILL_LIFE);
}

bool H9StNote_KilledAI(const char* name)
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!KillFeedOwned() || !me || !name || !name[0])
		return false;
	if (0 == strncmp(name, "a ", 2))
		name += 2;
	else if (0 == strncmp(name, "an ", 3))
		name += 3;
	const char* own = LocalName();
	const int side = me->index >= 1 && me->index <= MAX_PLAYERS_HUD ? g_PlayerExtraInfo[me->index].teamnumber : 0;
	// of two sides a side's soldier can only be the other's; the zones' own defenders have none
	const int foe = strstr(name, "soldier") && H9Strategy_Model().sides <= 2 && (side == 1 || side == 2) ? 3 - side : 0;
	H9StNote_Kill(own ? own : "You", side, name, foe, "", 0);
	return true;
}

bool H9StNote_TextMsg(bool centre, const char* text)
{
	if (!Routing())
		return false;
	Note n;
	if (!RouteLine(text, centre, n))
		return true; // an empty line: nothing to show either way
	Receive(n);
	return true;
}

bool H9StNote_HudText(const char* name, float x, float y, int r, int g, int b, float fadein, float hold, float fadeout, const char* text)
{
	if (!Routing() || !text)
		return false;
	HudText h;
	Copy(h.name, sizeof(h.name), name ? name : "");
	Copy(h.text, sizeof(h.text), text);
	h.x = x;
	h.y = y;
	h.r = r;
	h.g = g;
	h.b = b;
	h.in = fadein < 0.0f ? 0.0f : (fadein > 5.0f ? 5.0f : fadein);
	h.hold = hold < 0.0f ? 0.0f : (hold > 60.0f ? 60.0f : hold);
	h.out = fadeout < 0.0f ? 0.0f : (fadeout > 5.0f ? 5.0f : fadeout);
	PutHudText(s_hud, h, Now());
	return true;
}

int H9StNote_TabletRoom(int lineH)
{
	if (!s_bInited || !On())
		return 0;
	if (H9CmdUi_On())
	{
		cmdui::Ui& ui = H9CmdUi_Frame();
		return (int)(V2(ui, MetricsV2(CurrentMetrics(), ui, ScreenWidth)).TabletW(s_feed, lineH) + 0.99f);
	}
	return s_tabButton.w > 0 ? s_tabButton.w + 6 : 0; // the old look: as it stood in the last frame
}

void H9StNote_InTablet(int px, int py, int pw, int ph, int bx, int by, int bw, int bh, int lx, int ly, int lw, int lh)
{
	if (!s_bInited)
		return;
	const float now = Now();
	s_tabPanel = MakeRect(px, py, pw, ph);
	s_tabBody = MakeRect(bx, by, bw, bh);
	s_flTabAt = now;
	if (!On())
	{
		s_tabButton = MakeRect(0, 0, 0, 0);
		return;
	}
	h9theme::Refresh();
	if (H9CmdUi_On())
	{
		cmdui::Ui& ui = H9CmdUi_Frame();
		V2 v(ui, MetricsV2(CurrentMetrics(), ui, ScreenWidth));
		s_tabButton = v.Tablet(s_feed, s_tabBody, MakeRect(lx, ly, lw, lh), s_bTabOpen, s_iTabFirst, now);
	}
	else
	{
		Painter p(s_Canvas, CurrentMetrics());
		s_tabButton = p.Tablet(s_feed, s_tabBody, MakeRect(lx, ly, lw, lh), s_bTabOpen, s_iTabFirst, now);
	}
	if (s_bTabOpen)
		s_feed.Seen(now);
}

bool H9StNote_TabClick(int mx, int my)
{
	if (!s_bInited || !On() || !TabletFresh())
		return false;
	if (s_tabButton.Has(mx, my))
	{
		s_bTabOpen = !s_bTabOpen;
		s_iTabFirst = 0;
		PlaySound(s_bTabOpen ? "common/wpn_moveselect.wav" : "common/wpn_select.wav", 0.5f);
		return true;
	}
	return s_bTabOpen && s_tabBody.Has(mx, my);
}

bool H9StNote_TabKey(bool down, int keynum)
{
	if (!s_bInited || !On() || !H9StTab_IsUp())
		return false;
	if (keynum == 'n' || keynum == 'N')
	{
		if (down)
		{
			s_bTabOpen = !s_bTabOpen;
			s_iTabFirst = 0;
			PlaySound(s_bTabOpen ? "common/wpn_moveselect.wav" : "common/wpn_select.wav", 0.5f);
		}
		return true;
	}
	if (!s_bTabOpen)
		return false;
	switch (keynum)
	{
	case K_ESCAPE:
		if (down)
			s_bTabOpen = false;
		return true;
	case K_UPARROW:
	case K_MWHEELUP:
		if (down && s_iTabFirst > 0)
			s_iTabFirst--;
		return true;
	case K_DOWNARROW:
	case K_MWHEELDOWN:
		if (down)
			s_iTabFirst++;
		return true;
	case K_ENTER:
	case K_KP_ENTER:
		return true;
	default:
		break;
	}
	if (keynum >= '0' && keynum <= '9')
		return true;
	// another key the window knows (its tabs): back to the tab
	if (down && (keynum == K_TAB || keynum == K_LEFTARROW || keynum == K_RIGHTARROW))
		s_bTabOpen = false;
	return false;
}

const h9note::Sides& H9StNote_Sides()
{
	return s_sides;
}

const h9goal::Goal& H9StGoal_Get()
{
	return s_goal;
}

const h9st::Squad& H9StSquad_Get()
{
	return s_squad;
}

float H9StGoal_Dist(float* at)
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!me || !s_goal.Place())
		return -1.0f;
	float p[3] = {s_goal.x, s_goal.y, s_goal.z};
	cl_entity_t* e = s_goal.ent > 0 ? gEngfuncs.GetEntityByIndex(s_goal.ent) : nullptr;
	if (e && e->curstate.messagenum == me->curstate.messagenum)
		for (int i = 0; i < 3; i++)
			p[i] = e->origin[i];
	if (at)
		at[0] = p[0], at[1] = p[1], at[2] = p[2];
	const float dx = p[0] - me->origin[0], dy = p[1] - me->origin[1];
	return sqrtf(dx * dx + dy * dy);
}

bool H9StGoal_Simple()
{
	return s_bInited && s_bGoals && Value(s_cvSimple, 1) != 0.0f && H9CmdUi_On() && H9Strategy_Active() && !(s_status.have && (s_status.flags & S_YOU_COMMAND) != 0);
}

const h9note::Status& H9StNote_Status()
{
	return s_status;
}

bool H9StNote_Covers(int x, int y, int half, int& left)
{
	if (!s_bInited || s_iColBottom <= 0 || x + half < s_iColX || y + half < s_iColY || y - half > s_iColBottom)
		return false;
	left = s_iColX;
	return true;
}

const h9note::Live* H9StNote_Live(int slot)
{
	return slot >= 0 && slot < LIVE_SLOTS && s_live[slot].used && s_live[slot].until > Now() ? &s_live[slot] : nullptr;
}

const h9note::Live* H9StNote_LiveShown(int slot)
{
	return slot >= 0 && slot < LIVE_SLOTS && s_live[slot].Shown(Now()) ? &s_live[slot] : nullptr;
}

void H9StNote_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvOn = CVAR_CREATE("cl_h9_st_notices", "1", FCVAR_ARCHIVE);
	s_cvSound = CVAR_CREATE("cl_h9_st_notices_sound", "1", FCVAR_ARCHIVE);
	s_cvMax = CVAR_CREATE("cl_h9_st_notices_max", "3", FCVAR_ARCHIVE);
	s_cvInfo = CVAR_CREATE(INFOKEY, "1", 0);
	s_cvHints = CVAR_CREATE("cl_h9_st_hints", "1", FCVAR_ARCHIVE);
	s_cvSeen = CVAR_CREATE("cl_h9_st_hints_seen", "", FCVAR_ARCHIVE);
	s_cvSimple = CVAR_CREATE("cl_h9_st_simple", "1", FCVAR_ARCHIVE);
	gEngfuncs.pfnHookUserMsg("H9StNote", MsgNote);
	gEngfuncs.pfnHookUserMsg("H9Print", MsgPrint); // the engine's own, engine-h9-printhook.patch (never a server's message)
	gEngfuncs.pfnAddCommand("st_notices", CmdList);
	gEngfuncs.pfnAddCommand("cl_h9_st_notices_demo", CmdDemo);
	gEngfuncs.pfnAddCommand("cl_h9_st_notices_state", CmdState);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 Strategy notices -----------------------------------------------------------------------------------------------------------------

// The keys some commands have on a Strategy map as long as the player has bound neither (h9_stkeys.h): F4 st_nearby (st_seats.sma), F3
// st_designate (st_designator.sma).
// Nothing is written into his settings. The vote strip takes F1 to F4 before this while it shows.
bool H9StKeys_Event(bool down, int keynum, const char* binding)
{
	int n;
	const h9keys::Own* own = h9keys::Owns(n);
	for (int i = 0; i < n; i++)
	{
		if (keynum != K_F1 + own[i].f - 1)
			continue;
		s_bTaken[own[i].f] = binding && binding[0];
		if (!H9Strategy_OnMap() || H9StTab_IsUp() || gEngfuncs.Con_IsVisible() || !h9keys::IsDefault(binding, KeyOf(own[i].cmd)))
			return false;
		if (down)
			gEngfuncs.pfnServerCmd(own[i].cmd);
		return true;
	}
	return false;
}
