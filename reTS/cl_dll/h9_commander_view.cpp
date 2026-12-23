// ---- H9 Strategy: the commander's top-down view, the engine's side ---------------------------------------------------------------------
// h9_commander_view.h is the outline, h9_commander_calc.h the feed and the arithmetic, h9_commander_draw.h the drawing. This file reads
// H9StCmd, holds the camera (moved in V_CalcRefdef by the keys, the edges and the wheel; its middle's height follows the ground under it),
// finds the ground under the cursor with the engine's trace (the FOV measured from the engine's own projection, so the pick is what is
// drawn), sends the server the camera's middle, the point under the cursor and the commands of the clicks and keys, and draws the view's
// HUD with pfnFillRGBABlend. The server checks every command (st_command.amxx, st_build.amxx).

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "event_api.h"
#include "pm_defs.h"
#include "ref_params.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_theme.h"
#include "h9_vgui.h" // H9Vgui_MenuWindow: a click on the server's menu panel is the panel's
#include "h9_strategy_hud.h"
#include "h9_commander_view.h"
#include "h9_commander_draw.h"
#include "h9_stfx.h"      // the Orbital Lance: its state for the LANCE button, its ring under the cursor, the strikes on the minimap
#include "player_info.h"   // g_PlayerInfoList: the picked bots' names
#include "h9_cmdui_engine.h"
#include "h9_sthud.h"      // the FORCE WAVE button
#include "h9_cmdhud_v2.h"  // the same HUD in the UI v2 look (cl_h9_st_ui 1)
#include "h9_stfx_draw.h" // and the minimap's mark menu

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
bool CL_IsDead();

namespace
{
using namespace h9cmd;

const float CAM_SEND_MOVE = 256.0f; // the camera's middle is sent when it has moved this far
const float CAM_SEND_EVERY = 1.0f;  // or this long after the last
const float AIM_SEND_MOVE = 12.0f;  // the point under the cursor when it moved this far
const float AIM_SEND_GAP = 0.08f;   // and at most this often
const float PICK_RADIUS = 450.0f;   // a click selects the building within this (at the default distance; more when zoomed out)
const float HURT_TIME = 0.6f;       // seconds the red edge shows after his body is hurt

Model s_m;
Units s_units;       // the side's AI (st_units.amxx's H9StUnits)
bool s_bDrag;        // the left button went down on the map with nothing in hand: a click, or a box if it moves
int s_iDragX, s_iDragY;
Camera s_cam;
Box s_box;
bool s_bBox;
bool s_bInited;
bool s_bUp;          // the view as this client has it now (the server's word, less a local drop)
int s_iEntered;      // s_m.entered as last seen: a new entry starts the camera at the truck
bool s_bGround;      // the middle's height has been taken from the ground
int s_iTool = TOOL_NONE, s_iMarkKind;
int s_iSel = -1;
bool s_bFwd, s_bBack, s_bLeft, s_bRight, s_bShift, s_bCtrl;
int s_iPrevButtons;
bool s_bMiniDrag;
float s_tx = 1.0f, s_ty = 0.75f; // the FOV's tangents as the engine draws them
V3 s_eye;
bool s_bPick;    // the ground under the cursor was found this frame
V3 s_pick;
V3 s_camSent;
float s_flCamSentAt = -100.0f;
V3 s_aimSent;
float s_flAimSentAt = -100.0f;
int s_iLastHealth;
bool s_bHurtTold = false; // the truck he commands from was hit (H9Commander_Hurt): the red edge at the next frame
float s_flHurtUntil;
struct cl_entity_s* s_pHiddenFrom; // the view model whose model we took away, and the model
struct model_s* s_pHiddenModel;
char s_level[64];
h9fx::MarkMenu s_menu; // the minimap's right click: mark, strike, ping or move the camera there
float s_flHelloAt = -100.0f; // when st_cmd_hello was last sent (the server lets a game into the view only once it has said it has one)
const float HELLO_EVERY = 30.0f;

cvar_t* s_cvPitch; // cl_h9_st_cam_pitch: 90 straight down, 35 to 89 angled (60)
cvar_t* s_cvDist;  // cl_h9_st_cam_dist: the distance the view starts at (5000)
cvar_t* s_cvEdge;  // cl_h9_st_cam_edge: 1 the screen's edges pan, 0 not
cvar_t* s_cvSpeed; // cl_h9_st_cam_speed: the pan's speed, times (1)

float Value(cvar_t* c, float dflt) { return c ? c->value : dflt; }

void Send(const char* fmt, ...)
{
	char cmd[128];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(cmd, sizeof(cmd), fmt, ap);
	va_end(ap);
	gEngfuncs.pfnServerCmd(cmd);
}

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

bool EnsureBox()
{
	cl_entity_t* world = gEngfuncs.GetEntityByIndex(0);
	if (!world || !world->model)
		return s_bBox;
	for (int k = 0; k < 3; k++)
	{
		s_box.mins[k] = world->model->mins[k];
		s_box.maxs[k] = world->model->maxs[k];
	}
	s_bBox = s_box.maxs[0] > s_box.mins[0] && s_box.maxs[1] > s_box.mins[1] && s_box.maxs[2] > s_box.mins[2];
	return s_bBox;
}

// The world's surface along a line, the point hit; false for none.
bool TraceWorld(V3 from, V3 to, V3& at)
{
	pmtrace_t tr;
	memset(&tr, 0, sizeof(tr));
	float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
	gEngfuncs.pEventAPI->EV_PopPMStates();
	if (tr.fraction >= 1.0f || 0 != tr.allsolid)
		return false;
	at = V3{tr.endpos[0], tr.endpos[1], tr.endpos[2]};
	return true;
}

void GiveViewModelBack()
{
	if (s_pHiddenFrom && s_pHiddenModel && !s_pHiddenFrom->model)
		s_pHiddenFrom->model = s_pHiddenModel;
	s_pHiddenFrom = nullptr;
	s_pHiddenModel = nullptr;
}

// The view comes up (the camera at the truck) or goes.
void SetUp(bool up)
{
	if (up == s_bUp)
		return;
	s_bUp = up;
	s_iTool = TOOL_NONE;
	s_iSel = -1;
	s_menu.open = false;
	H9StFx_Preview(false, 0, 0, 0, 0);
	s_bFwd = s_bBack = s_bLeft = s_bRight = s_bMiniDrag = s_bDrag = false;
	H9Strategy_SetTopDown(up);
	if (up)
	{
		s_cam.x = s_m.truck[0];
		s_cam.y = s_m.truck[1];
		s_cam.z = s_m.truck[2];
		s_cam.dist = Dist(Value(s_cvDist, DIST_DEFAULT));
		s_cam.pitch = Pitch(Value(s_cvPitch, PITCH_DEFAULT));
		s_cam.yaw = SideYaw(s_m.side, s_m.truck[0], s_m.truck[1]);
		s_bGround = false;
		s_flCamSentAt = s_flAimSentAt = -100.0f;
		s_iLastHealth = gHUD.m_Health.m_iHealth;
		s_flHurtUntil = 0;
	}
	else
		GiveViewModelBack();
	UpdateCursor();
}

// The level: a new map ends the view here (the server ends it as well).
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	s_flHelloAt = -100.0f;
	Clear(s_m);
	Clear(s_units);
	s_iEntered = 0;
	s_bBox = false;
	SetUp(false);
}

