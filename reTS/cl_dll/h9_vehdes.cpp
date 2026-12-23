// ---- H9 Strategy: the vehicle designer's window in the game (h9_vehdes.h) -------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_cmdui_engine.h"
#include "h9_strategy_calc.h" // KeyChar
#include "h9_strategy_hud.h"
#include "h9_vehdes.h"
#include "h9_vehdes_pics.h"

#include <stdio.h>
#include <string.h>

extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up
void IN_GetMousePos(int* mx, int* my);
int H9Render_MakeUiTexture(const char* name, int width, int height, const void* rgba); // h9_hands.cpp

namespace
{
using namespace h9vehdes;

bool ReadModel(const char* path, std::vector<uint8_t>& out)
{
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile((char*)path, 5, &len);
	if (!data || len <= 0)
		return false;
	out.assign(data, data + len);
	gEngfuncs.COM_FreeFile(data);
	return true;
}
int UploadPic(cmdui::Ui&, const char* name, int w, int h, const uint8_t* rgba)
{
	return H9Render_MakeUiTexture(name, w, h, rgba);
}

Model s_m;
PicSet s_pics(ReadModel, UploadPic);
bool s_bUp, s_bWasUp, s_bShift;
int s_iGen = -1, s_iPrevButtons;
float s_flSent = -10.0f; // the last button's command: a double click orders one vehicle
char s_level[64];
// the boxes of the last drawn frame answer the clicks
Box s_box[128];
int s_nBox;

// every model the server named as a vehicle's, for H9Veh_NoteEntity
struct Known
{
	char path[PATH];
	int type;
	bool missing; // not in this game's folder: the stock one is drawn
};
Known s_known[48];
int s_nKnown;

void NoteLook(const void* buf, int size)
{
	Reader r(buf, size);
	r.Byte();
	if (r.Byte() != G_LOOK)
		return;
	r.Byte(), r.Byte();
	Known k;
	k.type = r.Byte();
	char name[NAME];
	r.Str(name, sizeof(name)), r.Str(k.path, sizeof(k.path));
	if (r.bad || !k.path[0])
		return;
	for (int i = 0; i < s_nKnown; i++)
		if (0 == stricmp(s_known[i].path, k.path))
			return;
	if (s_nKnown >= (int)(sizeof(s_known) / sizeof(s_known[0])))
		return;
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile(k.path, 5, &len);
	k.missing = !data;
	if (data)
		gEngfuncs.COM_FreeFile(data);
	s_known[s_nKnown++] = k;
}

Hit HitAt(int x, int y)
{
	for (int i = s_nBox - 1; i >= 0; i--)
		if (x >= s_box[i].x && x < s_box[i].x + s_box[i].w && y >= s_box[i].y && y < s_box[i].y + s_box[i].h)
			return s_box[i].hit;
	return Hit();
}

void Close(bool tell)
{
	if (!s_bUp)
		return;
	s_bUp = false;
	s_m.mode = M_DESIGN;
	s_m.hover = Hit();
	if (tell)
		gEngfuncs.pfnServerCmd("st_des_do close\n");
}

void Send(const char* what, bool named)
{
	const float now = gEngfuncs.GetClientTime();
	if (now >= s_flSent && now - s_flSent < 0.4f)
		return;
	s_flSent = now;
	char cmd[192];
	int n = snprintf(cmd, sizeof(cmd), "st_des_do %s", what);
	for (int i = 0; i < CELLS; i++)
		n += snprintf(cmd + n, sizeof(cmd) - n, " %d", s_m.d[i]);
	if (named)
		n += snprintf(cmd + n, sizeof(cmd) - n, " \"%s\"", s_m.name);
	snprintf(cmd + n, sizeof(cmd) - n, "\n");
	gEngfuncs.pfnServerCmd(cmd);
}

// A name goes into a quoted argument and a file's line: letters, figures, and what is plain in both.
int NameChar(int c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' || c == '\'' ? c : 0;
}

void Do(const Hit& h)
{
	char head[96], tip[96];
	const bool refit = (s_m.t.flags & S_REFIT) != 0;
	switch (h.kind)
	{
	case HIT_NONE:
	case HIT_WINDOW:
		return;
	case HIT_CLOSE:
		if (s_m.mode != M_DESIGN)
			s_m.mode = M_DESIGN;
		else
			Close(true);
		break;
	case HIT_ORDER:
	case HIT_REFIT:
	{
		if (Judge(s_m.t, s_m.d, head, sizeof(head), tip, sizeof(tip)) != V_OK)
		{
			PlaySound("common/wpn_denyselect.wav", 0.6f);
			return;
		}
		Send(h.kind == HIT_ORDER && !refit ? "order" : "refit", false);
		break;
	}
	case HIT_SAVE:
	{
		if (!(s_m.t.flags & S_COMMANDER) || refit)
			return;
		if (s_m.mode != M_NAME)
		{
			const Verdict v = Judge(s_m.t, s_m.d, head, sizeof(head), tip, sizeof(tip));
			if (Exact(s_m.t, s_m.d) || (v != V_OK && v != V_RESEARCH))
			{
				PlaySound("common/wpn_denyselect.wav", 0.6f);
				return;
			}
			s_m.mode = M_NAME;
			s_m.name[0] = 0;
			break;
		}
		size_t n = strlen(s_m.name);
		while (n > 0 && s_m.name[n - 1] == ' ')
			s_m.name[--n] = 0;
		if (!n)
			return;
		Send("save", true);
		s_m.mode = M_DESIGN;
		break;
	}
	case HIT_DELETE:
	{
		const LibRow* l = Exact(s_m.t, s_m.d);
		if (!(s_m.t.flags & S_COMMANDER) || refit || !l || !l->saved)
			return;
		if (!s_m.deleteAsked)
		{
			s_m.deleteAsked = true;
			break;
		}
		s_m.deleteAsked = false;
		Send("delete", false);
		break;
	}
	case HIT_LOAD:
		if (s_m.t.numLib <= 0)
			return;
		Act(s_m, h);
		break;
	default:
		if (!Act(s_m, h))
			return;
		s_m.said[0] = 0;
		break;
	}
	PlaySound("common/wpn_moveselect.wav", 0.5f);
}

void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (0 == strcmp(level ? level : "", s_level))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level ? level : "");
	s_bUp = false;
	s_m = Model();
	s_pics.Clear();
	s_nKnown = 0;
	s_flSent = -10.0f;
}

