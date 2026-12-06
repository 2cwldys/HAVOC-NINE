// ---- MS character screen: the engine's part ---------------------------------------------------------------------------------------
// ms_charsel.h is the outline; the model, the layout and the rules are ms_charsel_calc.h, a figure's draw ms_charsel_figure.cpp. Here:
// the message, the figures' entities and animations, the drawing with FillRGBA and the HUD font (as the inventory window's, so the web
// client compiles it as it is), the cursor, the mouse, the keys and the commands.
//
// Ported from Master Sword Rebirth's client (MSRevive/MasterSwordRebirth, src/game/client/ui/ms/vgui_choosecharacter.cpp; Half-Life
// SDK license, as reTS): CNewCharacterPanel's stages (choose a character; a new one's name, then its class where Classic asked the
// gender and the weapon), its Delete with a question (CChoose_DeleteConfirm, CChoose_DeleteChar), its labels under each figure, its
// Back and Cancel; CRenderChar's figures in front of the view, their states (idle, a fidget after 6 to 60 seconds, highlighted under
// the mouse, inactive) and PlayAttnAnim's return to attention once a played animation is over. Classic's VGUI panels are drawn here
// with the HUD's own fills and font, and its gear items (CHAR_TYPE_ITEMS) are the one gun the server names.

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "entity_types.h"
#include "r_studioint.h"
#include "keydefs.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_theme.h" // the colour the player gives H9's panels
#include "ms_charsel.h"
#include "ms_charsel_calc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern engine_studio_api_t IEngineStudio;
void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate; // inputw32.cpp: the mouse buttons as the last IN_MouseEvent saw them

namespace
{
using namespace mscharsel;
using mscharsel::Rect; // not vgui's (vgui_TeamFortressViewport.h opens its namespace)
using mscharsel::Layout;

const int PROTOCOL = 1;          // _mschar: msscript's MSCHAR_PROTOCOL
const int MSG_MAX = 192;         // bytes a message of the server may have
const float FIG_DIST = 6.0f;     // units in front of the eye a figure stands (Classic's 5, a little past the near plane's 4)
const float FIG_HEIGHT = 72.0f;  // a TS player model's height
const float CHOOSE_DELAY = 0.8f; // seconds the chosen figure plays before the choice goes out
const float TIME_MINIDLE = 6.0f, TIME_MAXIDLE = 60.0f; // Classic's fidget, between these after the last

Model s_md;
Ui s_ui;
cvar_t* s_cvInfo;
bool s_bInited = false;
int s_iPrevButtons = 0;
int s_iIgnoreButtons = 0;

// ---- the figures ---------------------------------------------------------------------------------------------------------------

struct Figure
{
	cl_entity_t ent;
	bool shown;
	char modelPath[96], gunPath[64];
	model_t* gun;
	int hold;
	int anim;
	bool loops;
	float animEnd;
	float nextFidget;
	MSCharSelPose pose;
};
Figure s_fig[SLOTS];

float Now()
{
	return gEngfuncs.GetClientTime();
}

studiohdr_t* Header(const model_t* m)
{
	return (m && m->type == mod_studio) ? (studiohdr_t*)IEngineStudio.Mod_Extradata((model_t*)m) : nullptr;
}

// A sequence by name, -1 when the model has none called that
int FindSequence(studiohdr_t* hdr, const char* name)
{
	if (!hdr)
		return -1;
	const mstudioseqdesc_t* seq = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex);
	for (int i = 0; i < hdr->numseq; i++)
		if (!stricmp(seq[i].label, name))
			return i;
	return -1;
}