// Whether the view may stay up here: a Strategy map, alive, playing (not a spectator), not the intermission.
bool MayStay()
{
	return h9st::StrategyMap(s_level) && !CL_IsDead() && 0 == g_iUser1 && !gHUD.m_iIntermission;
}

int MsgCmd(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	Apply(s_m, pbuf, iSize);
	if (s_m.up && s_m.entered != s_iEntered)
	{
		s_iEntered = s_m.entered;
		SetUp(false); // a new entry: the camera starts at the truck again
	}
	SetUp(s_m.up && MayStay());
	return 1;
}

int MsgUnits(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	ApplyUnits(s_units, pbuf, iSize);
	return 1;
}

// The ground under the screen's pixel, by the engine's trace (the level of the camera's middle when it finds none).
bool PickAt(float mx, float my, V3& at)
{
	if (!s_bBox)
		return false;
	const V3 eye = Eye(s_cam), d = ScreenRay(s_cam, s_tx, s_ty, ScreenWidth, ScreenHeight, mx, my);
	V3 start;
	if (TraceStart(eye, d, s_box, start) && TraceWorld(start, TraceEnd(start, d, 131072.0f), at))
		return true;
	return RayToZ(eye, d, s_cam.z, at);
}

const h9st::Model& Radar() { return H9Strategy_Model(); }

void PressButton(int b)
{
	const bool canBuild = (s_m.flags & VIEW_BUILD) != 0;
	switch (b)
	{
	case BTN_BUILD:
		if (canBuild)
			Send("st_build");
		break;
	case BTN_RESEARCH:
		if (canBuild)
			Send("st_research");
		break;
	case BTN_RAZE:
		if (canBuild)
			s_iTool = s_iTool == TOOL_RAZE ? TOOL_NONE : TOOL_RAZE;
		break;
	case BTN_CLEAR:
		Send("st_cmd_unmark all");
		break;
	case BTN_LANCE:
		if (s_iTool == TOOL_LANCE)
			s_iTool = TOOL_NONE;
		else if (h9fx::Ready(H9StFx_Get().st, gEngfuncs.GetClientTime()))
			s_iTool = TOOL_LANCE;
		else
			PlaySound("common/wpn_denyselect.wav", 0.6f);
		break;
	case BTN_LEAVE:
		Send("st_command_view");
		break;
	default:
	{
		const int kind = ButtonMark(b);
		if (!kind)
			break;
		if (s_iTool == TOOL_MARK && s_iMarkKind == kind)
			s_iTool = TOOL_NONE;
		else
		{
			s_iTool = TOOL_MARK;
			s_iMarkKind = kind;
		}
		break;
	}
	}
}

int ActiveButton()
{
	if (s_iTool == TOOL_RAZE)
		return BTN_RAZE;
	if (s_iTool == TOOL_LANCE)
		return BTN_LANCE;
	if (s_iTool != TOOL_MARK)
		return -1;
	switch (s_iMarkKind)
	{
	case h9st::MARK_ATTACK:
		return BTN_ATTACK;
	case h9st::MARK_DEFEND:
		return BTN_DEFEND;
	case h9st::MARK_RALLY:
		return BTN_RALLY;
	default:
		return BTN_MOVE;
	}
}

void SendAim(float now, bool force)
{
	if (!s_bPick)
		return;
	const V3 d = Sub(s_pick, s_aimSent);
	if (!force && (now - s_flAimSentAt < AIM_SEND_GAP || Dot(d, d) < AIM_SEND_MOVE * AIM_SEND_MOVE))
		return;
	s_aimSent = s_pick;
	s_flAimSentAt = now;
	Send("st_cmd_aim %d %d %d %d", Unit(s_pick.x), Unit(s_pick.y), Unit(s_pick.z), RoundI(s_cam.yaw));
}

