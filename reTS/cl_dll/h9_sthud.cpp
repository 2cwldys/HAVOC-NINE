// ---- H9 Strategy: the in-fight HUD clusters in the game (h9_sthud.h) --------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "triangleapi.h"
#include "keydefs.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_cmdui_engine.h"
#include "h9_commander_view.h" // H9Commander_IsUp: his view has its own strip
#include "h9_strategy_hud.h"
#include "h9_sthud.h"
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_sthud_v2.h"
#include "h9_stgoal_v2.h"
#include "h9_vote_v2.h"
#include "h9_stsum_v2.h"
#include "h9_sttab.h" // H9StTab_Close
#include "h9_fullmap.h"
#include "h9_force_v2.h"
#include "h9_respawn.h"        // H9Respawn_IsUp: it has the wave's clock itself
#include "h9_vehicle_view.h"   // H9Veh_InSeat
#include "h9_stnote.h"         // H9StNote_Status, H9StNote_Live: the side's status and what he is placing
#include "../dlls/ts_weapon_info.h"
#include "h9_fieldgear.h"      // H9FieldGear_Name
extern bool EV_ShooterIsMech(int idx); // ev_ts.cpp
#include "ms/weaponslots.h"    // MSSlots_HeldName, MSSlots_On
#include "ms/abilityhud.h"     // MSAbilityHud_Shown
#include "ms/implanthud.h"
#include "ms/eventlog.h"       // MSEventLog_Top
#include "h9_racehud.h"        // H9RaceHud_MapTall
#include "h9_customvgui.h"     // NewLook
#include "vgui_H9Panel.h"      // H9PanelV2_Arp, H9PanelV2_ArpFrame

extern int g_iTSUseCash; // the server runs TS's cash (SrvSett 1)

#include <stdio.h>
#include <string.h>

