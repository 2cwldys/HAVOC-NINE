// ---- H9 Strategy: the radar, the world markers, the kill feed's place ----------------------------------------------------------------
// h9_strategy_hud.h is the outline, h9_strategy_calc.h the feed byte by byte and the arithmetic, h9_strategy_draw.h the drawing. This file is
// the engine's side only: it reads H9StRadar into the model, gives the painter a canvas of pfnFillRGBABlend and of a textured square for the
// icons (sprites/h9_st_markers.spr, added in a colour, through walls), projects the zones and nodes to the screen, lays the glows on the
// ground in the transparent pass (sprites/h9_ctxglow.spr, the contextual animations' soft light), and keeps _h9st in step with the cvars.
//
// A teammate the engine sends this game (in its PVS) is drawn where the engine has him, which moves smoothly; the feed's place, twice a
// second, is for the others.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "ts_hud.h" // TSHud_NoHud
#include "h9_theme.h"
#include "h9_strategy_hud.h"
#include "h9_strategy_draw.h"
#include "h9_commander_view.h" // H9Commander_Eye: the markers sized from the commander's camera while his view is up
#include "h9_commander_calc.h" // MARK_LIFT, MarkDotPixels: the marks' dots
#include "h9_stfx.h"           // the Orbital Lance and the pings on the radar and the map
#include "h9_stfx_draw.h"
#include "h9_cmdui_engine.h"   // UI v2: H9CmdUi_On, H9CmdUi_Frame
#include "h9_sthud.h"           // UI v2: the objective cluster
#include "h9_stnote.h"          // H9StGoal_Get: his next goal
#include "h9_stgoal_v2.h"
#include "h9_fullmap.h"         // UI v2: the full-screen map covers all of it
#include "h9_marker_v2.h"      // UI v2: the zones, nodes and marks over the world
#include "h9_radar_v2.h"       // UI v2: the radar's octagon frame (client.dll item 252)
#include "event_api.h"
#include "pm_defs.h"
#include "pmtrace.h"

#include <string.h>
#include <vector>
#include <stdio.h>

extern playermove_t* pmove; // pm_shared.cpp: the client's player move, the engine's

namespace
{
using namespace h9st;

const char* const INFOKEY = "_h9st";
const char* const MARKER_SPRITE = "sprites/h9_st_markers.spr";
const char* const GLOW_SPRITE = "sprites/h9_ctxglow.spr";
const float ZONE_GLOW = 0.8f;      // a zone's glow: this share of its radius
const float NODE_GLOW = 150.0f;    // a node's, in units
const float GLOW_STRENGTH = 0.45f; // how bright the glows are added
const float GLOW_LIFT = 2.0f;      // units over the floor under the place the server gives, as st_zones' ring
const float GLOW_REACH = 512.0f;   // how far down that floor is looked for

Model s_m;
cvar_t* s_cvRadar;   // cl_h9_st_radar: Strategy's radar at the top right, 1 on (2 also on another map whose server sends the feed), 0 off
cvar_t* s_cvRange;   // cl_h9_st_radar_range: the units from the radar's middle to its rim (1000 to 8000)
cvar_t* s_cvSize;    // cl_h9_st_radar_size: the radar's diameter in percent of the screen's height (12 to 40)
cvar_t* s_cvRotate;  // cl_h9_st_radar_rotate: 1 the radar turns with the view, 0 north is up
cvar_t* s_cvMarkers; // cl_h9_st_markers: Strategy's world markers, 1 the glow and the icons, 2 the icons alone, 0 off
cvar_t* s_cvChat;    // h9_teamchat.cpp's window switch, read for _h9st
cvar_t* s_cvInfo;    // _h9st: the userinfo key that tells the server this game draws the Strategy screen
bool s_bInited;
bool s_bTopDown;
char s_level[64];
bool s_bStMap;
bool s_bRadarShown; // drawn this frame: the kill feed stands left of it
RadarBox s_box;
struct GlowFloor { bool have; float x, y, z, floor; };
GlowFloor s_floor[MAX_ZONES + MAX_NODES + 2]; // the floor under each glow, traced once a place
int s_iMarkerSpr, s_iGlowSpr; // handles on this map, 0 not loaded
float s_flSprTry;
Overview s_ov;          // the map's overview (gfx/overviews/<map>.spr and .txt), 15.9
int s_iOverviewSpr;     // its handle, 0 none
bool s_bOverviewTried;  // looked for on this map

float Value(cvar_t* c, float dflt) { return c ? c->value : dflt; }

// The sides' colours of every Strategy window: the server's where it gave one (LOOK), else the usual ones.
void ApplySideColours()
{
	cmdui::SideColours& c = cmdui::SideCols();
	c.Reset();
	for (int s = 1; s <= MAX_SIDES; s++)
		if (s_m.look[s].have && s_m.look[s].colour)
			c.Set(s, {s_m.look[s].rgb[0], s_m.look[s].rgb[1], s_m.look[s].rgb[2]});
}

// A new map or server: what was held goes, and the sprites are asked for again.
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	s_bStMap = StrategyMap(level);
	Clear(s_m);
	ApplySideColours();
	s_iMarkerSpr = s_iGlowSpr = 0;
	memset(s_floor, 0, sizeof(s_floor));
	s_flSprTry = 0;
	s_ov = Overview();
	s_iOverviewSpr = 0;
	s_bOverviewTried = false;
}