void SendCam(float now)
{
	const V3 d = Sub(V3{s_cam.x, s_cam.y, s_cam.z}, s_camSent);
	if (now - s_flCamSentAt < CAM_SEND_EVERY && Dot(d, d) < CAM_SEND_MOVE * CAM_SEND_MOVE)
		return;
	s_camSent = V3{s_cam.x, s_cam.y, s_cam.z};
	s_flCamSentAt = now;
	Send("st_cmd_cam %d %d %d", Unit(s_cam.x), Unit(s_cam.y), Unit(s_cam.z));
}

// The HUD's canvas: pfnFillRGBABlend, the purples moved to the player's colour (h9_theme.h); no icons in the view's own HUD.
struct EngineCanvas : h9st::Canvas
{
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		h9theme::TintHeld(r, g, b);
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		else if (r + g + b > 120)
			FillRGBA(x, y, w, h, r, g, b, a);
	}
	void Icon(int, int, int, int, int, int, int, int) override {}
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
};
EngineCanvas s_Canvas;

// The FOV as the engine projects it this frame: where it puts a point one unit ahead and one to the right, and one up.
void MeasureFov()
{
	V3 f, r, u;
	Basis(s_cam.pitch, s_cam.yaw, f, r, u);
	const V3 eye = Eye(s_cam);
	float pr[3] = {eye.x + (f.x + r.x) * 64, eye.y + (f.y + r.y) * 64, eye.z + (f.z + r.z) * 64};
	float pu[3] = {eye.x + (f.x + u.x) * 64, eye.y + (f.y + u.y) * 64, eye.z + (f.z + u.z) * 64};
	float sr[3], su[3];
	float tx, ty;
	if (0 == gEngfuncs.pTriAPI->WorldToScreen(pr, sr) && 0 == gEngfuncs.pTriAPI->WorldToScreen(pu, su) && TangentsFromScreen(sr[0], su[1], tx, ty))
	{
		s_tx = tx;
		s_ty = ty;
		return;
	}
	FovTangents(gHUD.m_iFOV > 0 ? (float)gHUD.m_iFOV : 90.0f, ScreenWidth, ScreenHeight, s_tx, s_ty);
}