// Classic's CRenderChar::PlayAnim and its states: the animation started now, blended from the last for a fifth of a second
void PlayAnim(Figure& f, int anim)
{
	studiohdr_t* hdr = Header(f.ent.model);
	int seq = FindSequence(hdr, AnimName(anim, f.hold));
	if (seq < 0 && anim != ANIM_IDLE)
	{
		anim = ANIM_IDLE;
		seq = FindSequence(hdr, AnimName(ANIM_IDLE, f.hold));
	}
	if (seq < 0)
		seq = FindSequence(hdr, AnimName(ANIM_IDLE, 0));
	if (seq < 0)
		seq = 0;
	const float now = Now();
	if (hdr && seq < hdr->numseq)
	{
		const mstudioseqdesc_t* pseq = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
		const mstudioseqdesc_t* pold = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + (f.ent.curstate.sequence < hdr->numseq ? f.ent.curstate.sequence : 0);
		float oldFrame = (now - f.ent.curstate.animtime) * pold->fps;
		if (pold->numframes > 1)
		{
			if (pold->flags & STUDIO_LOOPING)
				oldFrame -= (int)(oldFrame / (pold->numframes - 1)) * (pold->numframes - 1);
			else if (oldFrame > pold->numframes - 1.001f)
				oldFrame = pold->numframes - 1.001f;
		}
		f.ent.latched.prevsequence = f.ent.curstate.sequence;
		f.ent.latched.prevframe = oldFrame > 0 ? oldFrame : 0;
		f.ent.latched.sequencetime = now;
		f.loops = (pseq->flags & STUDIO_LOOPING) != 0;
		f.animEnd = now + (pseq->fps > 0 && pseq->numframes > 1 ? (pseq->numframes - 1) / pseq->fps : 1.0f);
	}
	f.ent.curstate.sequence = seq;
	f.ent.curstate.animtime = now;
	f.ent.curstate.frame = 0;
	f.ent.curstate.framerate = 1.0f;
	f.anim = anim;
	if (anim == ANIM_IDLE)
		f.nextFidget = now + gEngfuncs.pfnRandomFloat(TIME_MINIDLE, TIME_MAXIDLE);
}

// Classic's PlayAttnAnim: back to attention
void PlayAttnAnim(Figure& f)
{
	PlayAnim(f, ANIM_IDLE);
}

void HideFigures()
{
	for (int i = 0; i < SLOTS; i++)
		s_fig[i].shown = false;
}

// Column i's figure: the model and the gun the server named, loaded by name (a player model is never precached by the server)
void SetFigure(int i, const char* modelName, const char* gunPath, int hold)
{
	Figure& f = s_fig[i];
	char path[96], gun[64];
	if (!PlayerModelPath(modelName, path, sizeof(path)))
	{
		f.shown = false;
		return;
	}
	if (!GunModelPath(gunPath, gun, sizeof(gun)))
		gun[0] = 0;
	const bool same = f.ent.model != nullptr && !strcmp(path, f.modelPath) && !strcmp(gun, f.gunPath) && f.hold == hold;
	f.shown = true;
	if (same)
		return;
	model_t* m = IEngineStudio.Mod_ForName(path, 0);
	if (!Header(m))
	{
		gEngfuncs.Con_DPrintf("ms_charsel: no model %s\n", path);
		f.shown = false;
		f.modelPath[0] = 0;
		return;
	}
	memset(&f.ent, 0, sizeof(f.ent));
	f.ent.model = m;
	f.ent.curstate.rendermode = kRenderNormal;
	f.ent.curstate.renderamt = 255;
	f.ent.curstate.framerate = 1.0f;
	f.ent.curstate.effects = EF_NOINTERP;
	for (int c = 0; c < 4; c++)
		f.ent.curstate.controller[c] = f.ent.latched.prevcontroller[c] = 127;
	f.ent.curstate.blending[0] = f.ent.latched.prevblending[0] = 127;
	f.ent.curstate.blending[1] = f.ent.latched.prevblending[1] = 127;
	snprintf(f.modelPath, sizeof(f.modelPath), "%s", path);
	snprintf(f.gunPath, sizeof(f.gunPath), "%s", gun);
	f.gun = gun[0] ? IEngineStudio.Mod_ForName(gun, 0) : nullptr;
	if (f.gun && !Header(f.gun))
		f.gun = nullptr;
	f.hold = f.gun ? hold : 0; // no gun to hold: the empty-handed idle
	f.ent.curstate.sequence = 0;
	f.ent.curstate.animtime = Now();
	PlayAnim(f, ANIM_IDLE);
}

// The page's figures: the slots' characters, or the classes
void UpdateFigures()
{
	for (int i = 0; i < SLOTS; i++)
	{
		if (s_md.page == PAGE_SLOTS)
		{
			const SlotInfo& s = s_md.slots[i];
			if (s.state == 1 && s.model[0])
				SetFigure(i, s.model, s.gun, s.hold);
			else
				s_fig[i].shown = false;
		}
		else
		{
			const ClassInfo& c = s_md.classes[i];
			if (c.have && c.model[0])
				SetFigure(i, c.model, c.gun, c.hold);
			else
				s_fig[i].shown = false;
		}
	}
}

// ---- the canvas -----------------------------------------------------------------------------------------------------------------

int TextW(const char* s)
{
	return TSHud_StringWidth(s);
}

int LineH()
{
	return gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12;
}

void Fill(int x, int y, int w, int h, int r, int g, int b, int a, bool tint = true)
{
	if (tint)
		h9theme::Tint(r, g, b);
	if (gEngfuncs.pfnFillRGBABlend)
		gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
	else
		FillRGBA(x, y, w, h, r, g, b, a);
}