// The map's overview, looked for once a map on a Strategy map: gfx/overviews/<map>.spr with its edge (and centre) in <map>.txt. A map
// without them keeps the plain dark radar.
void EnsureOverview()
{
	if (s_bOverviewTried || !s_bStMap)
		return;
	s_bOverviewTried = true;
	char base[64];
	const char* slash = strrchr(s_level, '/');
	snprintf(base, sizeof(base), "%s", slash ? slash + 1 : s_level);
	char* dot = strrchr(base, '.');
	if (dot)
		*dot = 0;
	char path[128];
	snprintf(path, sizeof(path), "gfx/overviews/%s.txt", base);
	int len = 0;
	byte* text = gEngfuncs.COM_LoadFile(path, 5, &len);
	if (!text)
		return;
	char buf[512];
	const int n = len < (int)sizeof(buf) - 1 ? len : (int)sizeof(buf) - 1;
	memcpy(buf, text, n);
	buf[n] = 0;
	gEngfuncs.COM_FreeFile(text);
	const float edge = OverviewEdge(buf);
	snprintf(path, sizeof(path), "gfx/overviews/%s.spr", base);
	const int spr = edge > 0.0f ? LoadSprite(path) : 0;
	if (spr)
	{
		s_ov.have = true;
		s_ov.edge = edge;
		OverviewCentre(buf, s_ov.cx, s_ov.cy); // item 230: an off-centre map's square
		s_iOverviewSpr = spr;
	}
}

// A sprite of the game's own folder, loaded once a map (one that is missing is asked for again every ten seconds, not every frame).
int LoadSprite(const char* path)
{
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile(const_cast<char*>(path), 5, &len);
	if (!data)
		return 0;
	gEngfuncs.COM_FreeFile(data);
	return SPR_Load(path);
}

void EnsureSprites()
{
	if (s_iMarkerSpr && s_iGlowSpr)
		return;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (now < s_flSprTry && s_flSprTry < now + 20.0f)
		return;
	s_flSprTry = now + 10.0f;
	if (!s_iMarkerSpr)
		s_iMarkerSpr = LoadSprite(MARKER_SPRITE);
	if (!s_iGlowSpr)
		s_iGlowSpr = LoadSprite(GLOW_SPRITE);
}

struct model_s* SpriteModel(int handle)
{
	return handle ? (struct model_s*)gEngfuncs.GetSpritePointer(handle) : nullptr;
}

int MsgRadar(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	if (H9FullMap_SupplyMsg(pbuf, iSize)) // st_supply's own ops come on the same message (h9_supply_calc.h)
		return 1;
	Apply(s_m, pbuf, iSize, gEngfuncs.GetClientTime());
	ApplySideColours();
	return 1;
}

// _h9st is what the server reads: 1 while this game draws any of the Strategy screen (the radar, the markers or the team chat window),
// a 2 after it: this game knows the units UNIT_MUTANT and UNIT_FOEAI, and a 3 after that: it reads LOOK; a 4 instead: also version 2 of the feed.
void SyncUserinfo()
{
	if (!s_cvInfo)
		return;
	if (!s_cvChat)
		s_cvChat = gEngfuncs.pfnGetCvarPointer("cl_h9_teamchat");
	const bool any = Value(s_cvRadar, 1) != 0.0f || Value(s_cvMarkers, 1) != 0.0f || Value(s_cvChat, 1) != 0.0f;
	const char* want = any ? "124" : "0";
	if (!s_cvInfo->string || 0 != strcmp(s_cvInfo->string, want))
		gEngfuncs.Cvar_Set(INFOKEY, want);
}

void CmdZoom()
{
	char value[16];
	snprintf(value, sizeof(value), "%d", NextZoom(Range(Value(s_cvRange, RANGE_DEFAULT))));
	gEngfuncs.Cvar_Set("cl_h9_st_radar_range", value);
}

// The HUD's canvas: pfnFillRGBABlend, the purples moved to the player's colour (h9_theme.h), and the icons as squares of the marker sprite
// added in their colour (TriAPI in the HUD's own pixels, as h9_rallyhud.cpp draws its dials).
// Between Hold and Flush the fills are kept and drawn as one list of triangles: a draw each cost a millisecond a frame for the radar alone.
struct EngineCanvas : Canvas
{
	std::vector<cmdui::Vtx> kept;
	bool hold = false;
	int inKey = -1, tr = 0, tg = 0, tb = 0; // the last colour asked for, and as it is drawn