class CHudH9VehDes : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_pics.Clear();
		return true;
	}
	void InitHUDData() override { Close(false); }
	void Think() override
	{
		CheckLevel();
		if (s_bUp && (gHUD.m_iIntermission || !H9Strategy_OnMap()))
			Close(false);
		if (s_bUp == s_bWasUp)
			return;
		s_bWasUp = s_bUp;
		s_nBox = 0;
		if (gViewPort)
			gViewPort->UpdateCursorState();
		PlaySound(s_bUp ? "common/wpn_hudon.wav" : "common/wpn_hudoff.wav", 0.5f);
	}
	bool Draw(float) override
	{
		if (!s_bUp || (gViewPort && gViewPort->IsScoreBoardVisible()))
			return true;
		if (s_iGen != H9CmdUi_Generation())
		{
			s_iGen = H9CmdUi_Generation();
			s_pics.Clear(); // the textures went with the level
		}
		cmdui::Ui& ui = H9CmdUi_Frame();
		const float base = ScreenHeight / 1080.0f, user = base > 0 ? ui.Scale() / base : 1.0f, fit = FitScale(ScreenWidth, ScreenHeight, user);
		if (fit < user)
			ui.Begin(fit, ui.Now());
		const h9st::Model& radar = H9Strategy_Model();
		if (s_m.t.side == 1 || s_m.t.side == 2)
			snprintf(s_m.sideName, sizeof(s_m.sideName), "%s", radar.sideName[s_m.t.side]);
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_m.hover = g_iVisibleMouse ? HitAt(mx, my) : Hit();
		Painter p(ui, s_pics);
		p.Draw(s_m);
		s_nBox = p.numBox;
		memcpy(s_box, p.box, sizeof(Box) * s_nBox);
		s_pics.Pump(ui);
		return true;
	}
};
CHudH9VehDes s_Hud;
} // namespace