class CHudH9Commander : public CHudBase
{
public:
	// Strategy's look (h9_cmdhud_v2.h): the same things in the same places on the ground, the HUD round them
	void DrawV2(Painter& pt, const h9st::Model& radar, const h9fx::Fx& fx, int mx, int my, bool onHud, float now)
	{
		const int W = ScreenWidth, H = ScreenHeight;
		cmdui::Ui& ui = H9CmdUi_Frame();
		h9cmd::v2::Painter p(ui);
		const h9cmd::v2::Place at = h9cmd::v2::Lay(ui);
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		if (s_m.ghost.kind)
		{
			float q[4][2], scr[4][2];
			Corners(s_m.ghost.x, s_m.ghost.y, s_m.ghost.yaw, s_m.ghost.hx, s_m.ghost.hy, q);
			bool all = true;
			for (int i = 0; i < 4; i++)
				all = Project(s_cam, s_tx, s_ty, W, H, V3{q[i][0], q[i][1], s_m.ghost.z + 2}, scr[i][0], scr[i][1]) && all;
			if (all)
				p.Ghost(scr, s_m.ghost);
		}
		static h9cmd::v2::Card card;
		card = h9cmd::v2::Card();
		card.group = s_units.group;
		for (int i = 0; i < s_units.n; i++)
		{
			const AiUnit& u = s_units.units[i];
			cl_entity_t* e = u.ent > 0 ? gEngfuncs.GetEntityByIndex(u.ent) : nullptr;
			V3 place = {u.x, u.y, s_cam.z};
			if (e && local && e->curstate.messagenum == local->curstate.messagenum)
				place = V3{e->origin[0], e->origin[1], e->origin[2]}; // where the engine has it, when it sends it
			float sx, sy;
			if (Project(s_cam, s_tx, s_ty, W, H, place, sx, sy) && sx > -32 && sy > -32 && sx < W + 32 && sy < H + 32)
				p.Unit(u, sx, sy);
			if (!u.selected)
				continue;
			card.units++;
			card.bots += u.kind == AI_BOT ? 1 : 0;
			if (card.shown < 8)
			{
				h9cmd::v2::UnitCard& c = card.unit[card.shown++];
				const char* name = nullptr;
				if (u.kind == AI_BOT && u.ent >= 1 && u.ent <= MAX_PLAYERS_HUD)
				{
					gEngfuncs.pfnGetPlayerInfo(u.ent, &g_PlayerInfoList[u.ent]);
					name = g_PlayerInfoList[u.ent].name;
				}
				snprintf(c.name, sizeof(c.name), "%s", name && name[0] ? name : (u.kind == AI_BOT ? "Bot" : "Soldier"));
				c.what = h9cmd::v2::OrderWord(u.order);
			}
		}
		if (s_bDrag && (s_iPrevButtons & 1) && IsDrag(s_iDragX, s_iDragY, mx, my))
			p.SelBox(s_iDragX, s_iDragY, mx, my);
		if (s_iSel >= radar.nBuildings)
			s_iSel = -1;
		if (s_iSel >= 0)
		{
			const h9st::Building& b = radar.buildings[s_iSel];
			V3 place = {b.x, b.y, s_cam.z}, g;
			if (s_bBox && TraceWorld(V3{b.x, b.y, s_box.maxs[2] - 8}, V3{b.x, b.y, s_box.mins[2]}, g))
				place = g;
			float sx, sy;
			if (Project(s_cam, s_tx, s_ty, W, H, place, sx, sy))
				p.Selected(sx, sy);
		}
		p.Top(s_m, at.l.top);
		// the minimap: the radar's own drawing in the octagon, the camera's patch of ground on it
		const h9st::View v = MiniView(radar, s_box, s_m.truck);
		float quad[4][2];
		GroundQuad(s_cam, s_tx, s_ty, W, H, s_cam.z, quad);
		p.MiniBack(at);
		pt.look.framed = true;
		Hud hud(pt, at.l);
		hud.Minimap(radar, v, quad, now);
		h9fx::DrawOnRadar(pt, fx, v, at.l.mini, now);
		hud.MinimapUnits(s_units, v);
		p.MiniFront(at);
		char lanceWord[12];
		h9fx::StateWord(fx.st, now, lanceWord, sizeof(lanceWord));
		const bool lanceReady = h9fx::Ready(fx.st, now);
		p.Buttons(at, ButtonAt(at.l, mx, my), ActiveButton(), (s_m.flags & VIEW_BUILD) != 0, lanceReady ? "" : lanceWord, lanceReady);
		const InfoRows rows = InfoFor(s_m, radar, s_units, s_iTool, s_iMarkKind, s_iSel, h9st::Rgb{242, 232, 247}, h9st::Rgb{154, 134, 168});
		p.Info(at.l.info, rows, s_m.ghost.kind || s_iTool != TOOL_NONE ? h9cmd::v2::Card() : card,
			s_m.ghost.kind ? h9cmd::v2::CARD_GHOST : (s_iTool == TOOL_MARK ? h9cmd::v2::CARD_MARK : (s_iTool == TOOL_LANCE ? h9cmd::v2::CARD_LANCE
				: (s_iTool == TOOL_RAZE ? h9cmd::v2::CARD_RAZE : (s_iSel >= 0 ? h9cmd::v2::CARD_ROWS : h9cmd::v2::CARD_IDLE)))));
		H9StHud_ForceDraw(mx, my);
		if (!onHud && !s_m.ghost.kind)
		{
			if (s_iTool == TOOL_MARK)
				p.CursorTag(mx, my, MarkName(s_iMarkKind), h9cmd::v2::Col(h9st::MarkColour(s_iMarkKind)));
			else if (s_iTool == TOOL_RAZE)
				p.CursorTag(mx, my, "RAZE", cmdui::WARN);
			else if (s_iTool == TOOL_LANCE)
				p.CursorTag(mx, my, "ORBITAL LANCE", cmdui::BAD);
		}
		if (s_menu.open)
		{
			s_menu.hover = h9fx::MenuItemAt(s_menu, mx, my);
			p.Marks(s_menu);
		}
		p.HurtEdge(s_flHurtUntil > now ? (s_flHurtUntil - now) / HURT_TIME : 0.0f);
	}

	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	void InitHUDData() override { s_level[0] = 0; }
	bool Draw(float flTime) override
	{
		CheckLevel();
		if (s_bUp && !MayStay())
			SetUp(false);
		// On a Strategy map, playing: tell the server this game has the view (again now and then until it has been in it once, in case the
		// server's plugin came later than the first word).
		if (!s_bUp && s_iEntered == 0 && MayStay())
		{
			const float t = gEngfuncs.GetClientTime();
			if (t < s_flHelloAt || t - s_flHelloAt >= HELLO_EVERY)
			{
				s_flHelloAt = t;
				Send("st_cmd_hello %d", VERSION);
			}
		}
		if (!s_bUp)
			return true;
		h9theme::Refresh();
		const float now = gEngfuncs.GetClientTime();
		const int W = ScreenWidth, H = ScreenHeight;
		MeasureFov();
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		const bool ui2 = H9CmdUi_On();
		const h9cmd::Layout l = ui2 ? h9cmd::v2::Lay(H9CmdUi_Frame()).l : Lay(W, H);
		const bool onHud = OnHud(l, mx, my);
		s_bPick = !onHud && PickAt((float)mx, (float)my, s_pick);
		SendCam(now);
		if (!onHud)
			SendAim(now, false);

		// his body hurt (out of the truck's command seat), or the truck hit while he sits in it (H9Commander_Hurt): the red edge
		const int hp = gHUD.m_Health.m_iHealth;
		if (hp < s_iLastHealth)
			s_flHurtUntil = now + HURT_TIME;
		s_iLastHealth = hp;
		if (s_bHurtTold)
		{
			s_bHurtTold = false;
			s_flHurtUntil = now + HURT_TIME;
		}

		Painter pt(s_Canvas, h9st::Look());
		Hud hud(pt, l);
		const h9st::Model& radar = Radar();
		const h9fx::Fx& fx = H9StFx_Get();
		// the Lance in hand: its ring stands on the ground under the cursor (drawn in the world's pass)
		if (s_iTool == TOOL_LANCE && !h9fx::Researched(fx.st))
			s_iTool = TOOL_NONE;
		if (s_iTool == TOOL_LANCE && s_bPick)
			H9StFx_Preview(true, s_pick.x, s_pick.y, s_pick.z, (float)(fx.st.ring > 0 ? fx.st.ring : 592));
		else
			H9StFx_Preview(false, 0, 0, 0, 0);

		if (ui2)
		{
			DrawV2(pt, radar, fx, mx, my, onHud, now);
			return true;
		}

		// the ghost's footprint where the server has it, in its verdict's colour
		if (s_m.ghost.kind)
		{
			float q[4][2], scr[4][2];
			Corners(s_m.ghost.x, s_m.ghost.y, s_m.ghost.yaw, s_m.ghost.hx, s_m.ghost.hy, q);
			bool all = true;
			for (int i = 0; i < 4; i++)
				all = Project(s_cam, s_tx, s_ty, W, H, V3{q[i][0], q[i][1], s_m.ghost.z + 2}, scr[i][0], scr[i][1]) && all;
			if (all)
				hud.Footprint(scr, s_m.ghost.why == 0);
		}
		// the side's AI units: rings round the selected ones
		for (int i = 0; i < s_units.n; i++)
		{
			const AiUnit& u = s_units.units[i];
			cl_entity_t* e = u.ent > 0 ? gEngfuncs.GetEntityByIndex(u.ent) : nullptr;
			V3 at = {u.x, u.y, s_cam.z};
			cl_entity_t* local = gEngfuncs.GetLocalPlayer();
			if (e && local && e->curstate.messagenum == local->curstate.messagenum)
				at = V3{e->origin[0], e->origin[1], e->origin[2]}; // where the engine has it, when it sends it
			float sx, sy;
			if (Project(s_cam, s_tx, s_ty, W, H, at, sx, sy) && sx > -32 && sy > -32 && sx < W + 32 && sy < H + 32)
				hud.AiDot(u, sx, sy);
		}
		if (s_bDrag && (s_iPrevButtons & 1) && IsDrag(s_iDragX, s_iDragY, mx, my))
			hud.SelBox(s_iDragX, s_iDragY, mx, my);
		// the selected building
		if (s_iSel >= radar.nBuildings)
			s_iSel = -1;
		if (s_iSel >= 0)
		{
			const h9st::Building& b = radar.buildings[s_iSel];
			V3 at = {b.x, b.y, s_cam.z};
			V3 g;
			if (s_bBox && TraceWorld(V3{b.x, b.y, s_box.maxs[2] - 8}, V3{b.x, b.y, s_box.mins[2]}, g))
				at = g;
			float sx, sy;
			if (Project(s_cam, s_tx, s_ty, W, H, at, sx, sy))
				hud.Selected(sx, sy, 22.0f * l.scale);
		}

		hud.Top(s_m, radar);
		const h9st::View v = MiniView(radar, s_box, s_m.truck);
		float quad[4][2];
		GroundQuad(s_cam, s_tx, s_ty, W, H, s_cam.z, quad);
		hud.Minimap(radar, v, quad, now);
		h9fx::DrawOnRadar(pt, fx, v, l.mini, now);
		hud.MinimapUnits(s_units, v);
		char lanceWord[12];
		h9fx::StateWord(fx.st, now, lanceWord, sizeof(lanceWord));
		const bool lanceReady = h9fx::Ready(fx.st, now);
		hud.Buttons(ButtonAt(l, mx, my), ActiveButton(), (s_m.flags & VIEW_BUILD) != 0, lanceReady ? "[L]" : lanceWord, lanceReady);
		InfoRows rows = InfoFor(s_m, radar, s_units, s_iTool, s_iMarkKind, s_iSel, pt.look.text, pt.look.det);
		hud.Info(rows.ptrs, rows.colours, rows.n);
		if (!onHud)
		{
			if (s_m.ghost.kind)
				hud.CursorTag(mx, my, s_m.ghost.why ? s_m.ghost.reason : "PLACE", s_m.ghost.why ? BAD_RED : OK_GREEN);
			else if (s_iTool == TOOL_MARK)
				hud.CursorTag(mx, my, MarkName(s_iMarkKind), h9st::MarkColour(s_iMarkKind));
			else if (s_iTool == TOOL_RAZE)
				hud.CursorTag(mx, my, "RAZE", WARN);
			else if (s_iTool == TOOL_LANCE)
				hud.CursorTag(mx, my, "ORBITAL LANCE", h9fx::RING_HOT);
		}
		if (s_menu.open)
		{
			s_menu.hover = h9fx::MenuItemAt(s_menu, mx, my);
			h9fx::DrawMenuDots(pt, s_menu, l.scale);
		}
		hud.HurtEdge(s_flHurtUntil > now ? (s_flHurtUntil - now) / HURT_TIME : 0.0f);
		return true;
	}
};
CHudH9Commander s_Hud;

} // namespace