	void Hold()
	{
		hold = H9CmdUi_Can();
		inKey = -1;
		kept.clear();
	}
	void Draw()
	{
		if (!kept.empty())
			H9CmdUi_Flat(kept.data(), (int)kept.size());
		kept.clear();
	}
	void Flush()
	{
		Draw();
		hold = false;
	}
	void Tint(int r, int g, int b)
	{
		const int key = r << 16 | g << 8 | b;
		if (key == inKey)
			return;
		inKey = key;
		tr = r, tg = g, tb = b;
		h9theme::TintHeld(tr, tg, tb);
	}
	void Put(float x, float y, int a)
	{
		cmdui::Vtx v;
		v.x = x, v.y = y, v.u = v.v = 0.5f;
		v.r = (uint8_t)tr, v.g = (uint8_t)tg, v.b = (uint8_t)tb, v.a = (uint8_t)a;
		kept.push_back(v);
	}
	bool Tri(const float* xy, int r, int g, int b, int a) override
	{
		if (!hold)
			return false;
		Tint(r, g, b);
		for (int i = 0; i < 3; i++)
			Put(xy[i * 2], xy[i * 2 + 1], a);
		return true;
	}
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		if (hold)
		{
			Tint(r, g, b);
			const float x0 = (float)x, y0 = (float)y, x1 = (float)(x + w), y1 = (float)(y + h);
			Put(x0, y0, a), Put(x1, y0, a), Put(x1, y1, a);
			Put(x0, y0, a), Put(x1, y1, a), Put(x0, y1, a);
			return;
		}
		h9theme::TintHeld(r, g, b);
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		else if (r + g + b > 120)
			FillRGBA(x, y, w, h, r, g, b, a);
	}
	void Icon(int frame, int cx, int cy, int side, int r, int g, int b, int a) override
	{
		Draw(); // what lies under it first
		struct model_s* spr = SpriteModel(s_iMarkerSpr);
		if (!spr || a <= 0 || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, frame))
			return;
		const float k = a / 255.0f / 255.0f, h = side * 0.5f;
		static const float uv[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
		const float v[4][2] = {{cx - h, cy + h}, {cx - h, cy - h}, {cx + h, cy - h}, {cx + h, cy + h}};
		gEngfuncs.pTriAPI->CullFace(TRI_NONE);
		gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		gEngfuncs.pTriAPI->Color4f(r * k, g * k, b * k, 1.0f);
		for (int i = 0; i < 4; i++)
		{
			gEngfuncs.pTriAPI->TexCoord2f(uv[i][0], uv[i][1]);
			gEngfuncs.pTriAPI->Vertex3f(v[i][0], v[i][1], 0);
		}
		gEngfuncs.pTriAPI->End();
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
		gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
	}
	// The overview laid in the radar's disc: a fan of triangles whose corners take the texture at the world points under them.
	bool Backdrop(const RadarBox& b, const View& v) override
	{
		EnsureOverview();
		Draw(); // what lies under it, and before its texture is bound
		struct model_s* spr = s_ov.have ? SpriteModel(s_iOverviewSpr) : nullptr;
		if (!spr || b.radius < 8 || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, 0))
			return false;
		const int SEGS = 48;
		gEngfuncs.pTriAPI->CullFace(TRI_NONE);
		gEngfuncs.pTriAPI->RenderMode(kRenderTransTexture);
		gEngfuncs.pTriAPI->Begin(TRI_TRIANGLE_FAN);
		auto put = [&](float px, float py) {
			float wx, wy, u, t;
			FromRadar(v, b, px, py, wx, wy);
			OverviewUV(s_ov, wx, wy, u, t);
			gEngfuncs.pTriAPI->Color4f(1.0f, 1.0f, 1.0f, 0.92f);
			gEngfuncs.pTriAPI->TexCoord2f(u, t);
			gEngfuncs.pTriAPI->Vertex3f(px, py, 0);
		};
		put((float)b.cx, (float)b.cy);
		for (int i = 0; i <= SEGS; i++)
		{
			const float a = i * 6.2831853f / SEGS;
			put(b.cx + cosf(a) * b.radius, b.cy + sinf(a) * b.radius);
		}
		gEngfuncs.pTriAPI->End();
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
		gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
		return true;
	}
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
};
EngineCanvas s_Canvas;

// The player's own colours of H9's panels for the painter.
Look ThemeLook()
{
	return Look(); // the canvas moves the purples itself (TintHeld)
}

bool RadarOn()
{
	return s_bInited && RadarWanted(Value(s_cvRadar, 1), s_m, s_bStMap);
}

bool MarkersOn()
{
	return s_bInited && MarkersWanted(Value(s_cvMarkers, 1), s_m, s_bStMap);
}

