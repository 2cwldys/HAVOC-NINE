// ---- H9 Strategy: the Orbital Lance and the map's pings, the engine's part --------------------------------------------------------------
// h9_stfx.h is the outline; the messages, the shapes' arithmetic and the mark menu are h9_stfx_calc.h, their drawing on the radars
// h9_stfx_draw.h. Here: the two messages, the hello, the world's pass (TriAPI quads textured with sprites/h9/st_lance.spr, added, and
// st_lance_shade.spr, blended, laid on the ground the engine's traces find), the beams' lights, the banner for a player inside a ring, the
// pings' dots on the world and their sound. tools\strategy\lance_sprite.py makes the two sprites.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "event_api.h"
#include "pm_defs.h"
#include "r_efx.h"
#include "ts_hud.h" // TSHud_NoHud
#include "h9_stfx.h"
#include "h9_stfx_draw.h"
#include "h9_strategy_hud.h" // H9Strategy_Active: the server's HELLO on an h9_st_ map

#include <math.h>
#include <stdio.h>
#include <string.h>

extern Vector v_origin, v_angles; // view.cpp: the eye of this frame

namespace
{
using namespace h9fx;

const char* const ADD_SPRITE = "sprites/h9/st_lance.spr";
const char* const SHADE_SPRITE = "sprites/h9/st_lance_shade.spr";
const char* const PING_SOUND = "h9/strategy/st_ping.wav";
const int FR_BAND = 0, FR_GLOW = 1, FR_BEAM = 2, FR_FILL = 3;
const int RING_SEGS = 72;
const float HELLO_AGAIN = 10.0f;
const float LIFT = 6.0f;         // units over the ground the ring is laid
const float RING_W = 26.0f;      // the ring's soft band, units across
const float LINE_W = 9.0f;       // its bright line
const float DASH_AT = 0.82f;     // the turning dashes, at this share of the ring
const float DANGER_MARGIN = 48.0f;
const float BEAM_HALO_W = 150.0f, BEAM_MID_W = 46.0f, BEAM_CORE_W = 16.0f;
const float TARGET_TOP = 5200.0f; // the targeting beam's height over the mark

Fx s_fx;
bool s_bInited;
char s_level[64];
bool s_bWasActive;
int s_iHellos;
float s_flHelloAt;
int s_iAdd, s_iShade; // the sprites' handles this map, 0 not loaded
float s_flSprTry;

// a strike's ground under its ring and its dashes, traced once as it comes
struct Ground
{
	float at; // the strike's arrival it was traced for
	float ring[RING_SEGS + 1];
	float dash[RING_SEGS + 1];
};
Ground s_ground[MAX_STRIKES];

// the commander's preview of the Lance under his cursor
bool s_bPreview;
float s_pv[3], s_pvRing;

float Now() { return gEngfuncs.GetClientTime(); }

void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	Clear(s_fx);
	memset(s_ground, 0, sizeof(s_ground));
	s_iAdd = s_iShade = 0;
	s_flSprTry = 0;
	s_bWasActive = false;
	s_iHellos = 0;
	s_bPreview = false;
}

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
	if (s_iAdd && s_iShade)
		return;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (now < s_flSprTry && s_flSprTry < now + 20.0f)
		return;
	s_flSprTry = now + 10.0f;
	if (!s_iAdd)
		s_iAdd = LoadSprite(ADD_SPRITE);
	if (!s_iShade)
		s_iShade = LoadSprite(SHADE_SPRITE);
}

struct model_s* SpriteModel(int handle) { return handle ? (struct model_s*)gEngfuncs.GetSpritePointer(handle) : nullptr; }

// The ground under a point: traced down from `from` to `to`; the hint when there is none.
float GroundZ(float x, float y, float hint)
{
	pmtrace_t tr;
	memset(&tr, 0, sizeof(tr));
	float a[3] = {x, y, hint + 512.0f}, b[3] = {x, y, hint - 1536.0f};
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
	gEngfuncs.pEventAPI->EV_PopPMStates();
	if (tr.fraction >= 1.0f || tr.allsolid)
		return hint;
	return tr.endpos[2];
}