void Frame(const Rect& rc, int r, int g, int b, int a)
{
	Fill(rc.x, rc.y, rc.w, 1, r, g, b, a);
	Fill(rc.x, rc.B() - 1, rc.w, 1, r, g, b, a);
	Fill(rc.x, rc.y, 1, rc.h, r, g, b, a);
	Fill(rc.R() - 1, rc.y, 1, rc.h, r, g, b, a);
}

void Text(int x, int y, int maxX, const char* s, int r, int g, int b)
{
	TSHud_DrawString(x, y, maxX, s, r, g, b);
}

void TextCentered(const Rect& rc, const char* s, int r, int g, int b)
{
	const int w = TextW(s);
	const int x = w < rc.w ? rc.x + (rc.w - w) / 2 : rc.x;
	Text(x, rc.y, rc.R(), s, r, g, b);
}

void Button(const Rect& rc, const char* label, bool hot, bool enabled = true)
{
	Fill(rc.x, rc.y, rc.w, rc.h, 0, 0, 0, hot && enabled ? 200 : 150, false);
	if (hot && enabled)
		Fill(rc.x + 1, rc.y + 1, rc.w - 2, rc.h - 2, 138, 66, 196, 90);
	Frame(rc, 138, 66, 196, enabled ? 255 : 90);
	const int c = enabled ? 255 : 120;
	Rect t = {rc.x, rc.y + (rc.h - LineH()) / 2, rc.w, LineH()};
	TextCentered(t, label, c, c, c);
}

Layout CurrentLayout()
{
	return BuildLayout(s_md.page, ScreenWidth, ScreenHeight, LineH(), TextW);
}

// ---- commands ---------------------------------------------------------------------------------------------------------------------