// The units with a teammate the engine has this frame put where the engine has him.
void LiveUnits(Model& m)
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (!local)
		return;
	for (int i = 0; i < m.nUnits; i++)
	{
		Unit& u = m.units[i];
		if (u.player < 1 || u.player > MAX_PLAYERS || UnitSpotted(u.kind) || u.player == local->index)
			continue;
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(u.player);
		if (!e || !e->player || e->curstate.messagenum != local->curstate.messagenum)
			continue;
		u.x = e->origin[0];
		u.y = e->origin[1];
		u.yaw = e->angles[1];
	}
}

const float FAR_NODE = 2400.0f; // a plain soldier sees the ore nodes near him only (cl_h9_st_simple); the map has them all
const int ORDER_IDS = 9;        // st_radar.sma: marks from this id on are where the side's AI units go, the ones before it the commander's own

// A marker that would stand on the cluster at the top (the match bar, the goal's line) goes under it. half: its half, with what is written over it.
int ClearOfTop(int x, int y, float half)
{
	int bx, by, bw, bh;
	if (!H9StHud_ObjectiveRect(bx, by, bw, bh) || x + half < bx || x - half > bx + bw)
		return y;
	const int low = by + bh + (int)half + 4;
	return y < low ? low : y;
}

// The marker of his next goal (15.11).
void DrawGoal(const float* body, const float* angles, float now)
{
	const h9goal::Goal& g = H9StGoal_Get();
	float at[3];
	const float d = H9StGoal_Dist(at);
	if (d < 0.0f)
		return;
	const bool zone = (g.flags & h9goal::F_ATZONE) != 0;
	float half = 0.0f, alpha = 0.0f;
	if (zone)
	{
		for (int i = 1; i <= MAX_ZONES; i++)
		{
			const Zone& z = s_m.zones[i];
			const float dx = z.x - at[0], dy = z.y - at[1];
			if (!z.have || dx * dx + dy * dy > 64.0f * 64.0f)
				continue;
			if (d < z.radius)
				return; // he is in it: its strip says the rest
			const float full = sqrtf(d * d + (z.z - body[2]) * (z.z - body[2]));
			alpha = MarkerAlpha(full);
			half = fmaxf(H9CmdUi_Frame().S(13), MarkerPixels(full, ScreenHeight, false) * 0.42f); // MarkerPainter::Zone's
			break;
		}
	}
	else if (d < 150.0f && fabsf(at[2] - body[2]) < 100.0f)
		return;
	at[2] += zone ? ZONE_LIFT : (g.ent > 0 ? 60.0f : 40.0f);
	Vector fwd, right, up;
	AngleVectors(Vector(angles[0], angles[1], 0), fwd, right, up);
	const Vector to(at[0] - body[0], at[1] - body[1], at[2] - body[2] - 20.0f);
	const float tx = tanf(ClampF(gHUD.m_iFOV > 0 ? (float)gHUD.m_iFOV : 90.0f, 10.0f, 150.0f) * 0.5f * 3.14159265f / 180.0f), ty = tx * ScreenHeight / ScreenWidth;
	float x, y, screen[3];
	bool in = h9goal::OnScreen(DotProduct(to, fwd), DotProduct(to, right), DotProduct(to, up), tx, ty, x, y);
	if (0 == gEngfuncs.pTriAPI->WorldToScreen(at, screen) && fabsf(screen[0]) <= 0.94f && fabsf(screen[1]) <= 0.88f)
		in = true, x = screen[0], y = -screen[1]; // the engine's own place where it has one: it knows the camera
	else
		in = false;
	float cx = (1.0f + x) * 0.5f * ScreenWidth;
	float cy = (1.0f + y) * 0.5f * ScreenHeight;
	if (in)
		cy = (float)ClearOfTop((int)cx, (int)cy, zone && alpha > 0.5f ? half : H9CmdUi_Frame().S(40)); // a zone's: where its own marker goes
	int left = 0;
	const int own = H9CmdUi_Frame().Si(40);
	if (H9StNote_Covers((int)cx, (int)cy, own, left)) // behind the notices: beside them, with its arrow that way
	{
		cx = (float)(left - own);
		h9goal::Painter(H9CmdUi_Frame()).Marker(g, cx, cy, d, false, half, true, 1.0f, 0.0f, now);
		return;
	}
	h9goal::Painter(H9CmdUi_Frame()).Marker(g, cx, cy, d, zone && alpha > 0.5f, half, !in, x * ScreenWidth, y * ScreenHeight, now);
}