const Ground& GroundOf(int i)
{
	const Strike& s = s_fx.strikes[i];
	Ground& g = s_ground[i];
	if (g.at != s.at)
	{
		g.at = s.at;
		for (int k = 0; k <= RING_SEGS; k++)
		{
			const float a = k * 6.2831853f / RING_SEGS, c = cosf(a), sn = sinf(a);
			g.ring[k] = GroundZ(s.x + c * s.ring, s.y + sn * s.ring, s.z);
			g.dash[k] = GroundZ(s.x + c * s.ring * DASH_AT, s.y + sn * s.ring * DASH_AT, s.z);
		}
	}
	return g;
}

int MsgLance(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	const float now = Now();
	const int had = s_fx.nextBeam;
	if (!ApplyLance(s_fx, pbuf, iSize, now))
		return 1;
	if (s_fx.nextBeam != had)
	{
		// a beam landed: its light
		const Beam& b = s_fx.beams[(s_fx.nextBeam + MAX_BEAMS - 1) % MAX_BEAMS];
		dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0);
		if (dl)
		{
			dl->origin[0] = b.x;
			dl->origin[1] = b.y;
			dl->origin[2] = b.z + 64.0f;
			dl->radius = LightRadius(BEAM_FALL + 0.01f);
			dl->color.r = LANCE_LIGHT.r;
			dl->color.g = LANCE_LIGHT.g;
			dl->color.b = LANCE_LIGHT.b;
			dl->die = now + 0.7f;
			dl->decay = dl->radius / 0.7f;
		}
	}
	return 1;
}

int MsgPing(const char* pszName, int iSize, void* pbuf)
{
	CheckLevel();
	if (ApplyPing(s_fx, pbuf, iSize, Now()))
		PlaySound(PING_SOUND, 0.7f);
	return 1;
}

// ---- the world's pass ---------------------------------------------------------------------------------------------------------------

void Vtx(float u, float v, float x, float y, float z)
{
	gEngfuncs.pTriAPI->TexCoord2f(u, v);
	gEngfuncs.pTriAPI->Vertex3f(x, y, z);
}

void Colour(const Rgb& c, float a)
{
	const float k = a / 255.0f;
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
}

// A ring laid on the ground: from angle a0 (degrees) on, `pieces` of the turn each `dash` lit; z from heights (RING_SEGS + 1 of them, at
// even angles) or z0 when none. The band frame across its width.
void RingStrip(float cx, float cy, float r, float width, const float* heights, float z0, float turn, int pieces, float dash)
{
	const float h = width * 0.5f;
	for (int p = 0; p < pieces; p++)
	{
		const float from = (p + turn / 360.0f * pieces) * 360.0f / pieces, to = from + 360.0f / pieces * dash;
		const int steps = dash >= 1.0f ? RING_SEGS / pieces + 1 : 2;
		for (int k = 0; k < steps; k++)
		{
			const float a0 = (from + (to - from) * k / steps) * 0.017453293f, a1 = (from + (to - from) * (k + 1) / steps) * 0.017453293f;
			auto zAt = [&](float a) {
				if (!heights)
					return z0;
				float t = fmodf(a / 6.2831853f, 1.0f);
				if (t < 0)
					t += 1.0f;
				const float f = t * RING_SEGS;
				const int i = (int)f;
				const float w = f - i;
				return heights[i] * (1 - w) + heights[i < RING_SEGS ? i + 1 : RING_SEGS] * w;
			};
			const float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1), z0a = zAt(a0) + LIFT, z1a = zAt(a1) + LIFT;
			Vtx(0, 0, cx + c0 * (r - h), cy + s0 * (r - h), z0a);
			Vtx(0, 1, cx + c0 * (r + h), cy + s0 * (r + h), z0a);
			Vtx(1, 1, cx + c1 * (r + h), cy + s1 * (r + h), z1a);
			Vtx(1, 0, cx + c1 * (r - h), cy + s1 * (r - h), z1a);
		}
	}
}