namespace
{
float s_flShown = -1.0f; // when the objective cluster was last drawn
int s_x, s_y, s_w, s_h;
h9vote::Vote s_vote; // his side's vote, once a second while one stands
float s_flVoteShown = -1.0f;
h9stsum::Summary s_sum; // how the last match went, while it shows
h9sthud::Shield s_shield; // his combat shield, for the weapon bar
h9force::State s_force; // his FORCE WAVE, while he commands
h9force::Box s_forceBox;
float s_flForceShown = -1.0f;
float s_clusterEnd;      // the objective cluster's lower edge
int s_voteBottom;

// the scoreboard or the full map covers the screen
bool Board()
{
	return (gViewPort && gViewPort->IsScoreBoardVisible()) || H9FullMap_IsUp();
}
bool Since(float at)
{
	return at >= 0.0f && gHUD.m_flTime >= at && gHUD.m_flTime - at < 0.25f;
}
void DrawVote(float y)
{
	if (!H9StHud_On() || !s_vote.Shown(gHUD.m_flTime) || Board())
		return;
	s_voteBottom = (int)h9vote::Painter(H9CmdUi_Frame()).Draw(s_vote, gHUD.m_flTime, y);
	s_flVoteShown = gHUD.m_flTime;
}

const h9note::Status* FreshStatus()
{
	const h9note::Status& s = H9StNote_Status();
	return s.Shown(gHUD.m_flTime) ? &s : nullptr;
}

const char* WeaponName(int type)
{
	const s_weapon_info* tube = type == TSW_MECHROCKET ? get_weapon_info(TSW_MECHROCKET) : nullptr;
	if (tube && tube->iClip == 1 && tube->iSalvo == 1) // Strategy's light launcher: the server told this game its numbers (ts_mechrocket.cpp)
		return "Light Rocket";
	if (type == TSW_MECHROCKET && EV_ShooterIsMech(gEngfuncs.GetLocalPlayer()->index))
		return "Mech Rocket";
	if (const char* own = H9FieldGear_Name(type))
		return own;
	const char* held = MSSlots_HeldName(type);
	return held ? held : (type == TSW_MELEE ? "Kung fu" : get_weapon_info((tsweapon_t)type)->pszName);
}

// a weapon's sprite scaled into a box, added in a colour as TS draws it
void Picture(void* ctx, int type, float cx, float cy, float w, float h, cmdui::Rgb c, int a)
{
	const HSPRITE* icons = (const HSPRITE*)ctx;
	if (type < 0 || type >= TSW_COUNT || !icons[type])
		return;
	struct model_s* spr = (struct model_s*)gEngfuncs.GetSpritePointer(icons[type]);
	triangleapi_s* tri = gEngfuncs.pTriAPI;
	if (!spr)
		return;
	const float k = a / 255.0f / 255.0f;
	H9CmdUi_Break();
	static const float uv[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
	const float v[4][2] = {{cx - w / 2, cy + h / 2}, {cx - w / 2, cy - h / 2}, {cx + w / 2, cy - h / 2}, {cx + w / 2, cy + h / 2}};
	if (0 == tri->SpriteTexture(spr, 0)) // after the break: it binds
		return;
	tri->CullFace(TRI_NONE);
	tri->RenderMode(kRenderTransAdd);
	tri->Begin(TRI_QUADS);
	tri->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
	for (int i = 0; i < 4; i++)
	{
		tri->TexCoord2f(uv[i][0], uv[i][1]);
		tri->Vertex3f(v[i][0], v[i][1], 0);
	}
	tri->End();
	tri->RenderMode(kRenderNormal);
	tri->CullFace(TRI_FRONT);
}
} // namespace

bool H9StHud_On()
{
	return (H9CmdUi_On() && H9Strategy_Active()) || H9MatchUi_On();
}

bool H9StHud_Story()
{
	return h9customvgui::NewLook() && !H9MatchUi_On() && H9PanelV2_Arp();
}

bool H9StHud_Parts()
{
	return H9StHud_On() || H9StHud_Story();
}

// The clusters' painter: on a story map in the player's colour and size of its windows
static cmdui::Ui& HudFrame()
{
	return H9StHud_Story() ? H9PanelV2_ArpFrame() : H9CmdUi_Frame();
}

bool H9StHud_StoryEdges(int& left, int& right, int& top)
{
	if (!H9StHud_Story())
		return false;
	cmdui::Ui& ui = HudFrame();
	left = (int)ui.S(28 + 430);
	right = (int)ui.S(28 + 400);
	top = ScreenHeight - (int)ui.S(28 + 104);
	return true;
}

bool H9StHud_ChatFloor(int& left, int& top)
{
	if (!H9StHud_Parts())
		return false;
	const float vitals = HudFrame().S(28 + 104);
	left = (int)HudFrame().S(28);
	top = ScreenHeight - (int)fmaxf(vitals, H9MatchUi_On() ? H9RaceHud_MapTall() : 0.0f);
	if (H9StHud_Story())
		top = V_min(top - 12, MSEventLog_Top());
	return true;
}

void H9StHud_OverVitals(int& x, int& y, int& w, int h)
{
	int left, right, top;
	if (!H9StHud_StoryEdges(left, right, top))
		return;
	x = (int)HudFrame().S(28);
	y = top - 4 - h;
	w = left - x;
}

bool H9StHud_UnderBoard()
{
	return H9StHud_On() && Board();
}

void H9StHud_MapName(char* out, size_t cap)
{
	const char* level = gEngfuncs.pfnGetLevelName();
	const char* base = level ? strrchr(level, '/') : nullptr;
	base = base ? base + 1 : (level ? level : "");
	snprintf(out, cap, "%s", 0 == strncmp(base, "h9_st_", 6) ? base + 6 : base);
	if (char* dot = strrchr(out, '.'))
		*dot = 0;
}

void H9StHud_Vitals(int health, int armour, int stance, int freeSlots, int cash)
{
	if (Board()) // the scoreboard covers the screen
		return;
	const h9st::Model& m = H9Strategy_Model();
	const h9note::Status* s = FreshStatus();
	h9sthud::Vitals v;
	char team[64];
	v.hp = health;
	v.armour = armour;
	v.stance = stance;
	v.side = s ? s->side : m.side;
	v.tag = h9st::SideTag(m, v.side);
	v.cls = s && s->ext ? s->cls : 0;
	char seat[64];
	if (H9Veh_SeatTitle(seat, sizeof(seat)))
	{
		for (char* c = seat; *c; c++)
			if (*c >= 'a' && *c <= 'z')
				*c -= 32;
		v.seat = seat;
	}
	v.haveCredits = v.side >= 1 && v.side <= H9Strategy_Model().sides;
	v.credits = s ? s->pool : cash;
	v.haveIncome = s && s->ext;
	v.income = s ? s->income : 0;
	v.slots = freeSlots < 255 ? freeSlots : -1;
	const bool story = H9StHud_Story();
	if (story || H9MatchUi_On()) // what TS's boxes say: his team, and his own cash where it has any
	{
		const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
		const char* name = gHUD.m_iTeamplay != 0 && me && me->index >= 1 && me->index <= MAX_PLAYERS_HUD ? g_PlayerExtraInfo[me->index].teamname : "";
		size_t n = 0;
		for (; name[n] && n + 1 < sizeof(team); n++)
			team[n] = name[n] >= 'a' && name[n] <= 'z' ? name[n] - 32 : name[n];
		team[n] = 0;
		v.team = team;
		v.side = gHUD.m_iTeamplay != 0 && !story ? H9MatchUi_Side() : 0;
		v.tag = "";
		v.cls = 0;
		v.haveCredits = gHUD.m_iTeamplay > 1 || g_iTSUseCash != 0;
		v.creditsName = "CREDITS";
		v.creditsLow = 1000;
		v.credits = cash;
		v.haveIncome = false;
	}
	h9sthud::HudPainter(HudFrame()).DrawVitals(v);
}

void H9StHud_Weapon(int type, int clip, int reserve, const char* mode, const char* ammo, int equipped, int active, float melee)
{
	if (Board() || H9Veh_InSeat()) // the vehicle's cluster stands there (h9_vehicle_view.cpp)
		return;
	const s_weapon_info* wi = get_weapon_info((tsweapon_t)type);
	h9sthud::Weapon w;
	w.name = WeaponName(type);
	w.gun = type != TSW_MELEE && wi->iCaliber != 0;
	w.clip = clip;
	w.reserve = reserve;
	w.clipMax = wi->iClip;
	w.mode = mode;
	w.ammo = ammo;
	w.count = !w.gun && type != TSW_MELEE && wi->iStackable != 0 ? clip : -1;
	w.melee = melee;
	w.attached = equipped;
	w.active = active;
	const h9note::Live* ghost = H9StNote_Live(2);
	if (ghost)
	{
		w.placing = ghost->text;
		w.placeOk = (ghost->flags & h9note::F_GOOD) != 0;
	}
	h9sthud::HudPainter(HudFrame()).DrawWeapon(w);
}

static const h9sthud::Bar& Cells(const H9StBarCell (*cells)[H9ST_BAR_ROWS], const int* counts, int selCol, int selRow, int heldType)
{
	static h9sthud::Bar b;
	b = h9sthud::Bar();
	for (int c = 0; c < h9sthud::Bar::COLS; c++)
	{
		b.n[c] = counts[c];
		for (int r = 0; r < counts[c]; r++)
		{
			const H9StBarCell& in = cells[c][r];
			if (in.type == H9ST_BAR_SHIELD)
			{
				b.cell[c][r] = h9sthud::Bar::Cell();
				h9sthud::ShieldCell(s_shield, in.type, b.cell[c][r]);
				continue;
			}
			const s_weapon_info* wi = get_weapon_info((tsweapon_t)in.type);
			h9sthud::Bar::Cell& o = b.cell[c][r];
			o.type = in.type;
			o.name = WeaponName(in.type);
			o.gun = in.type != TSW_MELEE && wi->iCaliber != 0;
			o.stack = !o.gun && in.type != TSW_MELEE && wi->iStackable != 0;
			o.clip = in.clip;
			o.reserve = in.reserve;
			o.full = o.stack ? wi->iPellets : wi->iClip;
			o.held = in.type == heldType;
		}
	}
	b.selCol = selCol;
	b.selRow = selRow;
	return b;
}

void H9StHud_Bar(const H9StBarCell (*cells)[H9ST_BAR_ROWS], const int* counts, int selCol, int selRow, int heldType, const HSPRITE* icons)
{
	cmdui::Ui& ui = HudFrame();
	h9sthud::Bar b = Cells(cells, counts, selCol, selRow, heldType);
	if (H9StHud_Story())
	{
		if (MSSlots_On())
			b.title = h9sthud::Bar::Slots();
		if (MSAbilityHud_Shown() != 0 || MSImplantHud_Shown()) // their meters stand on the lowest row of the middle
			b.lift = 44.0f;
	}
	h9sthud::HudPainter(ui).DrawBar(b, Picture, (void*)icons);
}

bool H9StHud_KillPicture(const char* weapon, float cx, float cy, float w, float h, unsigned char r, unsigned char g, unsigned char b, int a)
{
	const HSPRITE* icons = gHUD.m_TSWeaponBar.Icons();
	const int type = H9FieldGear_ByKill(weapon);
	if (type < 0 || !icons[type])
		return false;
	if (a > 0)
		Picture((void*)icons, type, cx, cy, w, h, cmdui::Rgb{r, g, b}, a);
	return true;
}

void H9StHud_Carried(const H9StBarCell (*cells)[H9ST_BAR_ROWS], const int* counts, int heldType, const HSPRITE* icons, int level)
{
	if (Board() || H9Veh_InSeat()) // as the weapon's cluster under it (H9StHud_Weapon)
		return;
	h9sthud::HudPainter(HudFrame()).DrawCarried(Cells(cells, counts, -1, -1, heldType), Picture, (void*)icons, level);
}

void H9StHud_Objective()
{
	if (!Board() && H9StHud_SummaryUp())
	{
		int x, y, w, h;
		h9stsum::Painter(H9CmdUi_Frame()).Draw(s_sum, H9Strategy_Model(), gHUD.m_flTime, H9Vgui_MatchBar(x, y, w, h) ? (float)(y + h) : 0.0f);
	}
	if (Board()) // it says the sides, their zones and the map itself
		return;
	const h9note::Status* s = FreshStatus();
	// before the match runs, and for one who has no side, the match bar says it all
	if (!H9StHud_On() || !s || !s->ext || s->clock <= 0)
	{
		DrawVote(H9CmdUi_Frame().S(12));
		return;
	}
	h9note::Status shown = *s;
	if (s_vote.Shown(gHUD.m_flTime))
		shown.vote = shown.mutiny = 0; // the vote has its own strip under these
	const h9st::Model& m = H9Strategy_Model();
	char name[64];
	H9StHud_MapName(name, sizeof(name));
	static cvar_t* wave = nullptr;
	if (!wave)
		wave = gEngfuncs.pfnGetCvarPointer("cl_h9_show_reinforce");
	cmdui::Ui& ui = H9CmdUi_Frame();
	h9sthud::HudPainter::More more;
	more.sides = H9StNote_Sides().have ? &H9StNote_Sides() : nullptr;
	more.zone = H9StNote_LiveShown(h9note::LIVE_ZONE);
	if (more.zone && !H9Commander_IsUp() && H9StGoal_Get().kind == h9goal::G_DESTROY && strstr(more.zone->text, "DESTROY"))
		more.zone = nullptr; // his goal's strip names the building and how far it is
	if (Since(s_flForceShown) && s_forceBox.w > 0)
		more.freeHalf = s_forceBox.x - ScreenWidth / 2 - ui.S(8), more.freeFrom = s_forceBox.y + s_forceBox.h + ui.S(8);
	// a living soldier needs no wave's clock (cl_h9_st_simple); the respawn screen has its own
	const bool clock = (!wave || wave->value != 0.0f) && !H9Respawn_IsUp() && !H9StGoal_Simple();
	const h9goal::Goal& goal = H9StGoal_Get();
	// laid out twenty times a second, and at once when what is in it changes; drawn as it was in the frames between
	static H9CmdUiKeep keep;
	const unsigned key = (more.zone ? 1u : 0u) | (clock ? 2u : 0u) | (H9Commander_IsUp() ? 4u : 0u) | (H9Respawn_IsUp() ? 8u : 0u) | (H9Respawn_OwnsWatch() ? 16u : 0u) |
		(shown.vote > 0 ? 32u : 0u) | (shown.mutiny > 0 ? 64u : 0u) | (unsigned)goal.kind << 8 | (unsigned)(goal.ent & 0xFFF) << 16;
	if (H9CmdUi_KeepDraw(keep, key, 0.05f))
	{
		s_flShown = gHUD.m_flTime;
		DrawVote((float)s_h);
		return;
	}
	float bottom = h9sthud::HudPainter(ui).DrawObjective(m, &shown, name, clock, gHUD.m_flTime, 18, true, &s_clusterEnd, &more);
	// in the ring of the goal's own zone the zone's bar says what happens there: one line, not two
	// "you come back by yourself": his respawn screen says it larger, and back alive (a second before the next goal comes) it is no longer true
	bool told = H9StGoal_Get().kind == h9goal::G_SPAWN && (H9Respawn_IsUp() || !H9Respawn_OwnsWatch());
	float at[3];
	const float far = H9StGoal_Dist(at);
	if (more.zone && far >= 0.0f && (H9StGoal_Get().flags & h9goal::F_ATZONE) != 0)
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
			told = told || (m.zones[i].have && fabsf(m.zones[i].x - at[0]) < 64.0f && fabsf(m.zones[i].y - at[1]) < 64.0f && far < m.zones[i].radius);
	if (!H9Commander_IsUp() && !told) // his view has what he does along its bottom
		bottom = h9goal::Painter(ui).Strip(H9StGoal_Get(), bottom, H9StGoal_Dist(nullptr), gHUD.m_flTime);
	H9CmdUi_KeepEnd(keep);
	s_w = (int)(m.sides > 2 && more.width > ui.S(700) ? more.width : ui.S(700));
	s_x = (ScreenWidth - s_w) / 2;
	s_y = 0;
	s_h = (int)bottom;
	s_flShown = gHUD.m_flTime;
	DrawVote(bottom);
}

// Asked before the frame is drawn: what was drawn last (H9StHud_ObjectiveShown) is a frame late as the vote or the match begins.
bool H9StHud_OwnsBar()
{
	if (!H9StHud_On() || Board())
		return false;
	if (H9StHud_SummaryUp())
		return true; // it says who won and how long is left, larger
	const h9note::Status* s = FreshStatus();
	return s_vote.Shown(gHUD.m_flTime) || (s && s->ext && s->clock > 0);
}

bool H9StHud_ObjectiveShown()
{
	const float since = gHUD.m_flTime - s_flShown;
	return s_flShown >= 0.0f && since >= 0.0f && since < 0.25f && H9StHud_On();
}

int H9StHud_ObjectiveBottom()
{
	int own = H9StHud_ObjectiveShown() ? s_h : 0, x, y, w, h;
	if (H9Vgui_MatchBar(x, y, w, h)) // a match mode's bar stands there
		own = y + h;
	return Since(s_flVoteShown) && s_voteBottom > own ? s_voteBottom : own;
}

bool H9StHud_ObjectiveRect(int& x, int& y, int& w, int& h)
{
	if (!H9StHud_ObjectiveShown())
		return H9Vgui_MatchBar(x, y, w, h);
	x = s_x, y = s_y, w = s_w, h = s_h;
	return true;
}

bool H9StHud_VoteMsg(const void* buf, int size)
{
	if (!h9vote::Parse(buf, size, s_vote))
		return false;
	s_vote.at = gHUD.m_flTime;
	return true;
}

bool H9StHud_SummaryMsg(const void* buf, int size)
{
	const bool was = H9StHud_SummaryUp();
	if (!h9stsum::Parse(buf, size, gHUD.m_flTime, s_sum))
		return false;
	if (!was && H9StHud_SummaryUp())
		H9StTab_Close(); // a Strategy window left open stood over it for as long as it stays
	return true;
}
bool H9StHud_SummaryUp()
{
	return H9StHud_On() && s_sum.Shown(gHUD.m_flTime);
}
void H9StHud_SummaryGone()
{
	s_sum = h9stsum::Summary();
}

bool H9StHud_ShieldMsg(const void* buf, int size)
{
	return h9sthud::ParseShield(buf, size, s_shield);
}
bool H9StHud_ShieldHave()
{
	return s_shield.have && H9StHud_On();
}
void H9StHud_ShieldGone()
{
	s_shield = h9sthud::Shield();
}

bool H9StHud_ForceMsg(const void* buf, int size)
{
	if (!h9force::Parse(buf, size, s_force))
		return false;
	s_force.at = gHUD.m_flTime;
	return true;
}

void H9StHud_ForceDraw(int mx, int my)
{
	if (!H9StHud_ObjectiveShown() || !s_force.have)
		return;
	cmdui::Ui& ui = H9CmdUi_Frame();
	s_forceBox = h9force::Draw(ui, s_force, ScreenWidth / 2 + ui.S(178), s_clusterEnd, s_forceBox.Has(mx, my), gHUD.m_flTime);
	s_flForceShown = gHUD.m_flTime;
}

// The first press arms it, the second within CONFIRM_SECS sends it. A refused one says why on its own face.
bool H9StHud_ForceKey()
{
	if (!Since(s_flForceShown))
		return false;
	const float now = gHUD.m_flTime;
	if (!s_force.ready)
	{
		PlaySound("common/wpn_denyselect.wav", 0.5f);
		return true;
	}
	if (s_force.Armed(now))
	{
		s_force.armed = -1000;
		gEngfuncs.pfnServerCmd(".forcewave\n");
	}
	else
		s_force.armed = now;
	PlaySound("common/wpn_select.wav", 0.6f);
	return true;
}

bool H9StHud_ForceClick(int mx, int my)
{
	return s_forceBox.Has(mx, my) && H9StHud_ForceKey();
}

bool H9StHud_VoteKey(bool down, int keynum)
{
	if (keynum < K_F1 || keynum > K_F4 || !Since(s_flVoteShown))
		return false;
	h9vote::Option o[h9vote::KEYS];
	const int n = h9vote::Options(s_vote, o), i = keynum - K_F1;
	if (i >= n)
		return false;
	if (down)
	{
		char cmd[40];
		snprintf(cmd, sizeof(cmd), "%s\n", o[i].cmd);
		gEngfuncs.pfnServerCmd(cmd);
		PlaySound("common/wpn_select.wav", 0.6f);
	}
	return true;
}
// ---- end H9 Strategy HUD clusters --------------------------------------------------------------------------------------------------------------