void DrawMarkers(Painter& pt, const float* eye, float now, bool topDown)
{
	float screen[3];
	const bool simple = !topDown && H9StGoal_Simple();
	for (int i = 1; i <= MAX_NODES; i++)
	{
		const Node& n = s_m.nodes[i];
		if (!n.have)
			continue;
		const float dx = n.x - eye[0], dy = n.y - eye[1], dz = n.z - eye[2];
		const float d = topDown ? h9cmd::ViewMarkerDist(sqrtf(dx * dx + dy * dy + dz * dz)) : sqrtf(dx * dx + dy * dy + dz * dz);
		const float a = simple && d > FAR_NODE ? 0.0f : MarkerAlpha(d);
		float at[3] = {n.x, n.y, n.z + NODE_LIFT};
		if (a <= 0.0f || 0 != gEngfuncs.pTriAPI->WorldToScreen(at, screen))
			continue;
		const int sx = (int)((1.0f + screen[0]) * 0.5f * ScreenWidth);
		int sy = (int)((1.0f - screen[1]) * 0.5f * ScreenHeight);
		if (!topDown)
			sy = ClearOfTop(sx, sy, (float)MarkerPixels(d, ScreenHeight, true));
		if (H9CmdUi_On())
			v2::MarkerPainter(H9CmdUi_Frame()).Node(n, (float)sx, (float)sy, (float)MarkerPixels(d, ScreenHeight, true), a, now);
		else
			pt.NodeMarker(n, sx, sy, MarkerPixels(d, ScreenHeight, true), a, now);
	}
	for (int i = 1; i <= MAX_ZONES; i++)
	{
		const Zone& z = s_m.zones[i];
		if (!z.have)
			continue;
		const float dx = z.x - eye[0], dy = z.y - eye[1], dz = z.z - eye[2];
		const float d = topDown ? h9cmd::ViewMarkerDist(sqrtf(dx * dx + dy * dy + dz * dz)) : sqrtf(dx * dx + dy * dy + dz * dz);
		const float a = MarkerAlpha(d);
		float at[3] = {z.x, z.y, z.z + ZONE_LIFT};
		if (a <= 0.0f || 0 != gEngfuncs.pTriAPI->WorldToScreen(at, screen))
			continue;
		if (simple && dx * dx + dy * dy < z.radius * z.radius)
			continue; // he stands in it: its bar and its ring say so, and its marker hung over them
		const int sx = (int)((1.0f + screen[0]) * 0.5f * ScreenWidth);
		int sy = (int)((1.0f - screen[1]) * 0.5f * ScreenHeight);
		if (!topDown)
			sy = ClearOfTop(sx, sy, fmaxf(H9CmdUi_Frame().S(13), MarkerPixels(d, ScreenHeight, false) * 0.42f));
		if (H9CmdUi_On())
			v2::MarkerPainter(H9CmdUi_Frame()).Zone(z, (float)sx, (float)sy, (float)MarkerPixels(d, ScreenHeight, false), a, now, topDown ? -1.0f : d);
		else
			pt.ZoneMarker(z, sx, sy, MarkerPixels(d, ScreenHeight, false), a, now);
	}
}

// The commander's marks and the player's own order as dots on the world (STRATEGY.txt 15.5), for every player of the side, through walls,
// the same size at any distance, with the distance from the player under each.
void DrawMarks(Painter& pt, const float* body)
{
	static Model with; // the squad's order among them
	with = s_m;
	PutSquad(with, H9StSquad_Get(), gEngfuncs.GetClientTime());
	float screen[3], goal[3];
	const bool simple = H9StGoal_Simple(), marked = H9StGoal_Get().Place() && H9StGoal_Dist(goal) >= 0.0f;
	for (int i = 0; i < with.nMarks; i++)
	{
		const Mark& k = with.marks[i];
		if (simple && k.id >= ORDER_IDS && k.id != SQUAD_MARK_ID)
			continue; // where the AI units go
		if (marked && k.id != SQUAD_MARK_ID && !H9Commander_IsUp() && fabsf(k.x - goal[0]) < 300.0f && fabsf(k.y - goal[1]) < 300.0f)
			continue; // his goal's own marker stands there
		float at[3] = {k.x, k.y, k.z + h9cmd::MARK_LIFT};
		if (0 != gEngfuncs.pTriAPI->WorldToScreen(at, screen))
			continue;
		const int sx = (int)((1.0f + screen[0]) * 0.5f * ScreenWidth), sy = (int)((1.0f - screen[1]) * 0.5f * ScreenHeight);
		if (sx < -64 || sy < -64 || sx > ScreenWidth + 64 || sy > ScreenHeight + 64)
			continue;
		const float dx = k.x - body[0], dy = k.y - body[1];
		if (H9CmdUi_On())
			v2::MarkerPainter(H9CmdUi_Frame()).Mark(k.kind, (float)sx, (float)sy, (float)h9cmd::MarkDotPixels(ScreenHeight), sqrtf(dx * dx + dy * dy));
		else
			pt.MarkDot(k.kind, sx, sy, h9cmd::MarkDotPixels(ScreenHeight), (int)sqrtf(dx * dx + dy * dy), 1.0f);
	}
}