// A flat square on the ground (a glow, the fill), half its side h.
void Flat(float x, float y, float z, float h)
{
	Vtx(0, 0, x - h, y + h, z);
	Vtx(1, 0, x + h, y + h, z);
	Vtx(1, 1, x + h, y - h, z);
	Vtx(0, 1, x - h, y - h, z);
}

// A beam standing up from (x, y, z0) to z1, turned to face the eye, half its width h; the beam frame across it.
void Pillar(float x, float y, float z0, float z1, float h)
{
	float dx = x - v_origin[0], dy = y - v_origin[1];
	const float l = sqrtf(dx * dx + dy * dy);
	if (l < 1.0f)
	{
		dx = 1.0f;
		dy = 0.0f;
	}
	else
	{
		dx /= l;
		dy /= l;
	}
	const float sx = -dy * h, sy = dx * h;
	Vtx(0, 1, x - sx, y - sy, z0);
	Vtx(1, 1, x + sx, y + sy, z0);
	Vtx(1, 0, x + sx, y + sy, z1);
	Vtx(0, 0, x - sx, y - sy, z1);
}

// A glow facing the eye, half its side h.
void Billboard(float x, float y, float z, float h)
{
	Vector f, r, u;
	AngleVectors(v_angles, f, r, u);
	Vtx(0, 0, x - r[0] * h + u[0] * h, y - r[1] * h + u[1] * h, z - r[2] * h + u[2] * h);
	Vtx(1, 0, x + r[0] * h + u[0] * h, y + r[1] * h + u[1] * h, z + r[2] * h + u[2] * h);
	Vtx(1, 1, x + r[0] * h - u[0] * h, y + r[1] * h - u[1] * h, z + r[2] * h - u[2] * h);
	Vtx(0, 1, x - r[0] * h - u[0] * h, y - r[1] * h - u[1] * h, z - r[2] * h - u[2] * h);
}

bool Use(int handle, int frame, int mode)
{
	struct model_s* spr = SpriteModel(handle);
	if (!spr || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, frame))
		return false;
	gEngfuncs.pTriAPI->RenderMode(mode);
	return true;
}