// The command truck he commands from (its closed command seat, STRATEGY.txt 15.7) was hit (h9_vehicle_view.cpp: its hull and armour
// fell): the red edge, as for a hit on his own body.
void H9Commander_Hurt()
{
	s_bHurtTold = true;
}

bool H9Commander_IsUp()
{
	return s_bInited && s_bUp;
}

bool H9Commander_Eye(float* eye)
{
	if (!H9Commander_IsUp())
		return false;
	eye[0] = s_eye.x;
	eye[1] = s_eye.y;
	eye[2] = s_eye.z;
	return true;
}

void H9Commander_ApplyCamera(struct ref_params_s* pparams)
{
	if (!H9Commander_IsUp())
	{
		GiveViewModelBack();
		return;
	}
	const float dt = ClampF(pparams->frametime, 0.0f, 0.1f);
	EnsureBox();
	// the pan: the movement keys, else the screen's edges
	float right = (s_bRight ? 1.0f : 0.0f) - (s_bLeft ? 1.0f : 0.0f), ahead = (s_bFwd ? 1.0f : 0.0f) - (s_bBack ? 1.0f : 0.0f);
	if (right == 0.0f && ahead == 0.0f && Value(s_cvEdge, 1) != 0.0f && !s_bMiniDrag)
	{
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		EdgePan(mx, my, ScreenWidth, ScreenHeight, EDGE_PX, right, ahead);
	}
	if (right != 0.0f || ahead != 0.0f)
		Pan(s_cam, right, ahead, dt * ClampF(Value(s_cvSpeed, 1), 0.2f, 4.0f), s_bShift);
	// the middle's height follows the ground under it
	if (s_bBox)
	{
		V3 g;
		if (TraceWorld(V3{s_cam.x, s_cam.y, s_box.maxs[2] - 8}, V3{s_cam.x, s_cam.y, s_box.mins[2]}, g))
		{
			s_cam.z = FollowGround(s_cam.z, g.z, dt, s_bGround);
			s_bGround = true;
		}
		Clamp(s_cam, s_box);
	}
	s_eye = Eye(s_cam);
	pparams->vieworg[0] = s_eye.x;
	pparams->vieworg[1] = s_eye.y;
	pparams->vieworg[2] = s_eye.z;
	pparams->viewangles[0] = s_cam.pitch;
	pparams->viewangles[1] = s_cam.yaw;
	pparams->viewangles[2] = 0.0f;
	// no gun in the picture
	cl_entity_t* view = gEngfuncs.GetViewModel();
	if (view && view->model)
	{
		s_pHiddenFrom = view;
		s_pHiddenModel = view->model;
		view->model = nullptr;
	}
}