// On the radar his goal is a mark as an order is, and in the plain view the AI units' own are left out.
void GoalOnRadar(Model& m)
{
	if (H9StGoal_Simple())
	{
		int n = 0;
		for (int i = 0; i < m.nMarks; i++)
			if (m.marks[i].id < ORDER_IDS)
				m.marks[n++] = m.marks[i];
		m.nMarks = n;
	}
	float at[3];
	if (H9StGoal_Dist(at) < 0.0f)
		return;
	Mark k;
	k.id = 255;
	k.kind = MARK_ORDER;
	k.x = at[0], k.y = at[1], k.z = at[2];
	if (m.nMarks >= MAX_MARKS)
		m.nMarks = MAX_MARKS - 1;
	m.marks[m.nMarks++] = k;
}

class CHudH9Strategy : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_iMarkerSpr = s_iGlowSpr = 0; // sprite handles do not live past a video restart or a map
		s_flSprTry = 0;
		return true;
	}
	void InitHUDData() override
	{
		s_level[0] = 0; // a new map: the next frame or message clears what was held
	}
	void Think() override { SyncUserinfo(); }
	bool Draw(float flTime) override
	{
		s_bRadarShown = false;
		CheckLevel();
		if (!s_m.on || TSHud_NoHud() || gHUD.m_iIntermission)
			return true;
		H9StHud_Objective();
		const bool radar = RadarOn(), markers = MarkersOn() && !H9FullMap_IsUp();
		if (!radar && !markers)
			return true;
		EnsureSprites();
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		if (!local)
			return true;
		h9theme::Refresh();
		const float now = gEngfuncs.GetClientTime();
		Painter pt(s_Canvas, ThemeLook());
		Vector angles;
		gEngfuncs.GetViewAngles((float*)angles);
		if (markers && !H9StHud_SummaryUp())
		{
			float eye[3] = {local->origin[0], local->origin[1], local->origin[2]};
			const float body[3] = {eye[0], eye[1], eye[2]};
			const bool topDown = H9Commander_Eye(eye); // in the commander's view: from his camera, never faded
			H9CmdUiBatch batch;
			DrawMarkers(pt, eye, now, topDown);
			DrawMarks(pt, body);
			if (!topDown && H9CmdUi_On() && !H9StHud_UnderBoard())
				DrawGoal(body, (float*)angles, now);
		}
		if (radar && !s_bTopDown && !H9StHud_UnderBoard()) // the scoreboard covers it
		{
			static Model live; // a copy, with the engine's places for the teammates it has
			live = s_m;
			LiveUnits(live);
			GoalOnRadar(live);
			PutSquad(live, H9StSquad_Get(), now);
			s_box = PlaceRadar(ScreenWidth, ScreenHeight, SizePercent(Value(s_cvSize, RADAR_SIZE_DEFAULT)));
			View v;
			v.ox = local->origin[0];
			v.oy = local->origin[1];
			v.yaw = angles[1];
			v.range = (float)Range(Value(s_cvRange, RANGE_DEFAULT));
			v.rotate = Value(s_cvRotate, 1) != 0.0f;
			if (H9CmdUi_On())
			{
				// UI v2: the disc inside an octagon of the command slab, its rim, north and range drawn crisp around it
				cmdui::Ui& ui = H9CmdUi_Frame();
				static H9CmdUiKeep back, front;
				const unsigned place = (unsigned)(s_box.cx * 73856093) ^ (unsigned)(s_box.cy * 19349663) ^ (unsigned)(s_box.radius * 83492791);
				if (!H9CmdUi_KeepDraw(back, place, 5.0f))
				{
					h9st::v2::Back(ui, s_box);
					H9CmdUi_KeepEnd(back);
				}
				RadarBox inner = s_box;
				inner.radius = h9st::v2::InnerRadius(ui, s_box);
				pt.look.framed = true;
				s_Canvas.Hold();
				pt.Radar(live, v, inner, now);
				h9fx::DrawOnRadar(pt, H9StFx_Get(), v, inner, now);
				s_Canvas.Flush();
				for (int i = 0; i < live.nUnits && (live.flags & FLAG_NOSTAR) == 0; i++) // the commander's star, as over his head
				{
					const Unit& u = live.units[i];
					float px, py;
					if (u.kind == UNIT_COMMANDER && now - live.unitsAt < UNIT_LIFE && ToRadar(v, inner, u.x, u.y, px, py))
						cmdui::Kit(ui).Star(px, py, ui.S(7), cmdui::SideCol(u.side), 255);
				}
				if (!H9CmdUi_KeepDraw(front, place ^ (unsigned)v.range, 5.0f))
				{
					h9st::v2::FrontStill(ui, s_box, inner.radius, (int)v.range);
					H9CmdUi_KeepEnd(front);
				}
				h9st::v2::North(ui, s_box, inner.radius, NorthAngle(v));
			}
			else
			{
				pt.Radar(live, v, s_box, now);
				h9fx::DrawOnRadar(pt, H9StFx_Get(), v, s_box, now);
			}
			s_bRadarShown = true;
		}
		return true;
	}
};
CHudH9Strategy s_Hud;