void SendNow(const char* text)
{
	char cmd[192];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

void CloseScreen(bool tell)
{
	const bool was = s_md.open;
	s_md.open = false;
	s_ui.Reset();
	HideFigures();
	if (was && tell)
		SendNow("ms_charsel close"); // the server reminds a player who has no character yet
	if (was)
		UpdateCursor();
}

void DefaultName(char* out, int size)
{
	const char* n = gEngfuncs.pfnGetCvarString("name");
	CleanName(n ? n : "", out, size);
	if (!out[0])
		snprintf(out, size, "Adventurer");
}

void GoPage(int page, int slot)
{
	s_md.page = page;
	s_md.slot = slot;
	s_ui.Reset();
	if (page == PAGE_NEW)
	{
		DefaultName(s_ui.name, sizeof(s_ui.name)); // Classic: Gender_Name = the player's name
		s_ui.nameFocus = true;
	}
	UpdateFigures();
}

// The chosen column plays its animation, the others wait dimmed, and the command goes out when it is over (Think)
void Choose(int col, const char* cmd)
{
	if (s_ui.pending[0])
		return;
	s_ui.chosen = col;
	snprintf(s_ui.pending, sizeof(s_ui.pending), "%s", cmd);
	s_ui.pendingAt = Now() + CHOOSE_DELAY;
	if (col >= 0 && col < SLOTS && s_fig[col].shown)
		PlayAnim(s_fig[col], ANIM_CHOSEN);
	else
		s_ui.pendingAt = Now(); // nothing to watch: at once
}

void ShowNote(const char* text)
{
	snprintf(s_md.note, sizeof(s_md.note), "%s", text);
	s_md.noteUntil = Now() + 5.0f;
}

void Create()
{
	char cmd[160];
	if (s_md.page == PAGE_NEW)
	{
		if (s_ui.selClass < 0)
		{
			ShowNote("Click one of the three classes");
			return;
		}
		char name[32];
		CleanName(s_ui.name, name, sizeof(name));
		if (!name[0])
			DefaultName(name, sizeof(name));
		CmdNew(cmd, sizeof(cmd), s_md.slot, s_ui.selClass, name);
		s_ui.nameFocus = false;
		Choose(s_ui.selClass, cmd);
	}
	else if (s_md.page == PAGE_RECLASS)
	{
		if (s_ui.selClass < 0)
		{
			ShowNote("Click one of the three classes");
			return;
		}
		CmdClass(cmd, sizeof(cmd), s_ui.selClass);
		Choose(s_ui.selClass, cmd);
	}
}

// A column clicked (or its number key pressed)
void ClickColumn(int i)
{
	if (!ColumnLive(s_md, i))
		return;
	if (s_md.page == PAGE_SLOTS)
	{
		const SlotInfo& s = s_md.slots[i];
		if (s.state == 0)
		{
			GoPage(PAGE_NEW, i); // Classic's "Create New": the name and the class
			return;
		}
		char cmd[64];
		CmdLoad(cmd, sizeof(cmd), i);
		Choose(i, cmd);
		return;
	}
	if (s_ui.selClass == i)
	{
		Create(); // a second click on the class picked makes the character
		return;
	}
	s_ui.selClass = i;
	s_ui.nameFocus = false;
	if (s_fig[i].shown)
		PlayAnim(s_fig[i], ANIM_HIGHLIGHT);
}

void Back()
{
	if (s_md.page == PAGE_NEW)
		GoPage(PAGE_SLOTS, 0); // Classic's Back
	else
		CloseScreen(true); // the reclass page's Later: the server asks again
}

void Click(int mx, int my)
{
	if (!s_md.open || s_ui.pending[0])
		return;
	const Layout L = CurrentLayout();
	const HitResult h = HitTest(L, s_md, s_ui, mx, my);
	char cmd[64];
	switch (h.what)
	{
	case HIT_YES:
		CmdDelete(cmd, sizeof(cmd), s_ui.confirmDel);
		SendNow(cmd);
		s_ui.confirmDel = -1;
		return;
	case HIT_NO:
		s_ui.confirmDel = -1;
		return;
	case HIT_OK:
		if (s_md.page == PAGE_SLOTS)
			CloseScreen(true);
		else
			Create();
		return;
	case HIT_BACK:
		Back();
		return;
	case HIT_NAME:
		s_ui.nameFocus = true;
		return;
	case HIT_DELETE:
		s_ui.confirmDel = h.index;
		return;
	case HIT_COLUMN:
		ClickColumn(h.index);
		return;
	default:
		if (s_md.page == PAGE_NEW)
			s_ui.nameFocus = false;
		return;
	}
}

// ---- the message ------------------------------------------------------------------------------------------------------------------

void CopyString(char* out, int size)
{
	snprintf(out, size, "%s", READ_STRING());
}

int __MsgFunc_MSChar(const char* pszName, int iSize, void* pbuf)
{
	if (iSize <= 0 || iSize > MSG_MAX)
		return 1;
	BEGIN_READ(pbuf, iSize);
	const int op = READ_BYTE();
	switch (op)
	{
	case 1: // a slot
	{
		const int i = READ_BYTE();
		SlotInfo tmp;
		memset(&tmp, 0, sizeof(tmp));
		SlotInfo& s = (i >= 0 && i < SLOTS) ? s_md.slots[i] : tmp;
		s.state = Clampi(READ_BYTE(), 0, 2);
		s.flags = READ_BYTE();
		s.level = READ_BYTE();
		const int cls = READ_BYTE();
		s.cls = cls < CLASSES ? cls : -1;
		CopyString(s.name, sizeof(s.name));
		CopyString(s.title, sizeof(s.title));
		CopyString(s.map, sizeof(s.map));
		CopyString(s.model, sizeof(s.model));
		CopyString(s.gun, sizeof(s.gun));
		s.hold = Clampi(READ_BYTE(), 0, 3);
		break;
	}
	case 2: // a class
	{
		const int i = READ_BYTE();
		ClassInfo tmp;
		memset(&tmp, 0, sizeof(tmp));
		ClassInfo& c = (i >= 0 && i < CLASSES) ? s_md.classes[i] : tmp;
		c.have = true;
		CopyString(c.name, sizeof(c.name));
		CopyString(c.model, sizeof(c.model));
		CopyString(c.gun, sizeof(c.gun));
		c.hold = Clampi(READ_BYTE(), 0, 3);
		break;
	}
	case 3: // a class's text
	{
		const int what = READ_BYTE();
		const int i = READ_BYTE();
		char text[184];
		CopyString(text, sizeof(text));
		if (i >= 0 && i < CLASSES)
			snprintf(what ? s_md.classes[i].numbers : s_md.classes[i].desc, sizeof(text), "%s", text);
		break;
	}
	case 4: // open
	{
		const int page = READ_BYTE();
		s_md.flags = READ_BYTE();
		const int slot = Clampi(READ_BYTE(), 0, SLOTS - 1);
		CopyString(s_md.map, sizeof(s_md.map));
		const bool was = s_md.open;
		s_md.open = true; // a note the server sent just before (a refusal) stays its five seconds
		if (!was)
		{
			s_iPrevButtons = mouse_oldbuttonstate;
			s_iIgnoreButtons = mouse_oldbuttonstate; // a button held as it opens is no click on it
		}
		if (was && (s_md.flags & 2))
			UpdateFigures(); // the server's second sending, in case the first came before this map's start: the page the player is on stays
		else
			GoPage(page == PAGE_RECLASS || page == PAGE_NEW ? page : PAGE_SLOTS, slot);
		if (!was)
			UpdateCursor();
		break;
	}
	case 5: // close
		CloseScreen(false);
		break;
	case 6: // a note: the last answer refused
	{
		char text[128];
		CopyString(text, sizeof(text));
		ShowNote(text);
		if (s_ui.pending[0] || s_ui.chosen >= 0)
		{
			s_ui.pending[0] = 0;
			s_ui.chosen = -1;
			for (int i = 0; i < SLOTS; i++)
				if (s_fig[i].shown)
					PlayAttnAnim(s_fig[i]);
		}
		break;
	}
	}
	return 1;
}

// ---- drawing ----------------------------------------------------------------------------------------------------------------------

const char* ClassName(int cls)
{
	if (cls < 0 || cls >= CLASSES)
		return "(no class yet)";
	return s_md.classes[cls].have && s_md.classes[cls].name[0] ? s_md.classes[cls].name : "?";
}

void DrawSlotColumn(const Layout& L, int i, bool hot)
{
	const SlotInfo& s = s_md.slots[i];
	const Rect& fig = L.fig[i];
	char buf[96];
	const bool dim = s_ui.chosen >= 0 && s_ui.chosen != i;
	if (s.state == 0)
	{
		// Classic's "Create New" button where the figure would stand
		Fill(fig.x + 8, fig.y + 8, fig.w - 16, fig.h - 16, 0, 0, 0, hot ? 150 : 90, false);
		Frame({fig.x + 8, fig.y + 8, fig.w - 16, fig.h - 16}, 138, 66, 196, hot ? 255 : 140);
		Rect t = {fig.x, fig.y + fig.h / 2 - LineH() / 2, fig.w, LineH()};
		TextCentered(t, "Create New", 255, 255, 255);
		snprintf(buf, sizeof(buf), "Slot %d", i + 1);
		TextCentered(L.line[i][0], buf, 150, 150, 150);
		return;
	}
	if (s.state == 2)
	{
		TextCentered({fig.x, fig.y + fig.h / 2 - LineH() / 2, fig.w, LineH()}, "Could not be read", 220, 90, 90);
		snprintf(buf, sizeof(buf), "Slot %d", i + 1);
		TextCentered(L.line[i][0], buf, 150, 150, 150);
		return;
	}
	if (!s_fig[i].shown)
		TextCentered({fig.x, fig.y + fig.h / 2 - LineH() / 2, fig.w, LineH()}, "(no picture)", 120, 120, 120);
	const int k = dim ? 110 : 255;
	TextCentered(L.line[i][0], s.name, dim ? 60 : 0, k, dim ? 60 : 0); // Classic's names are green (EnabledColor)
	snprintf(buf, sizeof(buf), "Level %d %s", s.level, ClassName(s.cls));
	TextCentered(L.line[i][1], buf, k * 9 / 10, k * 9 / 10, k * 9 / 10);
	TextCentered(L.line[i][2], s.title, k * 3 / 4, k * 3 / 4, k * 3 / 4);
	if (s.flags & 1)
		TextCentered(L.line[i][3], "Playing now", 255, 200, 90);
	else if (s.map[0])
	{
		char map[32];
		MapTitle(s.map, map, sizeof(map));
		snprintf(buf, sizeof(buf), "At %s", map);
		TextCentered(L.line[i][3], buf, k * 3 / 5, k * 3 / 5, k * 3 / 5);
	}
	if (HasDelete(s_md, i))
	{
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		const bool delHot = L.del[i].In(mx, my) && s_ui.confirmDel < 0;
		Text(L.del[i].x + 6, L.del[i].y + 1, L.del[i].R(), "Delete", delHot ? 255 : 200, delHot ? 120 : 90, delHot ? 120 : 90);
	}
}

void DrawClassColumn(const Layout& L, int i, bool hot)
{
	const ClassInfo& c = s_md.classes[i];
	if (!c.have)
		return;
	const bool sel = s_ui.selClass == i;
	const bool dim = s_ui.chosen >= 0 && s_ui.chosen != i;
	if (sel)
		Frame(L.col[i], 255, 200, 90, 220);
	const int k = dim ? 110 : 255;
	TextCentered(L.line[i][0], c.name, sel ? 255 : k, sel ? 200 : k, sel ? 90 : k);
	char lines[3][192];
	int n = Wrap(c.desc, L.line[i][0].w, TextW, lines, 3);
	int l = 1;
	for (int j = 0; j < n && l < LINES; j++, l++)
		TextCentered(L.line[i][l], lines[j], k * 4 / 5, k * 4 / 5, k * 4 / 5);
	n = Wrap(c.numbers, L.line[i][0].w, TextW, lines, 3);
	for (int j = 0; j < n && l < LINES; j++, l++)
		TextCentered(L.line[i][l], lines[j], dim ? 70 : 140, dim ? 90 : 190, dim ? 110 : 230);
	(void)hot;
}

void DrawScreen()
{
	const Layout L = CurrentLayout();
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const HitResult h = s_ui.pending[0] ? HitResult{HIT_NONE, -1} : HitTest(L, s_md, s_ui, mx, my);
	char buf[160];

	// the title band, as Classic's title label over its panel
	Fill(0, L.title.y - 6, L.W, L.info.B() - L.title.y + 12, 0, 0, 0, 140, false);
	Fill(0, L.info.B() + 6, L.W, 1, 138, 66, 196, 200);
	const char* title = s_md.page == PAGE_SLOTS ? "Choose Character" : (s_md.page == PAGE_NEW ? "New Character" : "Choose a Class");
	TextCentered(L.title, title, 255, 255, 255);
	char map[32];
	MapTitle(s_md.map, map, sizeof(map));
	if (s_md.page == PAGE_NEW)
		snprintf(buf, sizeof(buf), "Slot %d, entering %s", s_md.slot + 1, map);
	else if (s_md.page == PAGE_RECLASS)
		snprintf(buf, sizeof(buf), "%s was made before classes. Choose one for it", s_md.slots[s_md.slot].name[0] ? s_md.slots[s_md.slot].name : "This character");
	else
		snprintf(buf, sizeof(buf), "Entering: %s", map);
	TextCentered(L.sub, buf, 220, 220, 220);
	TextCentered(L.info, "Your characters are saved on this server", 160, 160, 160);

	// the name box (Classic's Gender_NameTextPanel)
	if (s_md.page == PAGE_NEW)
	{
		Text(L.nameLabel.x, L.nameLabel.y, L.nameLabel.R(), "Name:", 255, 255, 255);
		Fill(L.nameBox.x, L.nameBox.y, L.nameBox.w, L.nameBox.h, 0, 0, 0, 190, false);
		Frame(L.nameBox, s_ui.nameFocus ? 255 : 138, s_ui.nameFocus ? 200 : 66, s_ui.nameFocus ? 90 : 196, 255);
		snprintf(buf, sizeof(buf), "%s%s", s_ui.name, s_ui.nameFocus && ((int)(Now() * 2) & 1) ? "_" : "");
		Text(L.nameBox.x + 6, L.nameBox.y + 3, L.nameBox.R() - 4, buf, 255, 255, 255);
	}

	// the columns
	for (int i = 0; i < SLOTS; i++)
	{
		const bool hot = h.what == HIT_COLUMN && h.index == i;
		if (hot && s_ui.confirmDel < 0)
			Fill(L.col[i].x, L.line[i][0].y - 3, L.col[i].w, L.line[i][LINES - 1].B() - L.line[i][0].y + 6, 138, 66, 196, 40);
		Fill(L.col[i].x, L.line[i][0].y - 3, L.col[i].w, L.line[i][LINES - 1].B() - L.line[i][0].y + 6, 0, 0, 0, 110, false);
		if (s_md.page == PAGE_SLOTS)
			DrawSlotColumn(L, i, hot);
		else
			DrawClassColumn(L, i, hot);
	}

	if (s_md.note[0] && Now() < s_md.noteUntil)
		TextCentered(L.note, s_md.note, 255, 170, 80);

	// the buttons at the foot
	if (s_md.page == PAGE_SLOTS)
		Button(L.ok, (s_md.flags & 1) ? "Close" : "Close (ESC)", h.what == HIT_OK);
	else
	{
		Button(L.back, s_md.page == PAGE_NEW ? "Back" : "Later", h.what == HIT_BACK);
		Button(L.ok, s_md.page == PAGE_NEW ? "Create character" : "Choose", h.what == HIT_OK, s_ui.selClass >= 0);
	}

	// the delete question (Classic's m_ConfirmPanel)
	if (s_ui.confirmDel >= 0 && s_ui.confirmDel < SLOTS)
	{
		const Rect& q = L.confirm;
		Fill(q.x, q.y, q.w, q.h, 0, 0, 0, 230, false);
		Frame(q, 255, 90, 90, 255);
		snprintf(buf, sizeof(buf), "Delete %s, slot %d?", s_md.slots[s_ui.confirmDel].name, s_ui.confirmDel + 1);
		TextCentered({q.x, q.y + 10, q.w, LineH()}, buf, 255, 255, 255);
		TextCentered({q.x, q.y + 12 + LineH(), q.w, LineH()}, "This cannot be undone. Delete it?", 255, 170, 170);
		Button(L.yes, "Delete", h.what == HIT_YES);
		Button(L.no, "Keep", h.what == HIT_NO);
	}
}

// ---- the HUD element --------------------------------------------------------------------------------------------------------------

class CHudMSCharSel : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		// a new map: the server opens the screen again if it wants it; the models of the last map are not kept
		const bool was = s_md.open;
		s_md.Clear();
		s_ui.Reset();
		for (int i = 0; i < SLOTS; i++)
		{
			memset(&s_fig[i], 0, sizeof(s_fig[i]));
		}
		if (was)
			UpdateCursor();
		return true;
	}
	void Think() override
	{
		if (!s_md.open)
			return;
		if (gHUD.m_iIntermission)
		{
			CloseScreen(false);
			return;
		}
		const float now = Now();
		// the choice goes out once the chosen figure has played
		if (s_ui.pending[0] && now >= s_ui.pendingAt)
		{
			SendNow(s_ui.pending);
			s_ui.pending[0] = 0; // the server answers with CLOSE, or a note and the slots again
		}
		const Layout L = CurrentLayout();
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		const HitResult h = HitTest(L, s_md, s_ui, mx, my);
		const int hover = (h.what == HIT_COLUMN && s_ui.chosen < 0 && s_ui.confirmDel < 0) ? h.index : -1;
		// Classic's CHandler_CharSelect: cursorEntered highlights, cursorExited returns to attention once the highlight is done
		if (hover != s_ui.hover)
		{
			if (s_ui.hover >= 0 && s_fig[s_ui.hover].shown && s_fig[s_ui.hover].anim == ANIM_HIGHLIGHT && s_ui.selClass != s_ui.hover)
				PlayAttnAnim(s_fig[s_ui.hover]);
			if (hover >= 0 && s_fig[hover].shown && s_fig[hover].anim != ANIM_HIGHLIGHT)
				PlayAnim(s_fig[hover], ANIM_HIGHLIGHT);
			s_ui.hover = hover;
		}
		for (int i = 0; i < SLOTS; i++)
		{
			Figure& f = s_fig[i];
			if (!f.shown)
				continue;
			const bool held = (i == s_ui.hover || i == s_ui.selClass) && s_ui.chosen < 0;
			if (f.anim == ANIM_CHOSEN)
				continue; // it keeps its last frame until the screen goes
			if (f.anim == ANIM_HIGHLIGHT && held)
				continue;
			if (f.anim != ANIM_IDLE && now >= f.animEnd && !f.loops)
				PlayAttnAnim(f); // Classic's m_ReturnToAttention
			else if (f.anim == ANIM_HIGHLIGHT && !held && (f.loops || now >= f.animEnd))
				PlayAttnAnim(f);
			else if (f.anim == ANIM_IDLE && !f.loops && now >= f.animEnd)
				PlayAnim(f, ANIM_IDLE);
			else if (f.anim == ANIM_IDLE && now >= f.nextFidget && s_ui.chosen < 0)
				PlayAnim(f, ANIM_FIDGET);
			else if (f.anim == ANIM_FIDGET && (f.loops ? now >= f.animEnd : false))
				PlayAttnAnim(f);
		}
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		if (s_md.open)
			DrawScreen();
		return true;
	}
};
CHudMSCharSel s_Hud;