// One strike's warning: the dark under the ring, the ring, its dashes, the closing ring, the chevrons, the sweep, the fill, the targeting beam.
void DrawWarning(int i, float now)
{
	const Strike& s = s_fx.strikes[i];
	const Ground& g = GroundOf(i);
	const float a = RingAlpha(s, now), warn = Warning(s, now) ? 1.0f : 0.0f;
	// the dark band, blended
	if (Use(s_iShade, 0, kRenderTransAlpha))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		gEngfuncs.pTriAPI->Color4f(0, 0, 0, 0.5f * a);
		RingStrip(s.x, s.y, s.ring, RING_W * 2.2f, g.ring, s.z, 0, 1, 1.0f);
		if (warn > 0)
			RingStrip(s.x, s.y, s.ring * DASH_AT, 10.0f * 2.2f, g.dash, s.z, DashTurn(s, now), 24, 0.5f);
		gEngfuncs.pTriAPI->End();
	}
	if (Use(s_iAdd, FR_FILL, kRenderTransAdd) && warn > 0)
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(RING_RED, 30.0f * a);
		Flat(s.x, s.y, s.z + LIFT + 2.0f, s.ring);
		gEngfuncs.pTriAPI->End();
	}
	if (Use(s_iAdd, FR_BAND, kRenderTransAdd))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(RING_RED, 115.0f * a);
		RingStrip(s.x, s.y, s.ring, RING_W, g.ring, s.z, 0, 1, 1.0f);
		Colour(RING_HOT, 245.0f * a);
		RingStrip(s.x, s.y, s.ring, LINE_W, g.ring, s.z, 0, 1, 1.0f);
		if (warn > 0)
		{
			Colour(RING_RED, 215.0f);
			RingStrip(s.x, s.y, s.ring * DASH_AT, 10.0f, g.dash, s.z, DashTurn(s, now), 24, 0.5f);
			// the ring that closes on the edge as the seconds run out
			Colour(RING_RED, 115.0f);
			RingStrip(s.x, s.y, ClosingRadius(s, now), 12.0f, nullptr, s.z + 4.0f, -DashTurn(s, now) * 1.6f, 48, 0.3f);
			// the sweep: a line from the middle to the ring
			const float sw = SweepAngle(s, now) * 0.017453293f, ex = s.x + cosf(sw) * s.ring, ey = s.y + sinf(sw) * s.ring;
			const float nx = -sinf(sw) * 4.0f, ny = cosf(sw) * 4.0f, ez = g.ring[(int)(SweepAngle(s, now) / 360.0f * RING_SEGS) % RING_SEGS];
			Colour(RING_RED, 150.0f);
			Vtx(0, 0, s.x - nx, s.y - ny, s.z + LIFT);
			Vtx(0, 1, s.x + nx, s.y + ny, s.z + LIFT);
			Vtx(1, 1, ex + nx, ey + ny, ez + LIFT);
			Vtx(1, 0, ex - nx, ey - ny, ez + LIFT);
			// the chevrons: four, pointing out, turning slowly
			for (int k = 0; k < 4; k++)
			{
				const float ca = k * 1.5707963f + (now - s.at) * 0.4f, r0 = s.ring + 50.0f, r1 = s.ring + 130.0f;
				for (int side = -1; side <= 1; side += 2)
				{
					const float cb = ca + side * 0.07f;
					const float x0 = s.x + cosf(ca) * r1, y0 = s.y + sinf(ca) * r1, x1 = s.x + cosf(cb) * r0, y1 = s.y + sinf(cb) * r0;
					const float ddx = x1 - x0, ddy = y1 - y0, dl = sqrtf(ddx * ddx + ddy * ddy) > 1 ? sqrtf(ddx * ddx + ddy * ddy) : 1;
					const float px = -ddy / dl * 4.0f, py = ddx / dl * 4.0f;
					const float z0 = GroundZ(x0, y0, s.z) + LIFT + 2.0f, z1 = GroundZ(x1, y1, s.z) + LIFT + 2.0f;
					Colour(RING_HOT, 230.0f * a);
					Vtx(0, 0, x0 - px, y0 - py, z0);
					Vtx(0, 1, x0 + px, y0 + py, z0);
					Vtx(1, 1, x1 + px, y1 + py, z1);
					Vtx(1, 0, x1 - px, y1 - py, z1);
				}
			}
		}
		gEngfuncs.pTriAPI->End();
	}
	if (warn > 0 && Use(s_iAdd, FR_BEAM, kRenderTransAdd))
	{
		// the thin red beam standing at the middle
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(RING_RED, 110.0f);
		Pillar(s.x, s.y, s.z, s.z + TARGET_TOP, 22.0f);
		Colour(RING_HOT, 240.0f);
		Pillar(s.x, s.y, s.z, s.z + TARGET_TOP, 6.0f);
		gEngfuncs.pTriAPI->End();
	}
	if (warn > 0 && Use(s_iAdd, FR_GLOW, kRenderTransAdd))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(RING_RED, 230.0f * a);
		Flat(s.x, s.y, s.z + LIFT + 3.0f, 120.0f);
		gEngfuncs.pTriAPI->End();
	}
}