void H9VehDes_Init()
{
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

int H9VehDes_LookType(const char* model, bool* missing)
{
	for (int i = 0; model && i < s_nKnown; i++)
		if (0 == stricmp(s_known[i].path, model))
		{
			if (missing)
				*missing = s_known[i].missing;
			return s_known[i].type;
		}
	return 0;
}

bool H9VehDes_IsUp()
{
	return s_bUp;
}

bool H9VehDes_Msg(int op, const void* buf, int size)
{
	CheckLevel();
	switch (op)
	{
	case OP_PART:
		NoteLook(buf, size);
		ParsePart(s_m.t, buf, size);
		return true;
	case OP_LIB:
		// the list starts again with its row 0
		if (size > 1 && ((const uint8_t*)buf)[1] == 0)
			s_m.t.numLib = 0;
		ParseLib(s_m.t, buf, size);
		return true;
	case OP_STATE:
	{
		Data was = s_m.t;
		bool open = false;
		uint8_t d[CELLS];
		if (!ParseState(s_m.t, buf, size, open, d))
		{
			s_m.t = was;
			return true;
		}
		if (!open)
			return true;
		s_m.mode = M_DESIGN;
		s_m.said[0] = 0;
		s_m.slot = 0;
		PutDesign(s_m, d);
		s_bUp = H9CmdUi_On() && ChassisOf(s_m.t, s_m.d) != nullptr;
		s_iPrevButtons = 3; // a button held as it opened is not its click
		return true;
	}
	case OP_SAID:
	{
		Reader r(buf, size);
		r.Byte();
		const int how = r.Byte();
		char say[sizeof(s_m.said)];
		r.Str(say, sizeof(say));
		if (r.bad)
			return true;
		s_m.saidGood = how != 0;
		snprintf(s_m.said, sizeof(s_m.said), "%s", say);
		if (how == 2)
			Close(false);
		return true;
	}
	}
	return false;
}

void H9VehDes_HandleMouse(int buttons)
{
	const int pressed = buttons & ~s_iPrevButtons;
	s_iPrevButtons = buttons;
	if (!s_bUp || !(pressed & 1))
		return;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const Hit h = HitAt(mx, my);
	if (s_m.mode == M_NAME && h.kind != HIT_SAVE && h.kind != HIT_CLOSE)
		return; // the name first
	Do(h);
}

bool H9VehDes_KeyInput(bool down, int keynum)
{
	if (keynum == K_SHIFT)
	{
		s_bShift = down;
		return false;
	}
	if (!s_bUp || gEngfuncs.Con_IsVisible() || keynum == '`' || keynum == '~' || (keynum >= K_F1 && keynum <= K_F12))
		return false;
	if (keynum >= K_MOUSE1 && keynum <= K_MOUSE5)
		return false; // the mouse goes by HandleMouse
	if (!down)
		return false; // a key held as it opened is let go in the game as well
	auto hit = [](int kind, int index = 0) {
		Hit h;
		h.kind = kind, h.index = index;
		Do(h);
	};
	if (s_m.mode == M_NAME)
	{
		const size_t n = strlen(s_m.name);
		if (keynum == K_ESCAPE)
			hit(HIT_CLOSE);
		else if (keynum == K_ENTER || keynum == K_KP_ENTER)
			hit(HIT_SAVE);
		else if (keynum == K_BACKSPACE)
		{
			if (n)
				s_m.name[n - 1] = 0;
		}
		else if (const int c = NameChar(keynum == K_SPACE ? ' ' : h9st::KeyChar(keynum, s_bShift)))
			if (n < sizeof(s_m.name) - 1 && (n || c != ' '))
				s_m.name[n] = (char)c, s_m.name[n + 1] = 0;
		return true;
	}
	switch (keynum)
	{
	case K_ESCAPE:
		hit(HIT_CLOSE);
		break;
	case K_ENTER:
	case K_KP_ENTER:
		hit((s_m.t.flags & S_REFIT) ? HIT_REFIT : HIT_ORDER);
		break;
	case K_TAB:
		NextSlot(s_m);
		break;
	case 'l':
		hit(HIT_LOAD);
		break;
	case 's':
		hit(HIT_SAVE);
		break;
	case 'f':
		hit(HIT_REFIT);
		break;
	case 'x':
		hit(HIT_DELETE);
		break;
	case '=':
	case '+':
	case K_KP_PLUS:
		hit(HIT_PLUS, s_m.facing);
		break;
	case '-':
	case K_KP_MINUS:
		hit(HIT_MINUS, s_m.facing);
		break;
	case K_UPARROW:
	case K_DOWNARROW:
	{
		// the chassis above or below
		int i = s_m.d[D_CHASSIS];
		for (int k = 0; k < MAX_CHASSIS; k++)
		{
			i += keynum == K_UPARROW ? -1 : 1;
			i = i < 1 ? MAX_CHASSIS - 1 : (i >= MAX_CHASSIS ? 1 : i);
			if (s_m.t.chassis[i].have)
				break;
		}
		hit(HIT_CHASSIS, i);
		break;
	}
	case K_LEFTARROW:
	case K_RIGHTARROW:
		s_m.facing = (s_m.facing + (keynum == K_LEFTARROW ? 2 : 1)) % 3;
		break;
	}
	return true;
}
// ---- end H9 vehicle designer in the game ----------------------------------------------------------------------------------------------------------

// CHud::VidInit calls this (hud.cpp): the H9 elements are not on its list.
void H9VehDes_VidInit()
{
	s_Hud.VidInit();
}