// Where column i's figure stands this frame, and its light (CRenderChar::Render's place, from the layout)
void PoseFigures()
{
	const Layout L = CurrentLayout();
	const float fov = gHUD.m_iFOV > 0 ? (float)gHUD.m_iFOV : 80.0f;
	const Projection p = MakeProjection(fov, ScreenWidth, ScreenHeight);
	for (int i = 0; i < SLOTS; i++)
	{
		Figure& f = s_fig[i];
		MSCharSelPose& pose = f.pose;
		const Rect& r = L.fig[i];
		pose.dist = FIG_DIST;
		ScreenToView(p, ScreenWidth, ScreenHeight, r.x + r.w * 0.5f, r.y + r.h * 0.5f, FIG_DIST, pose.right, pose.up);
		pose.scale = FigureScale(p, ScreenHeight, r.h * 0.95f, FIG_DIST, FIG_HEIGHT);
		pose.yaw = (1 - i) * 15.0f; // the side ones turned a little to the middle
		const bool dim = s_ui.chosen >= 0 && s_ui.chosen != i;
		const bool lit = (i == s_ui.hover || i == s_ui.selClass || i == s_ui.chosen) && !dim;
		pose.ambient = dim ? 24.0f : (lit ? 96.0f : 60.0f); // Classic's MSRDR_LIGHT_DIM and _NORMAL, and brighter under the mouse
		pose.shade = dim ? 48.0f : (lit ? 96.0f : 110.0f);
		pose.gun = f.gun;
		if (lit && s_ui.chosen < 0)
			pose.yaw *= 0.3f; // it turns to the eye
	}
}
} // namespace