// One beam: its fall and fade, the flash, the shock ring, the embers.
void DrawBeam(const Beam& b, float now)
{
	const float age = now - b.at;
	const BeamShape sh = BeamAt(age);
	if (sh.alpha > 0.0f && Use(s_iAdd, FR_BEAM, kRenderTransAdd))
	{
		const float head = b.top - (b.top - b.z) * sh.head;
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(BEAM_HALO, 100.0f * sh.alpha);
		Pillar(b.x, b.y, head, b.top, BEAM_HALO_W * sh.width * 0.5f);
		Colour(BEAM_MID, 225.0f * sh.alpha);
		Pillar(b.x, b.y, head, b.top, BEAM_MID_W * sh.width * 0.5f);
		Colour(BEAM_CORE, 255.0f * sh.alpha);
		Pillar(b.x, b.y, head, b.top, BEAM_CORE_W * sh.width * 0.5f);
		gEngfuncs.pTriAPI->End();
	}
	const float fl = FlashAlpha(age), em = EmberAlpha(age);
	if ((fl > 0.0f || em > 0.0f) && Use(s_iAdd, FR_GLOW, kRenderTransAdd))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		if (fl > 0.0f)
		{
			Colour(RING_RED, 240.0f * fl);
			Billboard(b.x, b.y, b.z + 30.0f, 380.0f);
			Colour(BEAM_CORE, 255.0f * fl);
			Billboard(b.x, b.y, b.z + 30.0f, 140.0f);
		}
		if (em > 0.0f)
		{
			Colour(BEAM_HALO, 255.0f * em);
			Flat(b.x, b.y, b.z + 4.0f, 110.0f);
		}
		gEngfuncs.pTriAPI->End();
	}
	const float sa = ShockAlpha(age);
	if (sa > 0.0f && Use(s_iAdd, FR_BAND, kRenderTransAdd))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(RING_HOT, 255.0f * sa);
		RingStrip(b.x, b.y, ShockRadius(age, b.blast) + 9.0f, 18.0f, nullptr, b.z + 2.0f, 0, 1, 1.0f);
		gEngfuncs.pTriAPI->End();
	}
}

void DrawPreview(float now)
{
	if (!s_bPreview || s_pvRing <= 0.0f)
		return;
	const Rgb red = RING_RED; // the commander's preview: the Lance's red, dashed and fainter than a strike's ring
	if (Use(s_iShade, 0, kRenderTransAlpha))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		gEngfuncs.pTriAPI->Color4f(0, 0, 0, 0.35f);
		RingStrip(s_pv[0], s_pv[1], s_pvRing, 20.0f, nullptr, s_pv[2] + 4.0f, 0, 1, 1.0f);
		gEngfuncs.pTriAPI->End();
	}
	if (Use(s_iAdd, FR_BAND, kRenderTransAdd))
	{
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour(red, 170.0f);
		RingStrip(s_pv[0], s_pv[1], s_pvRing, 10.0f, nullptr, s_pv[2] + 4.0f, fmodf(now * 20.0f, 360.0f), 32, 0.6f);
		gEngfuncs.pTriAPI->End();
	}
}

// ---- the HUD: the banner for a player inside a ring, the pings' dots ----------------------------------------------------------------

struct EngineCanvas : h9st::Canvas
{
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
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

void DrawBanner(h9st::Painter& pt, float left, float now)
{
	const int W = ScreenWidth, H = ScreenHeight;
	const int s = H >= 1000 ? 4 : (H >= 700 ? 3 : 2);
	const int bw = W * 44 / 100, bh = 7 * s * 2 + 10 * s, x = (W - bw) / 2, y = H * 18 / 100;
	const bool blink = ((int)(now * (left < 2.0f ? 8.0f : 4.0f))) % 2 == 0;
	pt.Fill(x, y, bw, bh, {120, 12, 8}, blink ? 200 : 160);
	pt.Fill(x, y, bw, s, RING_HOT, 255);
	pt.Fill(x, y + bh - s, bw, s, RING_HOT, 255);
	char line[48];
	snprintf(line, sizeof(line), "ORBITAL STRIKE  %.1f", left);
	pt.Text(W / 2, y + 3 * s + 7 * s / 2, line, s, {255, 190, 184}, 255);
	pt.Text(W / 2, y + bh - 3 * s - 7 * (s - 1) / 2, "LEAVE THE RED RING", s - 1, RING_HOT, 255);
}

void DrawPings(h9st::Painter& pt, float now)
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (!local)
		return;
	const int s = ScreenHeight >= 1000 ? 3 : 2;
	for (int i = 0; i < MAX_PINGS; i++)
	{
		const Ping& p = s_fx.pings[i];
		if (!p.have)
			continue;
		const float age = now - p.at, a = PingAlpha(age);
		if (a <= 0.0f)
			continue;
		float at[3] = {p.x, p.y, p.z + 48.0f}, scr[3];
		if (0 != gEngfuncs.pTriAPI->WorldToScreen(at, scr))
			continue;
		const int sx = (int)((1.0f + scr[0]) * 0.5f * ScreenWidth), sy = (int)((1.0f - scr[1]) * 0.5f * ScreenHeight);
		if (sx < -32 || sy < -32 || sx > ScreenWidth + 32 || sy > ScreenHeight + 32)
			continue;
		float pa;
		const float t = PingPulse(age, pa);
		if (pa > 0.0f)
			pt.Ring((float)sx, (float)sy, 6.0f * s + t * 30.0f * s, (float)s, PING_COL, (int)(220 * pa));
		pt.Diamond((float)sx, (float)sy, 5.0f * s + 2, pt.look.dark, (int)(200 * a));
		pt.Diamond((float)sx, (float)sy, 5.0f * s, PING_COL, (int)(255 * a));
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		if (p.player >= 1 && p.player <= MAX_PLAYERS)
			gEngfuncs.pfnGetPlayerInfo(p.player, &info);
		char word[48];
		const float dx = p.x - local->origin[0], dy = p.y - local->origin[1];
		snprintf(word, sizeof(word), "%s %d", info.name && info.name[0] ? info.name : "PING", (int)sqrtf(dx * dx + dy * dy));
		for (char* c = word; *c; c++)
			if (*c >= 'a' && *c <= 'z')
				*c = (char)(*c - 'a' + 'A');
		pt.Text(sx, sy + 9 * s, word, s > 1 ? s - 1 : 1, PING_COL, (int)(255 * a));
	}
}