// The height a glow is laid at. The place the server gives is the map's point, and that may hang over the floor (Rustwater's bases: 8 units):
// a glow laid there is a sheet in the air that tints the feet and wheels standing in it. No floor under it: the place itself.
float GlowHeight(int slot, float x, float y, float z)
{
	GlowFloor& f = s_floor[slot];
	if (!f.have || f.x != x || f.y != y || f.z != z)
	{
		float from[3] = {x, y, z + 16.0f}, to[3] = {x, y, z - GLOW_REACH};
		pmtrace_t tr;
		memset(&tr, 0, sizeof(tr));
		const int hull = pmove != nullptr ? pmove->usehull : 0; // given back: a hull left set leaks into the game's own traces
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
		gEngfuncs.pEventAPI->EV_PlayerTrace(from, to, PM_WORLD_ONLY, -1, &tr);
		gEngfuncs.pEventAPI->EV_SetTraceHull(hull);
		const bool hit = tr.fraction < 1.0f && 0 == tr.startsolid && 0 == tr.allsolid;
		f = GlowFloor{hit, x, y, z, hit ? tr.endpos[2] : z};
	}
	return f.floor + GLOW_LIFT;
}

// A flat square on the ground, the glow sprite added in a colour.
void GroundGlow(struct model_s* spr, float x, float y, float z, float half, const Rgb& c, float strength)
{
	const float k = strength / 255.0f;
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
	gEngfuncs.pTriAPI->TexCoord2f(0, 0);
	gEngfuncs.pTriAPI->Vertex3f(x - half, y + half, z);
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
	gEngfuncs.pTriAPI->TexCoord2f(1, 0);
	gEngfuncs.pTriAPI->Vertex3f(x + half, y + half, z);
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
	gEngfuncs.pTriAPI->TexCoord2f(1, 1);
	gEngfuncs.pTriAPI->Vertex3f(x + half, y - half, z);
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
	gEngfuncs.pTriAPI->TexCoord2f(0, 1);
	gEngfuncs.pTriAPI->Vertex3f(x - half, y - half, z);
}
} // namespace

void H9Strategy_DrawWorld()
{
	if (!s_bInited || !s_m.on || !MarkersOn() || !MarkerGlow(Value(s_cvMarkers, 1)))
		return;
	struct model_s* spr = SpriteModel(s_iGlowSpr);
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (!spr || !local || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, 0))
		return;
	gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	for (int i = 1; i <= MAX_ZONES; i++)
	{
		const Zone& z = s_m.zones[i];
		if (!z.have)
			continue;
		const float dx = z.x - local->origin[0], dy = z.y - local->origin[1], a = MarkerAlpha(sqrtf(dx * dx + dy * dy));
		if (a > 0.0f)
			GroundGlow(spr, z.x, z.y, GlowHeight(i, z.x, z.y, z.z), z.radius * ZONE_GLOW, SideColour(z.owner), GLOW_STRENGTH * a);
	}
	for (int i = 1; i <= MAX_NODES; i++)
	{
		const Node& n = s_m.nodes[i];
		if (!n.have)
			continue;
		const float dx = n.x - local->origin[0], dy = n.y - local->origin[1], a = MarkerAlpha(sqrtf(dx * dx + dy * dy));
		if (a > 0.0f)
			GroundGlow(spr, n.x, n.y, GlowHeight(MAX_ZONES + i, n.x, n.y, n.z), NODE_GLOW, SideColour(n.owner), GLOW_STRENGTH * a);
	}
	gEngfuncs.pTriAPI->End();
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
}

bool H9Strategy_TeamColour(int team, int& r, int& g, int& b)
{
	if (!H9Strategy_OnMap() || !cmdui::SideGiven(team))
		return false;
	const cmdui::Rgb c = cmdui::SideCol(team);
	r = c.r, g = c.g, b = c.b;
	return true;
}

bool H9Strategy_OnMap()
{
	if (!s_bInited)
		return false;
	CheckLevel();
	return s_bStMap;
}

bool H9Strategy_Active()
{
	if (!s_bInited)
		return false;
	CheckLevel();
	return s_m.on && s_bStMap;
}

int H9Strategy_FeedRight()
{
	return FeedRight(ScreenWidth, s_bRadarShown, s_box);
}

bool H9Strategy_RadarRect(int& x, int& y, int& w, int& h)
{
	if (!s_bRadarShown)
		return false;
	x = s_box.cx - s_box.radius;
	y = s_box.cy - s_box.radius;
	w = h = 2 * s_box.radius + 1;
	return true;
}

bool H9Strategy_TopDown()
{
	return s_bTopDown;
}

void H9Strategy_SetTopDown(bool on)
{
	s_bTopDown = on;
}

void H9Strategy_SetKeyZone(int zone)
{
	s_m.keyZone = zone >= 1 && zone <= MAX_ZONES ? zone : 0;
}

const h9st::Model& H9Strategy_Model()
{
	return s_m;
}