// The ground under a point of the map, from the world's top (the minimap's clicks); false for none.
static bool GroundAt(float x, float y, V3& at)
{
	return s_bBox && TraceWorld(V3{x, y, s_box.maxs[2] - 8}, V3{x, y, s_box.mins[2]}, at);
}

// A chosen item of the minimap's mark menu.
static void MenuChoose(int k)
{
	if (k < 0 || k >= s_menu.n)
		return;
	const int item = s_menu.items[k];
	if (!s_menu.enabled[k])
	{
		PlaySound("common/wpn_denyselect.wav", 0.6f);
		return;
	}
	if (item == h9fx::MM_CAMERA)
	{
		s_cam.x = s_menu.wx;
		s_cam.y = s_menu.wy;
		s_bGround = false;
	}
	else
	{
		char cmd[64];
		h9fx::MenuCommand(s_menu, item, cmd, sizeof(cmd));
		if (cmd[0])
			Send("%s", cmd);
	}
	PlaySound("common/wpn_select.wav", 0.6f);
	s_menu.open = false;
}

void H9Commander_CameraTo(float x, float y)
{
	if (!H9Commander_IsUp())
		return;
	s_cam.x = x;
	s_cam.y = y;
	s_bGround = false;
}

void H9Commander_HandleMouse(int buttons)
{
	if (!H9Commander_IsUp())
	{
		s_iPrevButtons = buttons;
		return;
	}
	const int pressed = buttons & ~s_iPrevButtons;
	s_iPrevButtons = buttons;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	int wx, wy, ww, wh;
	if (H9Vgui_MenuWindow(wx, wy, ww, wh) && mx >= wx && mx < wx + ww && my >= wy && my < wy + wh)
		return; // the server's menu panel has it
	if ((pressed & 1) && H9CmdUi_On() && H9StHud_ForceClick(mx, my))
		return;
	const h9cmd::Layout l = H9CmdUi_On() ? h9cmd::v2::Lay(H9CmdUi_Frame()).l : Lay(ScreenWidth, ScreenHeight);
	const h9st::Model& radar = Radar();
	const float now = gEngfuncs.GetClientTime();
	const int dx = mx - l.mini.cx, dy = my - l.mini.cy;
	const bool onMini = dx * dx + dy * dy <= l.mini.radius * l.mini.radius;
	if (!(buttons & 1))
		s_bMiniDrag = false;
	// the minimap's mark menu takes the clicks while it is open: an item, or anywhere else lets it go
	if (s_menu.open && (pressed & 3))
	{
		const int k = (pressed & 1) ? h9fx::MenuItemAt(s_menu, mx, my) : -1;
		if (k >= 0)
			MenuChoose(k);
		else if (!h9fx::MenuHas(s_menu, mx, my))
			s_menu.open = false;
		return;
	}
	if ((pressed & 3) && onMini && (s_iTool == TOOL_MARK || s_iTool == TOOL_LANCE || (pressed & 2)))
	{
		// a tool in hand works on the minimap too; a right click opens the mark menu there
		const h9st::View v = MiniView(radar, s_box, s_m.truck);
		float x, y;
		MiniToWorld(v, l.mini, (float)mx, (float)my, x, y);
		V3 g;
		const bool haveZ = GroundAt(x, y, g);
		const int z = haveZ ? Unit(g.z) : 0;
		if (pressed & 2)
		{
			if (s_iTool != TOOL_NONE)
			{
				s_iTool = TOOL_NONE;
				return;
			}
			const int s = l.scale, rowH = 7 * s + 5 * s;
			const int w = racehud::TextW("ORBITAL LANCE", s) + racehud::TextW("0:00", s > 1 ? s - 1 : 1) + 12 * s;
			h9fx::MenuOpen(s_menu, mx, my, x, y, haveZ ? g.z : 0.0f, haveZ, true, H9StFx_Get().st, now, true, 0, 0, ScreenWidth, ScreenHeight, w, rowH);
			PlaySound("common/wpn_moveselect.wav", 0.5f);
			return;
		}
		if (s_iTool == TOOL_LANCE)
		{
			if (haveZ)
				Send("st_lance_at %d %d %d", Unit(x), Unit(y), z);
			else
				Send("st_lance_at %d %d", Unit(x), Unit(y));
			s_iTool = TOOL_NONE;
		}
		else
		{
			if (haveZ)
				Send("st_map_mark %d %d %d %d", s_iMarkKind, Unit(x), Unit(y), z);
			else
				Send("st_map_mark %d %d %d", s_iMarkKind, Unit(x), Unit(y));
			if (!s_bShift)
				s_iTool = TOOL_NONE;
		}
		return;
	}
	if ((buttons & 1) && (s_bMiniDrag || ((pressed & 1) && onMini)))
	{
		// the minimap: the camera goes where it is clicked, and follows while the button is held
		const h9st::View v = MiniView(radar, s_box, s_m.truck);
		float x, y;
		MiniToWorld(v, l.mini, (float)mx, (float)my, x, y);
		s_cam.x = x;
		s_cam.y = y;
		s_bGround = false;
		s_bMiniDrag = true;
		return;
	}
	if (pressed & 1)
	{
		const int b = ButtonAt(l, mx, my);
		if (b >= 0)
		{
			PressButton(b);
			return;
		}
		if (OnHud(l, mx, my))
			return;
		V3 at;
		if (!PickAt((float)mx, (float)my, at))
			return;
		s_pick = at;
		s_bPick = true;
		switch (LeftClick(s_iTool, s_m.ghost.kind != 0))
		{
		case CLICK_MARK:
			Send("st_cmd_mark %d %d %d %d", s_iMarkKind, Unit(at.x), Unit(at.y), Unit(at.z));
			if (!s_bShift)
				s_iTool = TOOL_NONE;
			break;
		case CLICK_RAZE:
			Send("st_cmd_raze %d %d %d", Unit(at.x), Unit(at.y), Unit(at.z));
			s_iTool = TOOL_NONE;
			break;
		case CLICK_LANCE:
			Send("st_lance_at %d %d %d", Unit(at.x), Unit(at.y), Unit(at.z));
			s_iTool = TOOL_NONE;
			break;
		case CLICK_PLACE:
			SendAim(now, true); // where the cursor is now, then place it there
			Send("st_cmd_place");
			break;
		default:
			// a click or a box selects: wait for the button to come up
			s_bDrag = true;
			s_iDragX = mx;
			s_iDragY = my;
			break;
		}
		return;
	}
	if (s_bDrag && !(buttons & 1))
	{
		s_bDrag = false;
		const int mode = SelMode(s_bShift, s_bCtrl);
		if (IsDrag(s_iDragX, s_iDragY, mx, my))
		{
			// the floor rectangle under the box (st_units: st_sel_box)
			const float px[4] = {(float)s_iDragX, (float)mx, (float)mx, (float)s_iDragX}, py[4] = {(float)s_iDragY, (float)s_iDragY, (float)my, (float)my};
			float quad[4][2];
			bool all = true;
			for (int i = 0; i < 4 && all; i++)
			{
				V3 g;
				all = PickAt(px[i], py[i], g);
				quad[i][0] = g.x;
				quad[i][1] = g.y;
			}
			if (all)
			{
				float x0, y0, x1, y1;
				GroundRect(quad, x0, y0, x1, y1);
				Send("st_sel_box %d %d %d %d %d", Unit(x0), Unit(y0), Unit(x1), Unit(y1), mode);
			}
			return;
		}
		V3 at;
		if (!PickAt((float)s_iDragX, (float)s_iDragY, at))
			return;
		// a click: the unit there (st_sel_pick), and the building there for the info box
		Send("st_sel_pick %d %d %d %d", Unit(at.x), Unit(at.y), Unit(at.z), mode);
		s_iSel = NearestBuilding(radar, at.x, at.y, PICK_RADIUS * s_cam.dist / DIST_DEFAULT);
		return;
	}
	if (pressed & 2)
	{
		if (OnHud(l, mx, my))
			return;
		V3 at;
		const bool have = PickAt((float)mx, (float)my, at);
		const int mark = have ? NearestMark(radar, at.x, at.y, PICK_RADIUS * s_cam.dist / DIST_DEFAULT) : -1;
		switch (RightClick(s_iTool, s_m.ghost.kind != 0, have && SelectedCount(s_units) > 0, mark >= 0))
		{
		case RCLICK_ORDER:
		{
			// the selection goes there: attack the enemy building under the cursor, else attack-move with Ctrl, else move (st_order);
			// with Shift it joins the end of each unit's queue (client.dll item 300)
			const int b = NearestBuilding(radar, at.x, at.y, PICK_RADIUS * 0.5f * s_cam.dist / DIST_DEFAULT);
			const bool enemy = b >= 0 && radar.buildings[b].side != 0 && radar.buildings[b].side != s_m.side;
			const V3 to = enemy ? V3{radar.buildings[b].x, radar.buildings[b].y, at.z} : at;
			Send("st_order %s%d %d %d %d", OrderQueue(s_bShift), OrderFor(enemy, s_bCtrl), Unit(to.x), Unit(to.y), Unit(to.z));
			break;
		}
		case RCLICK_DROP_TOOL:
			s_iTool = TOOL_NONE;
			break;
		case RCLICK_CANCEL_GHOST:
			Send("st_cmd_cancel");
			break;
		case RCLICK_UNMARK:
			Send("st_cmd_unmark %d %d %d", Unit(radar.marks[mark].x), Unit(radar.marks[mark].y), Unit(radar.marks[mark].z));
			break;
		default:
			s_iSel = -1;
			break;
		}
	}
}