class CHudH9StFx : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_iAdd = s_iShade = 0;
		s_flSprTry = 0;
		return true;
	}
	void InitHUDData() override { s_level[0] = 0; }
	void Think() override
	{
		CheckLevel();
		const float now = Now();
		const bool active = H9Strategy_Active();
		if (active && (!s_bWasActive || (s_iHellos == 1 && now > s_flHelloAt + HELLO_AGAIN)))
		{
			gEngfuncs.pfnServerCmd("st_lance_hello 1");
			s_iHellos++;
			s_flHelloAt = now;
		}
		s_bWasActive = active;
		Expire(s_fx, now);
	}
	bool Draw(float flTime) override
	{
		CheckLevel();
		if (TSHud_NoHud() || gHUD.m_iIntermission)
			return true;
		const float now = Now();
		h9st::Painter pt(s_Canvas, h9st::Look());
		DrawPings(pt, now);
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		float left = 0.0f;
		if (local && DangerAt(s_fx, local->origin[0], local->origin[1], now, DANGER_MARGIN, left) >= 0)
			DrawBanner(pt, left, now);
		return true;
	}
};
CHudH9StFx s_Hud;
} // namespace

void H9StFx_DrawWorld()
{
	if (!s_bInited)
		return;
	CheckLevel();
	bool any = s_bPreview;
	for (int i = 0; i < MAX_STRIKES && !any; i++)
		any = s_fx.strikes[i].have;
	for (int i = 0; i < MAX_BEAMS && !any; i++)
		any = s_fx.beams[i].have;
	if (!any)
		return;
	EnsureSprites();
	const float now = Now();
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	for (int i = 0; i < MAX_STRIKES; i++)
		if (s_fx.strikes[i].have)
			DrawWarning(i, now);
	for (int i = 0; i < MAX_BEAMS; i++)
		if (s_fx.beams[i].have)
			DrawBeam(s_fx.beams[i], now);
	DrawPreview(now);
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
}

const h9fx::Fx& H9StFx_Get()
{
	return s_fx;
}

void H9StFx_Preview(bool on, float x, float y, float z, float ring)
{
	s_bPreview = on;
	s_pv[0] = x;
	s_pv[1] = y;
	s_pv[2] = z;
	s_pvRing = ring;
}

void H9StFx_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	Clear(s_fx);
	gEngfuncs.pfnHookUserMsg("H9StLance", MsgLance);
	gEngfuncs.pfnHookUserMsg("H9StPing", MsgPing);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 Strategy: the Orbital Lance and the pings ---------------------------------------------------------------------------------

// CHud::VidInit calls this (hud.cpp): the H9 elements are not on its list.
void H9StFx_VidInit()
{
	s_Hud.VidInit();
}