void H9Strategy_DrawMap(int x, int y, int w, int h)
{
	if (!s_bInited || w < 32 || h < 32)
		return;
	CheckLevel();
	EnsureOverview();
	static Model live;
	live = s_m;
	LiveUnits(live);
	const RadarBox b = MapDisc(x, y, w, h);
	View v = MapView(live, s_ov);
	Painter pt(s_Canvas, ThemeLook());
	const float now = gEngfuncs.GetClientTime();
	s_Canvas.Hold();
	pt.Radar(live, v, b, now);
	h9fx::DrawOnRadar(pt, H9StFx_Get(), v, b, now);
	// the player himself: his arrow where he stands, the way he looks
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local)
	{
		Vector angles;
		gEngfuncs.GetViewAngles((float*)angles);
		float px, py;
		if (ToRadar(v, b, local->origin[0], local->origin[1], px, py))
		{
			const float ps = b.radius >= 150 ? 3.0f : 2.0f;
			pt.Arrow(px, py, 7.0f * ps + 2, ScreenHeading(v, angles[1]), pt.look.dark, 220);
			pt.Arrow(px, py, 7.0f * ps, ScreenHeading(v, angles[1]), SELF, 255);
		}
	}
	s_Canvas.Flush();
}

const h9st::Overview& H9Strategy_Overview()
{
	CheckLevel();
	EnsureOverview();
	return s_ov;
}

bool H9Strategy_OverviewQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1)
{
	struct model_s* spr = s_ov.have ? SpriteModel(s_iOverviewSpr) : nullptr;
	triangleapi_s* tri = gEngfuncs.pTriAPI;
	if (!spr || 0 == tri->SpriteTexture(spr, 0))
		return false;
	const float c[4][4] = {{x, y + h, u0, v1}, {x, y, u0, v0}, {x + w, y, u1, v0}, {x + w, y + h, u1, v1}};
	tri->CullFace(TRI_NONE);
	tri->RenderMode(kRenderTransTexture);
	tri->Begin(TRI_QUADS);
	tri->Color4f(1.0f, 1.0f, 1.0f, 1.0f);
	for (const auto& p : c)
	{
		tri->TexCoord2f(p[2], p[3]);
		tri->Vertex3f(p[0], p[1], 0);
	}
	tri->End();
	tri->RenderMode(kRenderNormal);
	tri->CullFace(TRI_FRONT);
	return true;
}

void H9Strategy_Live(h9st::Model& m)
{
	LiveUnits(m);
	PutSquad(m, H9StSquad_Get(), gEngfuncs.GetClientTime());
}

// Down from the world's top (the server checks it again).
bool H9Strategy_Ground(float wx, float wy, float& wz)
{
	cl_entity_t* world = gEngfuncs.GetEntityByIndex(0);
	if (!world || !world->model)
		return false;
	pmtrace_t tr;
	memset(&tr, 0, sizeof(tr));
	float a[3] = {wx, wy, world->model->maxs[2] - 8.0f}, c[3] = {wx, wy, world->model->mins[2] + 8.0f};
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, c, PM_WORLD_ONLY, -1, &tr);
	gEngfuncs.pEventAPI->EV_PopPMStates();
	if (tr.fraction >= 1.0f || tr.allsolid)
		return false;
	wz = tr.endpos[2];
	return true;
}

bool H9Strategy_MapPick(int x, int y, int w, int h, int mx, int my, float& wx, float& wy, float& wz, bool& haveZ)
{
	haveZ = false;
	wz = 0.0f;
	if (!s_bInited || w < 32 || h < 32)
		return false;
	CheckLevel();
	EnsureOverview();
	const RadarBox b = MapDisc(x, y, w, h);
	const View v = MapView(s_m, s_ov);
	if (!MapPoint(v, b, (float)mx, (float)my, wx, wy))
		return false;
	haveZ = H9Strategy_Ground(wx, wy, wz);
	return true;
}

void H9Strategy_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	Clear(s_m);
	s_cvRadar = CVAR_CREATE("cl_h9_st_radar", "1", FCVAR_ARCHIVE);
	s_cvRange = CVAR_CREATE("cl_h9_st_radar_range", "4000", FCVAR_ARCHIVE);
	s_cvSize = CVAR_CREATE("cl_h9_st_radar_size", "22", FCVAR_ARCHIVE);
	s_cvRotate = CVAR_CREATE("cl_h9_st_radar_rotate", "1", FCVAR_ARCHIVE);
	s_cvMarkers = CVAR_CREATE("cl_h9_st_markers", "1", FCVAR_ARCHIVE);
	s_cvInfo = CVAR_CREATE(INFOKEY, "124", 0);
	gEngfuncs.pfnAddCommand("h9_st_radar_zoom", CmdZoom);
	gEngfuncs.pfnHookUserMsg("H9StRadar", MsgRadar);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 Strategy ----------------------------------------------------------------------------------------------------------------

// CHud::VidInit calls this (hud.cpp): the H9 elements are not on its list.
void H9Strategy_VidInit()
{
	s_Hud.VidInit();
}
