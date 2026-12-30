// ---- H9 radar of Roleplay and Adventure ------------------------------------------------------------------------------------------------------
// At the top left of the screen: the map round the player by the level he is on, and whom the server's ARP_H9Radar lets him see (docs\ARP_RADAR.txt).
// It is there only while that feed comes, so never with Legacy Roleplay, in a match or in Strategy (which has its own, h9_strategy_hud.cpp), and only in the
// new look (h9_customvgui, cl_h9_vgui, cl_h9_arp_ui). A window of h9_windows.cpp ("radar"): the mouse moves it, and what is in its corner makes room.
//
//   h9_arp_radar 1, h9_arp_radar_size 20 (percent of the screen's height, less of a small screen), h9_arp_radar_range 1500 (units to the rim), h9_arp_radar_rotate 1
//   gfx/overviews/<map>.spr and .txt: the map's picture; <map>.lvl and <map>_l0.spr up: a picture a level (tools\radar_maker, make --floors)
#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "ts_hud.h" // TSHud_NoHud
#include "h9_arpinv.h"
#include "h9_arpradar.h"
#include "h9_arpradar_v2.h"
#include "h9_cmdui_engine.h"
#include "h9_windows.h"

namespace
{
using namespace h9arpr;

cvar_t *s_cvOn, *s_cvSize, *s_cvRange, *s_cvRotate;
Feed s_feed;
Levels s_levels;
Shown s_shown;
h9st::Overview s_ov;
char s_base[64];                 // the map's name
int s_spr[1 + LEVELS_MAX];       // the one picture, then the levels'; 0 not asked for, -1 there is none
int s_win = -1;
struct { float at; bool own; int x, y, side; } s_box = {-10.0f, false, 0, 0, 0}; // where it was drawn last; own: in its own corner

float Value(cvar_t* c, float dflt) { return c ? c->value : dflt; }

void SetSize(float percent)
{
	char value[16];
	snprintf(value, sizeof(value), "%.1f", percent);
	gEngfuncs.Cvar_Set("h9_arp_radar_size", value);
}

unsigned char* File(const char* path, int& len)
{
	len = 0;
	return gEngfuncs.COM_LoadFile(const_cast<char*>(path), 5, &len);
}

// The map's files, looked for once a map
void Level()
{
	const char* name = gEngfuncs.pfnGetLevelName();
	const char* slash = name ? strrchr(name, '/') : nullptr;
	char base[64];
	snprintf(base, sizeof(base), "%s", slash ? slash + 1 : (name ? name : ""));
	if (char* dot = strrchr(base, '.'))
		*dot = 0;
	if (!strcmp(base, s_base))
		return;
	strcpy(s_base, base);
	memset(s_spr, 0, sizeof(s_spr));
	s_levels.Clear();
	s_shown.Clear();
	s_ov = h9st::Overview();
	if (!base[0])
		return;

	char path[128], text[512];
	int len;
	snprintf(path, sizeof(path), "gfx/overviews/%s.txt", base);
	unsigned char* p = File(path, len);
	if (!p)
		return;
	const int n = len < (int)sizeof(text) - 1 ? len : (int)sizeof(text) - 1;
	memcpy(text, p, n);
	text[n] = 0;
	gEngfuncs.COM_FreeFile(p);
	s_ov.edge = h9st::OverviewEdge(text);
	s_ov.have = s_ov.edge > 0.0f;
	h9st::OverviewCentre(text, s_ov.cx, s_ov.cy);

	snprintf(path, sizeof(path), "gfx/overviews/%s.lvl", base);
	if ((p = File(path, len)) != nullptr)
	{
		if (!s_levels.Load(p, len))
			gEngfuncs.Con_Printf("%s cannot be read: the radar shows the map's one picture.\n", path);
		gEngfuncs.COM_FreeFile(p);
	}
}

// The picture of a level (-1 the map's one): loaded when it is first wanted
struct model_s* Picture(int level)
{
	int& h = s_spr[1 + level];
	if (!h)
	{
		char path[128];
		if (level < 0)
			snprintf(path, sizeof(path), "gfx/overviews/%s.spr", s_base);
		else
			snprintf(path, sizeof(path), "gfx/overviews/%s_l%d.spr", s_base, level);
		int len;
		unsigned char* p = File(path, len);
		h = -1;
		if (p)
		{
			gEngfuncs.COM_FreeFile(p);
			const int spr = SPR_Load(path);
			if (spr > 0)
				h = spr;
		}
	}
	return h > 0 ? const_cast<struct model_s*>(gEngfuncs.GetSpritePointer(h)) : nullptr;
}

// A picture laid in the disc: a fan of triangles whose corners take the texture at the world's points under them
bool Map(int level, const h9st::RadarBox& b, const h9st::View& v, float alpha)
{
	struct model_s* spr = s_ov.have && alpha > 0.0f ? Picture(level) : nullptr;
	if (!spr && level >= 0 && s_ov.have && alpha > 0.0f)
		spr = Picture(-1);
	if (!spr || 0 == gEngfuncs.pTriAPI->SpriteTexture(spr, 0))
		return false;
	const int SEGS = 48;
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->RenderMode(kRenderTransTexture);
	gEngfuncs.pTriAPI->Begin(TRI_TRIANGLE_FAN);
	auto put = [&](float px, float py) {
		float wx, wy, u, t;
		h9st::FromRadar(v, b, px, py, wx, wy);
		h9st::OverviewUV(s_ov, wx, wy, u, t);
		gEngfuncs.pTriAPI->Color4f(1.0f, 1.0f, 1.0f, alpha);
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

// The players the engine has this frame, where it has them: twice a second is a jumpy arrow
void Live(Feed& f, const cl_entity_t* local)
{
	for (int i = 0; i < f.n; i++)
	{
		Blip& b = f.blips[i];
		if (b.player < 1 || b.player > MAX_PLAYERS || b.player == local->index)
			continue;
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(b.player);
		if (!e || !e->player || e->curstate.messagenum != local->curstate.messagenum)
			continue;
		b.x = e->origin[0];
		b.y = e->origin[1];
		b.z = e->origin[2];
		b.yaw = e->angles[1];
	}
}

int __MsgFunc_H9Radar(const char*, int size, void* buf)
{
	s_feed.Apply((const unsigned char*)buf, size, gEngfuncs.GetClientTime());
	return 1;
}

class CHudH9ArpRadar : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool Draw(float) override
	{
		const float now = gEngfuncs.GetClientTime();
		if (!H9ArpRadar_Wanted() || !s_feed.Live(now) || gHUD.m_iIntermission || TSHud_NoHud() || TSHud_PlayerPartsHidden() || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL))
			return true;
		if (gHUD.m_TSBuyMenu.IsUp())
			return true;
		const cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		if (!local)
			return true;
		Level();

		int side = Side(ScreenWidth, ScreenHeight, Value(s_cvSize, 0)), wish = side;
		const bool sizing = H9Win_Size(s_win, Corner(side), wish);
		if (sizing && wish != side)
		{
			SetSize(SizeFor(ScreenWidth, ScreenHeight, wish));
			side = Side(ScreenWidth, ScreenHeight, Value(s_cvSize, 0));
		}
		int x = MARGIN, y = MARGIN;
		H9Win_Show(s_win, side, side, x, y);
		s_box = {now, !H9Win_Placed(s_win), x, y, side};
		h9st::RadarBox box, inner;
		box.radius = side / 2;
		box.cx = x + side / 2;
		box.cy = y + side / 2;

		Vector angles;
		gEngfuncs.GetViewAngles((float*)angles);
		h9st::View v;
		v.ox = local->origin[0];
		v.oy = local->origin[1];
		v.yaw = angles[1];
		v.range = (float)RangeOf(Value(s_cvRange, 0));
		v.rotate = Value(s_cvRotate, 1) != 0.0f;

		if (s_levels.count)
		{
			float u, t;
			h9st::OverviewUV(s_ov, v.ox, v.oy, u, t);
			s_shown.See(s_levels.At(u, t, local->origin[2] - 36.0f), now);
		}
		static Feed live;
		live = s_feed;
		Live(live, local);

		cmdui::Ui& ui = H9CmdUi_ArpFrame();
		v2::Back(ui, box, inner);
		const float mix = s_shown.Mix(now);
		if (mix < 1.0f)
			Map(s_shown.was, inner, v, 0.95f);
		Map(s_shown.level, inner, v, 0.95f * mix);
		v2::Front(ui, box, inner, v, live, local->origin[2]);
		if (H9Win_On() && H9Win_MouseFree())
			v2::SizeCorner(ui, box, sizing);
		return true;
	}
};
CHudH9ArpRadar s_Hud;

// h9_arp_radar_toggle: M, HUD options
void CmdToggle()
{
	const bool off = Value(s_cvOn, 1) == 0.0f;
	gEngfuncs.Cvar_Set("h9_arp_radar", off ? "1" : "0");
	gEngfuncs.Con_Printf("The radar is %s.\n", off ? "on" : "off");
}

// h9_arp_radar_scale up|down|reset
void CmdScale()
{
	const char* how = gEngfuncs.Cmd_Argc() > 1 ? gEngfuncs.Cmd_Argv(1) : "";
	const int dir = !strcmp(how, "up") ? 1 : (!strcmp(how, "down") ? -1 : 0);
	if (!dir && strcmp(how, "reset"))
	{
		gEngfuncs.Con_Printf("h9_arp_radar_scale up|down|reset: the radar larger or smaller, or as it comes. h9_arp_radar_size is %.1f.\n", SizeOf(Value(s_cvSize, 0)));
		return;
	}
	SetSize(SizeStep(Value(s_cvSize, 0), dir));
	gEngfuncs.Con_Printf("h9_arp_radar_size is now %.1f.\n", Value(s_cvSize, 0));
}

// h9_arp_radar_reset: shown, its size, its range, how it turns and its place
void CmdReset()
{
	gEngfuncs.Cvar_Set("h9_arp_radar", "1");
	gEngfuncs.Cvar_Set("h9_arp_radar_size", "20");
	gEngfuncs.Cvar_Set("h9_arp_radar_range", "1500");
	gEngfuncs.Cvar_Set("h9_arp_radar_rotate", "1");
	H9Win_Forget(s_win);
	gEngfuncs.Con_Printf("The radar is as it comes: its size, its range and its place.\n");
}

// h9_arp_radar_menu: M, HUD options, Radar. A server cannot read a cvar of a game's, so the game says whether the radar is on, and the server's menu
// names its first line by it (ARP_H9Menu). A game without this command sends it on to the server, which then only switches the radar.
void CmdMenu()
{
	gEngfuncs.pfnServerCmd(Value(s_cvOn, 1) != 0.0f ? "arp_h9_radarmenu 1" : "arp_h9_radarmenu 0");
}

// Drawn a moment ago in its own corner
bool InCorner()
{
	const float now = gEngfuncs.GetClientTime();
	return s_box.own && now >= s_box.at && now - s_box.at < 0.25f;
}
} // namespace