// ---- the hooks --------------------------------------------------------------------------------------------------------------------

void MSCharSel_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	s_cvInfo = CVAR_CREATE("_mschar", want, FCVAR_USERINFO); // the server sends MSChar only to a game that says this
	gEngfuncs.pfnHookUserMsg("MSChar", __MsgFunc_MSChar);
	s_md.Clear();
	s_ui.Reset();
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSCharSel_VidInit()
{
	s_Hud.VidInit();
}

bool MSCharSel_IsUp()
{
	return s_md.open;
}

void MSCharSel_HandleMouse(int buttons)
{
	if (!s_md.open)
		return;
	const int changed = buttons ^ s_iPrevButtons;
	const int pressed = changed & buttons;
	s_iPrevButtons = buttons;
	const int ignored = s_iIgnoreButtons;
	s_iIgnoreButtons &= buttons; // a button let go is no longer ignored
	if ((pressed & 1) && !(ignored & 1))
	{
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		Click(mx, my);
	}
}

bool MSCharSel_KeyInput(bool down, int keynum)
{
	if (keynum == K_SHIFT)
	{
		s_ui.shift = down;
		return false; // the game sees shift as well
	}
	if (!s_md.open)
		return false;
	const bool typing = s_md.page == PAGE_NEW && s_ui.nameFocus && !s_ui.pending[0] && s_ui.confirmDel < 0;
	if (keynum == K_ESCAPE)
	{
		if (!down)
			return true;
		if (s_ui.confirmDel >= 0)
			s_ui.confirmDel = -1;
		else if (s_md.page == PAGE_NEW && !s_ui.pending[0])
			Back();
		else
			CloseScreen(true);
		return true;
	}
	if (keynum == K_ENTER || keynum == K_KP_ENTER)
	{
		if (!down)
			return true;
		if (s_ui.pending[0])
			return true;
		if (s_ui.confirmDel >= 0)
		{
			char cmd[64];
			CmdDelete(cmd, sizeof(cmd), s_ui.confirmDel);
			SendNow(cmd);
			s_ui.confirmDel = -1;
		}
		else if (s_md.page != PAGE_SLOTS && s_ui.selClass >= 0)
			Create();
		else if (typing)
			s_ui.nameFocus = false; // Classic's Submit Name: on to the class
		return true;
	}
	if (typing)
	{
		if (keynum == K_BACKSPACE || KeyChar(keynum, s_ui.shift))
		{
			if (keynum == '`' || keynum == '~')
				return false; // the console's key stays the console's
			if (down)
				TypeName(s_ui.name, sizeof(s_ui.name), keynum, s_ui.shift, K_BACKSPACE);
			return true;
		}
		return false;
	}
	// 1 to 3: a column, as Classic's SlotInput
	if (keynum >= '1' && keynum <= '3')
	{
		if (down && !s_ui.pending[0] && s_ui.confirmDel < 0)
			ClickColumn(keynum - '1');
		return true;
	}
	return false;
}

void MSCharSel_CreateEntities()
{
	if (!s_md.open)
		return;
	PoseFigures();
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	for (int i = 0; i < SLOTS; i++)
	{
		Figure& f = s_fig[i];
		if (!f.shown || f.ent.model == nullptr)
			continue;
		if (local != nullptr) // near the eye; the draw puts it exactly where it stands (ms_charsel_figure.cpp)
		{
			VectorCopy(local->origin, f.ent.origin);
			VectorCopy(local->origin, f.ent.curstate.origin);
		}
		gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, &f.ent);
	}
}

bool MSCharSel_IsFigure(const cl_entity_s* ent)
{
	if (ent == nullptr || !s_md.open)
		return false;
	for (int i = 0; i < SLOTS; i++)
		if (ent == &s_fig[i].ent)
			return true;
	return false;
}

bool MSCharSel_FigurePose(const cl_entity_s* ent, MSCharSelPose& pose)
{
	for (int i = 0; i < SLOTS; i++)
		if (ent == &s_fig[i].ent && s_fig[i].shown && s_md.open)
		{
			pose = s_fig[i].pose;
			return true;
		}
	return false;
}
// ---- end MS character screen ------------------------------------------------------------------------------------------------------