bool H9Commander_KeyInput(bool down, int keynum, const char* binding)
{
	if (!H9Commander_IsUp() || gEngfuncs.Con_IsVisible())
		return false;
	if (keynum == K_SHIFT)
	{
		s_bShift = down;
		return false; // the game sees it as well
	}
	if (keynum == K_CTRL)
	{
		s_bCtrl = down;
		return false;
	}
	// the pan: the movement keys as the player has bound them, and the arrows. A key let go goes on to the game as well, so nothing
	// held when the view came up stays held after it.
	bool* pan = nullptr;
	if (keynum == K_UPARROW || (binding && 0 == strcmp(binding, "+forward")))
		pan = &s_bFwd;
	else if (keynum == K_DOWNARROW || (binding && 0 == strcmp(binding, "+back")))
		pan = &s_bBack;
	else if (keynum == K_LEFTARROW || (binding && 0 == strcmp(binding, "+moveleft")))
		pan = &s_bLeft;
	else if (keynum == K_RIGHTARROW || (binding && 0 == strcmp(binding, "+moveright")))
		pan = &s_bRight;
	if (pan)
	{
		*pan = down;
		return down;
	}
	if (keynum == K_MWHEELUP || keynum == K_MWHEELDOWN)
	{
		if (down)
		{
			const int dir = keynum == K_MWHEELUP ? 1 : -1;
			if (s_bCtrl && s_m.ghost.kind)
				Send("st_cmd_turn %d", dir * 15);
			else
				Zoom(s_cam, dir);
		}
		return true;
	}
	if (keynum == K_ESCAPE)
	{
		if (!down)
			return false;
		if (s_menu.open)
			s_menu.open = false;
		else if (s_iTool != TOOL_NONE)
			s_iTool = TOOL_NONE;
		else if (s_m.ghost.kind)
			Send("st_cmd_cancel");
		else if (SelectedCount(s_units) > 0)
			Send("st_sel_clear");
		else if (s_iSel >= 0)
			s_iSel = -1;
		else
			return false; // the game's own menu
		return true;
	}
	if (binding && 0 == strcmp(binding, "+use"))
	{
		if (down)
			Send("st_command_view");
		return down;
	}
	if (!down)
		return false;
	// the groups: 1 to 9 picks one, Ctrl saves the selection as one; not while a server menu has the number keys
	if (keynum >= '1' && keynum <= '9' && !gHUD.m_Menu.m_fMenuDisplayed)
	{
		if (s_bCtrl)
			Send("st_group_save %d", keynum - '0');
		else
			Send("st_sel_group %d", keynum - '0');
		return true;
	}
	switch (keynum)
	{
	case 'b':
		PressButton(BTN_BUILD);
		return true;
	case 'r':
		if (s_m.ghost.kind && H9CmdUi_On()) // the ghost in hand turns
		{
			Send("st_cmd_turn 15");
			return true;
		}
		PressButton(BTN_RESEARCH);
		return true;
	case 'x':
		PressButton(BTN_RAZE);
		return true;
	case 'q':
		PressButton(BTN_ATTACK);
		return true;
	case 'f':
		PressButton(BTN_DEFEND);
		return true;
	case 'v':
		PressButton(BTN_MOVE);
		return true;
	case 'c':
		PressButton(BTN_RALLY);
		return true;
	case 'g':
		return H9CmdUi_On() && H9StHud_ForceKey();
	case 'l':
		PressButton(BTN_LANCE);
		return true;
	case K_DEL:
		PressButton(BTN_CLEAR);
		return true;
	case K_SPACE:
		s_cam.x = s_m.truck[0];
		s_cam.y = s_m.truck[1];
		s_bGround = false;
		return true;
	case ',':
	case '.':
		if (!s_m.ghost.kind)
			return false;
		Send("st_cmd_turn %d", keynum == ',' ? 15 : -15);
		return true;
	default:
		return false;
	}
}

void H9Commander_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	Clear(s_m);
	s_cvPitch = CVAR_CREATE("cl_h9_st_cam_pitch", "60", FCVAR_ARCHIVE);   // the commander's view: degrees down, 90 straight down, 35 the lowest
	s_cvDist = CVAR_CREATE("cl_h9_st_cam_dist", "5000", FCVAR_ARCHIVE);   // the commander's view: the distance it opens at (800 to 14000)
	s_cvEdge = CVAR_CREATE("cl_h9_st_cam_edge", "1", FCVAR_ARCHIVE);      // the commander's view: 1 the screen's edges pan it, 0 not
	s_cvSpeed = CVAR_CREATE("cl_h9_st_cam_speed", "1", FCVAR_ARCHIVE);    // the commander's view: the pan's speed, times (0.2 to 4)
	gEngfuncs.pfnHookUserMsg("H9StCmd", MsgCmd);
	gEngfuncs.pfnHookUserMsg("H9StUnits", MsgUnits);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 Strategy: the commander's view ------------------------------------------------------------------------------------------