bool H9ArpRadar_Wanted()
{
	return Value(s_cvOn, 1) != 0.0f && H9ArpUi_On();
}

int H9ArpRadar_BarShift()
{
	return InCorner() ? BarShift(ScreenWidth, s_box.side) : 0;
}

int H9ArpRadar_Under(int x0, int x1)
{
	return InCorner() ? Under(x0, x1, s_box.x, s_box.y, s_box.side) : 0;
}

void H9ArpRadar_Init()
{
	s_cvOn = CVAR_CREATE("h9_arp_radar", "1", FCVAR_ARCHIVE);
	s_cvSize = CVAR_CREATE("h9_arp_radar_size", "20", FCVAR_ARCHIVE);
	s_cvRange = CVAR_CREATE("h9_arp_radar_range", "1500", FCVAR_ARCHIVE);
	s_cvRotate = CVAR_CREATE("h9_arp_radar_rotate", "1", FCVAR_ARCHIVE);
	gEngfuncs.pfnAddCommand("h9_arp_radar_toggle", CmdToggle);
	gEngfuncs.pfnAddCommand("h9_arp_radar_scale", CmdScale);
	gEngfuncs.pfnAddCommand("h9_arp_radar_reset", CmdReset);
	gEngfuncs.pfnAddCommand("h9_arp_radar_menu", CmdMenu);
	gEngfuncs.pfnHookUserMsg("H9Radar", __MsgFunc_H9Radar);
	s_win = H9Win_Add("radar", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9ArpRadar_VidInit()
{
	s_feed.Clear();
	s_base[0] = 0;
	s_box.at = -10.0f;
	Level(); // sprite handles do not live past a map or a new window
}
