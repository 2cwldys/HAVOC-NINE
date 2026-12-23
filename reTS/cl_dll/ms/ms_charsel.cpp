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
#include "objpanel.h" // MSObjPanel_Mode
#include "ms_charsel_calc.h"
#include "ms_charsel_font.h"
#include "h9_arpinv.h"        // H9ArpUi_On: the new look
#include "h9_cmdui_engine.h"  // H9CmdUi_ArpFrame
#include "h9_charsel_v2.h"    // the screen in it
#include "triangleapi.h"
#include <math.h>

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

const int PROTOCOL = 2;          // _mschar: msscript's MSCHAR_PROTOCOL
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
			if (i >= s_md.count)
				s_fig[i].shown = false;
			else if (s.state == 1 && s.model[0])
				SetFigure(i, s.model, s.gun, s.hold);
			else
				SetFigure(i, GenderModel(0), "", 0); // an empty slot: only its outline is drawn
			const bool ghost = s.state != 1;
			s_fig[i].ent.curstate.rendermode = ghost ? kRenderTransAdd : kRenderNormal;
			s_fig[i].ent.curstate.renderamt = 255;
		}
		else
		{
			s_fig[i].shown = false;
			if (i >= Columns(s_md))
				continue;
			if (!ClassPage(s_md))
			{
				SetFigure(i, PlainModel(ColumnGender(s_md, i), ColumnLook(s_md, i)), "", 0);
				s_fig[i].ent.curstate.rendermode = kRenderNormal;
				continue;
			}
			const ClassInfo& c = s_md.classes[i];
			s_fig[i].ent.curstate.rendermode = kRenderNormal;
			s_fig[i].ent.curstate.renderamt = 255;
			if (c.have && c.model[0])
				SetFigure(i, c.model, c.gun, c.hold);
			else
				s_fig[i].shown = false;
		}
	}
}

Layout CurrentLayout()
{
	if (H9ArpUi_On())
		return charselv2::BuildLayout2(s_md, ScreenWidth, ScreenHeight, CanLeave(s_md));
	return BuildLayout(s_md.page, ScreenWidth, ScreenHeight, Columns(s_md), CanLeave(s_md));
}

// ---- commands ---------------------------------------------------------------------------------------------------------------------

void SendNow(const char* text)
{
	char cmd[192];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

bool s_bDemo = false; // cl_ms_charsel's own picture of the screen: no server behind it, Escape closes it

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
	if (page == PAGE_SLOTS)
		for (int i = s_md.count - 1; i >= 0; i--)
			if (s_md.slots[i].state == 1 && ColumnLive(s_md, i))
				s_ui.selSlot = i;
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
		const bool classes = ClassPage(s_md);
		if (classes && s_ui.selClass < 0)
		{
			ShowNote("Click one of the three classes");
			return;
		}
		char name[32];
		CleanName(s_ui.name, name, sizeof(name));
		if (!name[0])
			DefaultName(name, sizeof(name));
		CmdNew(cmd, sizeof(cmd), s_md.slot, classes ? s_ui.selClass : -1, s_ui.gender, name, LookPage(s_md) ? s_ui.look : -1);
		s_ui.nameFocus = false;
		Choose(Selected(s_md, s_ui), cmd);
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
			GoPage(PAGE_NEW, i); // Classic's "Create New"
			return;
		}
		if (s_ui.selSlot != i)
		{
			s_ui.selSlot = i; // a double click, PLAY or its number key again plays it
			return;
		}
		if (!CanPlay(s_md, i))
			return; // one that could not be read: it can only be deleted
		char cmd[64];
		CmdLoad(cmd, sizeof(cmd), i);
		Choose(i, cmd);
		return;
	}
	if (!ClassPage(s_md))
	{
		if (Selected(s_md, s_ui) != i && s_fig[i].shown)
			PlayAnim(s_fig[i], ANIM_HIGHLIGHT);
		s_ui.gender = ColumnGender(s_md, i); // the name box keeps the keys
		s_ui.look = ColumnLook(s_md, i);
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
		if (s_md.page != PAGE_SLOTS)
			Create();
		else if (s_ui.selSlot >= 0)
			ClickColumn(s_ui.selSlot);
		return;
	case HIT_BACK:
		if (s_md.page == PAGE_SLOTS)
			gEngfuncs.pfnClientCmd("disconnect\n");
		else
			Back();
		return;
	case HIT_LEAVE:
		SendNow("ms_charsel leave"); // the server closes the screen
		return;
	case HIT_NAME:
		s_ui.nameFocus = true;
		return;
	case HIT_DELETE:
		if (CanDelete(s_md, h.index))
			s_ui.confirmDel = h.index;
		return;
	case HIT_COLUMN:
	{
		// a character is played by a double click (or PLAY): one click on the one picked does nothing more
		static int s_lastCol = -1;
		static float s_lastAt = -10.0f;
		const float now = Now();
		const bool dbl = h.index == s_lastCol && now - s_lastAt >= 0.0f && now - s_lastAt < 0.4f;
		s_lastCol = h.index;
		s_lastAt = dbl ? -10.0f : now;
		if (s_md.page == PAGE_SLOTS && s_ui.selSlot == h.index && !dbl)
			return;
		ClickColumn(h.index);
		return;
	}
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

// msscript's word on the map's mode (a byte), for the key list (objpanel.cpp)
int __MsgFunc_H9Adv(const char* pszName, int iSize, void* pbuf)
{
	if (iSize == 1 && pbuf)
		MSObjPanel_Mode(*(const unsigned char*)pbuf);
	return 1;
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
		s_md.count = Clampi(READ_BYTE(), 1, SLOTS);
		CopyString(s_md.map, sizeof(s_md.map));
		CopyString(s_md.account, sizeof(s_md.account));
		const bool was = s_md.open;
		s_bDemo = false;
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

// ---- drawing: the H9 look ---------------------------------------------------------------------------------------------------------
// Behind the figures (MSCharSel_DrawBackdrop, from HUD_DrawNormalTriangles): a dark room, a pedestal for each column, a beam on the
// one selected. Over them (DrawScreen, the HUD): the words and the buttons. Letters and fills share one sprite, sprites/h9/charsel.spr.

enum Align
{
	AL_LEFT,
	AL_CENTER,
	AL_RIGHT
};
struct Col
{
	float r, g, b; // 0 to 1
};
inline Col C255(int r, int g, int b)
{
	return {r / 255.0f, g / 255.0f, b / 255.0f};
}
const Col WHITE = C255(238, 235, 248), PURPLE = C255(190, 140, 255), GREY = C255(150, 146, 172), DARK = C255(96, 92, 116);

HSPRITE s_hArt = 0;
bool Art()
{
	if (s_hArt == 0)
		s_hArt = SPR_Load("sprites/h9/charsel.spr");
	struct model_s* m = s_hArt != 0 ? (struct model_s*)gEngfuncs.GetSpritePointer(s_hArt) : nullptr;
	return m != nullptr && 0 != gEngfuncs.pTriAPI->SpriteTexture(m, 0);
}
void Mode(int mode)
{
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->RenderMode(mode);
}
void SolidUV()
{
	gEngfuncs.pTriAPI->TexCoord2f(8.0f / CHARSEL_ATLAS, 8.0f / CHARSEL_ATLAS);
}
void Colour(const Col& c, float k = 1.0f)
{
	gEngfuncs.pTriAPI->Color4f(c.r * k, c.g * k, c.b * k, 1.0f);
}
// The soft shapes of the sprite
struct Uv
{
	float x, y, w, h;
};
const Uv UV_BEAM = {2, 260, 120, 250}, UV_GLOW = {126, 260, 160, 160}, UV_RING = {290, 260, 220, 220}, UV_FADE = {126, 424, 16, 84};
void TexAt(const Uv& t, float u, float v)
{
	gEngfuncs.pTriAPI->TexCoord2f((t.x + 1 + u * (t.w - 2)) / CHARSEL_ATLAS, (t.y + 1 + v * (t.h - 2)) / CHARSEL_ATLAS);
}
float K()
{
	return ScreenHeight / 720.0f;
}

// font 0: bold, 1: semibold. size: the height of the letters' box in 720-line pixels; y: the middle of the capitals
float TextWidth(int font, float size, const char* s)
{
	const CharselFont& f = g_charselFonts[font];
	float w = 0;
	for (; *s; s++)
		if (*s >= 32 && *s < 127)
			w += f.g[*s - 32].advance;
	return w * size * K() / f.px;
}
void Label(int font, float size, float x, float y, int align, const char* s, const Col& c)
{
	const CharselFont& f = g_charselFonts[font];
	const float k = size * K() / f.px;
	if (align != AL_LEFT)
		x -= TextWidth(font, size, s) * (align == AL_CENTER ? 0.5f : 1.0f);
	const float top = y - (f.capTop + f.capBottom) * 0.5f * k;
	if (!Art())
		return;
	Mode(kRenderTransTexture);
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	Colour(c);
	for (; *s; s++)
	{
		if (*s < 32 || *s >= 127)
			continue;
		const CharselGlyph& g = f.g[*s - 32];
		const float x0 = x + g.ox * k, y0 = top + g.oy * k, x1 = x0 + g.w * k, y1 = y0 + g.h * k;
		const float u0 = (float)g.x / CHARSEL_ATLAS, v0 = (float)g.y / CHARSEL_ATLAS, u1 = (float)(g.x + g.w) / CHARSEL_ATLAS, v1 = (float)(g.y + g.h) / CHARSEL_ATLAS;
		gEngfuncs.pTriAPI->TexCoord2f(u0, v0);
		gEngfuncs.pTriAPI->Vertex3f(x0, y0, 0);
		gEngfuncs.pTriAPI->TexCoord2f(u0, v1);
		gEngfuncs.pTriAPI->Vertex3f(x0, y1, 0);
		gEngfuncs.pTriAPI->TexCoord2f(u1, v1);
		gEngfuncs.pTriAPI->Vertex3f(x1, y1, 0);
		gEngfuncs.pTriAPI->TexCoord2f(u1, v0);
		gEngfuncs.pTriAPI->Vertex3f(x1, y0, 0);
		x += g.advance * k;
	}
	gEngfuncs.pTriAPI->End();
}

void Flat(const Uv& t, float x, float y, float w, float h, const Col& c)
{
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	Colour(c);
	for (int i = 0; i < 4; i++)
	{
		const float u = (i == 1 || i == 2) ? 1.0f : 0.0f, v = i >= 2 ? 1.0f : 0.0f;
		TexAt(t, u, v);
		gEngfuncs.pTriAPI->Vertex3f(x + u * w, y + v * h, 0);
	}
	gEngfuncs.pTriAPI->End();
}
// A box with round corners
void RoundBox(const Rect& r, float rad, const Col& c)
{
	if (!Art())
		return;
	Mode(kRenderNormal);
	gEngfuncs.pTriAPI->Begin(TRI_POLYGON);
	Colour(c);
	for (int q = 0; q < 4; q++)
	{
		const float cx = (q == 0 || q == 3) ? r.R() - rad : r.x + rad, cy = q < 2 ? r.y + rad : r.B() - rad;
		for (int i = 0; i <= 6; i++)
		{
			const float a = (q + i / 6.0f) * 1.5707963f;
			SolidUV();
			gEngfuncs.pTriAPI->Vertex3f(cx + cosf(a) * rad, cy - sinf(a) * rad, 0);
		}
	}
	gEngfuncs.pTriAPI->End();
}
void FootButton(const Rect& r, const char* label, const Col& edge, const Col& top, const Col& foot, const Col& text, bool hot)
{
	const float k = K(), b = 1.5f * k, up = hot ? 1.35f : 1.0f;
	RoundBox(r, 6 * k, {edge.r * up, edge.g * up, edge.b * up});
	RoundBox({(int)(r.x + b), (int)(r.y + b), (int)(r.w - 2 * b), (int)(r.h - 2 * b)}, 5 * k, {foot.r * up, foot.g * up, foot.b * up});
	if (Art()) // lighter to its top
	{
		Mode(kRenderTransAdd);
		Flat(UV_FADE, r.x + 5 * k, r.y + b, r.w - 10 * k, r.h - 2 * b, {(top.r - foot.r) * up, (top.g - foot.g) * up, (top.b - foot.b) * up});
	}
	Label(0, 19, r.x + r.w * 0.5f, r.y + r.h * 0.5f, AL_CENTER, label, text);
}
void Line(float x0, float x1, float y, const Col& c)
{
	if (!Art())
		return;
	Mode(kRenderTransAdd); // fades out to both ends
	const Uv mid = {UV_GLOW.x, UV_GLOW.y + UV_GLOW.h * 0.5f - 2, UV_GLOW.w, 4};
	Flat(mid, x0, y, x1 - x0, K() * 1.2f, c);
}
void DrawDone()
{
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
}

// ---- behind the figures ---------------------------------------------------------------------------------------------------------

float s_eye[3], s_up[3], s_right[3], s_fwd[3];
Projection s_proj;
void Put(float sx, float sy, float dist)
{
	float r, u, v[3];
	ScreenToView(s_proj, ScreenWidth, ScreenHeight, sx, sy, dist, r, u);
	for (int i = 0; i < 3; i++)
		v[i] = s_eye[i] + s_fwd[i] * dist + s_right[i] * r + s_up[i] * u;
	gEngfuncs.pTriAPI->Vertex3fv(v);
}

// A picture of the sprite at a place of the screen, behind the figures
void Far(const Uv& t, float x, float y, float w, float h, float dist, const Col& c)
{
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	Colour(c);
	for (int i = 0; i < 4; i++)
	{
		const float u = (i == 1 || i == 2) ? 1.0f : 0.0f, v = i >= 2 ? 1.0f : 0.0f;
		TexAt(t, u, v);
		Put(x + u * w, y + v * h, dist);
	}
	gEngfuncs.pTriAPI->End();
}

void Pedestal(const Layout& L, int i, bool sel, bool dead)
{
	const float k = L.scale * K(), cx = L.fig[i].x + L.fig[i].w * 0.5f, cy = (float)L.base, rx = 84 * k, ry = 15 * k, deep = 11 * k;
	Mode(kRenderNormal);
	gEngfuncs.pTriAPI->Begin(TRI_POLYGON); // the side, down to the floor
	Colour(sel ? Col{0.13f, 0.09f, 0.24f} : Col{0.05f, 0.045f, 0.078f});
	SolidUV();
	for (int j = 0; j <= 32; j++)
		Put(cx + cosf(j / 32.0f * 3.1415927f) * rx, cy + deep + sinf(j / 32.0f * 3.1415927f) * ry, 11.9f);
	Put(cx - rx, cy, 11.9f);
	Put(cx + rx, cy, 11.9f);
	gEngfuncs.pTriAPI->End();
	gEngfuncs.pTriAPI->Begin(TRI_POLYGON);
	Colour(sel ? Col{0.2f, 0.145f, 0.34f} : Col{0.085f, 0.077f, 0.125f});
	SolidUV();
	for (int j = 0; j < 64; j++)
		Put(cx + cosf(j / 64.0f * 6.2831853f) * rx, cy + sinf(j / 64.0f * 6.2831853f) * ry, 11.8f);
	gEngfuncs.pTriAPI->End();
	Mode(kRenderTransAdd);
	const float qx = rx / 0.84f, qy = ry / 0.84f;
	Far(UV_RING, cx - qx, cy - qy, qx * 2, qy * 2, 11.7f, sel ? Col{0.78f, 0.6f, 1.0f} : (dead ? Col{0.2f, 0.17f, 0.28f} : Col{0.42f, 0.36f, 0.6f}));
	if (sel)
		Far(UV_GLOW, cx - rx * 2.3f, cy - ry * 2.6f, rx * 4.6f, ry * 6.0f, 11.6f, {0.34f, 0.23f, 0.6f}); // its light on the floor
}

// The new look's room (h9_charsel_v2.h): its triangles, given in the screen's pixels, stand behind the figures, one a little before the other. The first
// is the room's ground, solid; the rest are blended over it and leave the depth as it is.
class FarGfx : public cmdui::Gfx
{
public:
	float dist = 12.0f;
	bool first = true;
	void Start() { dist = 12.0f, first = true; }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
	int Upload(const char*, int, int, const uint8_t*) override { return 0; }
	bool LoadFile(const char*, std::vector<uint8_t>&) override { return false; }
	void Tris(int, const cmdui::Vtx* v, int n, bool add) override
	{
		if (!Art())
			return;
		const int mode = first ? kRenderNormal : (add ? kRenderTransAdd : kRenderTransAlpha);
		Mode(mode);
		gEngfuncs.pTriAPI->Begin(TRI_TRIANGLES);
		for (int i = 0; i < n - n % 3; i++)
		{
			const cmdui::Vtx& p = v[i];
			gEngfuncs.pTriAPI->Color4fRendermode(p.r / 255.0f, p.g / 255.0f, p.b / 255.0f, p.a / 255.0f, mode);
			SolidUV();
			Put(p.x, p.y, dist);
		}
		gEngfuncs.pTriAPI->End();
		first = false;
		if (dist > 11.5f)
			dist -= 0.003f;
	}
};

void DrawBackdrop()
{
	if (!s_md.open || !Art())
		return;
	IEngineStudio.GetViewInfo(s_eye, s_up, s_right, s_fwd);
	s_proj = MakeProjection(gHUD.m_iFOV > 0 ? (float)gHUD.m_iFOV : 80.0f, ScreenWidth, ScreenHeight);
	const Layout L = CurrentLayout();
	if (H9ArpUi_On())
	{
		static FarGfx s_far;
		static cmdui::Ui s_farUi(s_far);
		gEngfuncs.pTriAPI->Fog(s_eye, 0, 0, 0);
		s_far.Start();
		s_farUi.Begin(1.0f, Now());
		s_farUi.ScaleTo(charselv2::Geo(L.W, L.H).g);
		charselv2::Room(s_farUi).Draw(s_md, L, Selected(s_md, s_ui));
		DrawDone();
		return;
	}
	const float W = (float)ScreenWidth, H = (float)ScreenHeight, line = H * 0.686f;
	const Uv solid = {0, 0, 14, 14};
	gEngfuncs.pTriAPI->Fog(s_eye, 0, 0, 0);
	Mode(kRenderNormal);
	Far(solid, -W * 0.02f, -H * 0.02f, W * 1.04f, H * 1.04f, 12.0f, {0.022f, 0.019f, 0.038f});
	Mode(kRenderTransAdd);
	Far(UV_GLOW, -W * 0.12f, -H * 0.32f, W * 1.24f, H * 1.5f, 11.98f, {0.062f, 0.048f, 0.12f});      // the room's own light
	Far(UV_FADE, -W * 0.02f, line, W * 1.04f, H * 0.33f, 11.97f, {0.05f, 0.042f, 0.085f});           // the floor, lighter at the wall
	Far(UV_GLOW, W * 0.02f, line - H * 0.012f, W * 0.96f, H * 0.024f, 11.96f, {0.1f, 0.08f, 0.18f}); // where they meet
	for (int i = -14; i <= 14; i++) // the floor's lines, running away from the eye
	{
		const float a = W * 0.5f + i * W * 0.034f, b = W * 0.5f + i * W * 0.105f, w = 0.8f * K();
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		Colour({0.035f, 0.03f, 0.06f});
		SolidUV();
		Put(a - w * 0.5f, line, 11.95f);
		Put(a + w * 0.5f, line, 11.95f);
		Put(b + w, H * 1.01f, 11.95f);
		Put(b - w, H * 1.01f, 11.95f);
		gEngfuncs.pTriAPI->End();
	}
	const int n = Columns(s_md), lit = Selected(s_md, s_ui);
	for (int i = 0; i < n; i++)
		Pedestal(L, i, i == lit, s_md.page == PAGE_SLOTS && (s_md.slots[i].flags & 4) != 0);
	if (lit >= 0)
	{
		const float k = L.scale * K(), cx = L.fig[lit].x + L.fig[lit].w * 0.5f, y0 = 92 * K();
		Mode(kRenderTransAdd);
		Far(UV_BEAM, cx - 104 * k, y0, 208 * k, L.base + 4 * k - y0, 11.5f, {0.4f, 0.29f, 0.7f});
	}
	DrawDone();
}

// ---- over the figures -----------------------------------------------------------------------------------------------------------

void Upper(const char* in, char* out, int size, bool first)
{
	int n = 0;
	for (; *in && n < size - 1 && !(first && *in == ' '); in++)
		out[n++] = (*in >= 'a' && *in <= 'z') ? (char)(*in - 32) : *in;
	out[n] = 0;
}

// A text under a column, cut into lines at its words; the y under the last
int SmallWidth(const char* s)
{
	return (int)TextWidth(1, 16, s);
}
float Lines(float cx, float y, float w, const char* text, int most, const Col& c)
{
	char line[3][192];
	const int n = Wrap(text, (int)w, SmallWidth, line, most < 3 ? most : 3);
	for (int i = 0; i < n; i++, y += 17 * K())
		Label(1, 16, cx, y, AL_CENTER, line[i], c);
	return y;
}

void DrawScreen()
{
	const Layout L = CurrentLayout();
	const float k = K(), W = (float)ScreenWidth, mid = W * 0.5f;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const HitResult h = s_ui.pending[0] ? HitResult{HIT_NONE, -1} : HitTest(L, s_md, s_ui, mx, my);
	if (H9ArpUi_On())
	{
		cmdui::Ui& u = H9CmdUi_ArpFrame();
		u.ScaleTo(charselv2::Geo(L.W, L.H).g);
		charselv2::Front(u, s_md, s_ui, L, h).DrawAll(s_md.note[0] && Now() < s_md.noteUntil);
		return;
	}
	char buf[160];
	const bool slots = s_md.page == PAGE_SLOTS;
	Label(0, 34, mid, 36 * k, AL_CENTER, slots ? "SELECT CHARACTER" : (s_md.page == PAGE_NEW ? "NEW CHARACTER" : "CHOOSE A CLASS"), WHITE);
	snprintf(buf, sizeof(buf), "Entering %s", s_md.map);
	Label(1, 18, mid, 65 * k, AL_CENTER, buf, GREY);
	Line(mid - 240 * k, mid + 240 * k, 84 * k, {0.5f, 0.36f, 0.78f});
	if (s_md.account[0])
	{
		Label(1, 20, W - 36 * k, 36 * k, AL_RIGHT, s_md.account, WHITE);
		Label(1, 16, W - 36 * k, 58 * k, AL_RIGHT, "HAVOC 9 Central", C255(120, 214, 145));
	}
	const float small = L.scale < 0.8f ? 0.8f : L.scale;
	const int n = Columns(s_md), lit = Selected(s_md, s_ui);
	for (int i = 0; i < n; i++)
	{
		const float cx = L.fig[i].x + L.fig[i].w * 0.5f;
		if (!slots && !ClassPage(s_md))
		{
			const bool over = h.what == HIT_COLUMN && h.index == i;
			const int g = ColumnGender(s_md, i);
			Label(0, 25, cx, L.base + 46 * k, AL_CENTER, g == 1 ? "FEMALE" : "MALE", i == lit ? WHITE : (over ? PURPLE : GREY));
			if (LookPage(s_md))
				Label(1, 18, cx, L.base + 70 * k, AL_CENTER, LookName(g, ColumnLook(s_md, i)), i == lit ? PURPLE : GREY);
			continue;
		}
		if (!slots)
		{
			const ClassInfo& c = s_md.classes[i];
			Upper(c.name, buf, sizeof(buf), false);
			Label(0, 25, cx, L.base + 46 * k, AL_CENTER, buf, i == lit ? PURPLE : WHITE);
			const float y = Lines(cx, L.base + 67 * k, (float)L.col[i].w, c.desc, 2, GREY);
			Lines(cx, y, (float)L.col[i].w, c.numbers, 2, i == lit ? C255(150, 200, 235) : DARK);
			continue;
		}
		const SlotInfo& s = s_md.slots[i];
		if (s.state == 2)
		{
			Label(0, 22 * small, cx, L.base + 46 * k, AL_CENTER, "UNREADABLE", C255(242, 152, 152));
			Label(1, 16, cx, L.base + 69 * k, AL_CENTER, "This save is damaged", DARK);
			continue;
		}
		if (s.state != 1)
		{
			Label(0, 22 * small, cx, L.base + 46 * k, AL_CENTER, L.scale < 0.75f ? "NEW" : "NEW CHARACTER", h.what == HIT_COLUMN && h.index == i ? WHITE : PURPLE);
			Label(1, 16, cx, L.base + 69 * k, AL_CENTER, "Empty slot", DARK);
			continue;
		}
		const bool busy = (s.flags & 4) != 0;
		Upper(s.name, buf, sizeof(buf), L.scale < 0.75f);
		Label(0, 25 * small, cx, L.base + 46 * k, AL_CENTER, buf, busy ? GREY : WHITE);
		Label(1, 18, cx, L.base + 70 * k, AL_CENTER, s.title, busy ? DARK : PURPLE);
		Label(1, 16, cx, L.base + 91 * k, AL_CENTER, s.map, busy ? C255(255, 180, 90) : GREY);
	}
	if (s_md.page == PAGE_NEW)
	{
		const Rect& r = L.nameBox;
		const Col e = s_ui.nameFocus ? Col{0.6f, 0.43f, 0.95f} : Col{0.3f, 0.26f, 0.42f};
		RoundBox(r, 5 * k, e);
		RoundBox({r.x + 2, r.y + 2, r.w - 4, r.h - 4}, 4 * k, {0.055f, 0.045f, 0.09f});
		Label(1, 18, r.x - 12 * k, r.y + r.h * 0.5f, AL_RIGHT, "Name", GREY);
		snprintf(buf, sizeof(buf), "%s%s", s_ui.name, s_ui.nameFocus ? "_" : "");
		Label(1, 21, r.x + 12 * k, r.y + r.h * 0.5f, AL_LEFT, buf, WHITE);
	}
	if (s_md.note[0] && Now() < s_md.noteUntil)
		Label(1, 18, mid, 618 * k, AL_CENTER, s_md.note, C255(255, 180, 90));
	const Col edgeG = C255(84, 74, 116), topG = C255(34, 31, 48), footG = C255(22, 20, 32);
	const bool go = slots ? CanPlay(s_md, lit) : lit >= 0;
	const char* const okWord = slots ? "PLAY" : (s_md.page == PAGE_NEW ? "CREATE" : "CHOOSE");
	if (go)
		FootButton(L.ok, okWord, C255(164, 118, 250), C255(128, 84, 214), C255(88, 52, 160), {1, 1, 1}, h.what == HIT_OK);
	else
		FootButton(L.ok, okWord, edgeG, topG, footG, DARK, false);
	if (slots && !CanDelete(s_md, lit))
		FootButton(L.delBtn, "DELETE", edgeG, topG, footG, DARK, false);
	else if (slots)
		FootButton(L.delBtn, "DELETE", C255(146, 62, 74), C255(58, 28, 38), C255(36, 18, 26), C255(242, 152, 152), h.what == HIT_DELETE);
	if (L.leave.w > 0)
		FootButton(L.leave, "LEAVE THE WORLD", edgeG, topG, footG, C255(176, 172, 196), h.what == HIT_LEAVE);
	FootButton(L.back, slots ? "DISCONNECT" : (s_md.page == PAGE_NEW ? "BACK" : "LATER"), edgeG, topG, footG, C255(176, 172, 196), h.what == HIT_BACK);
	if (s_ui.confirmDel >= 0)
	{
		const Rect& q = L.confirm;
		RoundBox(q, 8 * k, C255(146, 62, 74));
		RoundBox({q.x + 2, q.y + 2, q.w - 4, q.h - 4}, 7 * k, C255(22, 18, 29));
		snprintf(buf, sizeof(buf), "Delete %s?", s_md.slots[s_ui.confirmDel].state == 1 ? s_md.slots[s_ui.confirmDel].name : "this save");
		Label(0, 24, mid, q.y + 34 * k, AL_CENTER, buf, WHITE);
		Label(1, 17, mid, q.y + 60 * k, AL_CENTER, "This cannot be undone.", GREY);
		FootButton(L.yes, "DELETE", C255(146, 62, 74), C255(58, 28, 38), C255(36, 18, 26), C255(242, 152, 152), h.what == HIT_YES);
		FootButton(L.no, "KEEP", edgeG, topG, footG, WHITE, h.what == HIT_NO);
	}
	DrawDone();
}

// ---- the test command: the screen filled with sample characters, no server needed ---------------------------------------------------
// h9_charsel_demo <slots 1-8> [1 = the new character page, 2 = with the woman picked, 3 = the blonde woman]; 0 slots closes it
void Sample(int i, const char* name, const char* role, const char* where, const char* model, int flags)
{
	SlotInfo& s = s_md.slots[i];
	s.state = 1;
	s.flags = flags;
	snprintf(s.name, sizeof(s.name), "%s", name);
	snprintf(s.title, sizeof(s.title), "%s", role);
	snprintf(s.map, sizeof(s.map), "%s", where);
	snprintf(s.model, sizeof(s.model), "%s", model);
}
void CmdDemo()
{
	const int n = gEngfuncs.Cmd_Argc() > 1 ? atoi(gEngfuncs.Cmd_Argv(1)) : 5;
	if (n <= 0)
	{
		CloseScreen(false);
		return;
	}
	HideFigures();
	s_md.Clear();
	s_md.count = Clampi(n, 1, SLOTS);
	snprintf(s_md.map, sizeof(s_md.map), "h9_tsrp_hive");
	snprintf(s_md.account, sizeof(s_md.account), "E2ETester");
	Sample(0, "Thomas Anderson", "Engineer, Insurgents", "h9_tsrp_hive", "HF_Officer", 0);
	if (n > 1)
		Sample(1, "Mara Voss", "Doctor, MSR", "In play on Port B", "fem_nh_dust", 4);
	if (n > 2)
		Sample(2, "Dax Kerro", "Smuggler", "The Wandering Star", "RepuHeavy", 0);
	static const char* const cls[CLASSES][4] = {{"Heavy", "RepuHeavy", "Slow, tough, big guns", "150 health"},
		{"Recon", "fem_nh_dust", "Fast and quiet", "85 health, quick"}, {"Engineer", "HF_Officer", "Heals the people nearby", "100 health"}};
	for (int i = 0; i < CLASSES; i++)
	{
		ClassInfo& c = s_md.classes[i];
		c.have = true;
		snprintf(c.name, sizeof(c.name), "%s", cls[i][0]);
		snprintf(c.model, sizeof(c.model), "%s", cls[i][1]);
		snprintf(c.desc, sizeof(c.desc), "%s", cls[i][2]);
		snprintf(c.numbers, sizeof(c.numbers), "%s", cls[i][3]);
	}
	s_bDemo = true;
	s_md.open = true;
	s_md.flags = 8; // the four plain looks
	const bool make = gEngfuncs.Cmd_Argc() > 2 && atoi(gEngfuncs.Cmd_Argv(2)) != 0;
	GoPage(make ? PAGE_NEW : PAGE_SLOTS, 0);
	if (make)
	{
		snprintf(s_ui.name, sizeof(s_ui.name), "Elena Marsh");
		s_ui.gender = atoi(gEngfuncs.Cmd_Argv(2)) >= 2 ? 1 : 0;
		s_ui.look = atoi(gEngfuncs.Cmd_Argv(2)) == 3 ? 1 : 0;
	}
	UpdateCursor();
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
		s_hArt = 0;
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
			const bool held = (i == s_ui.hover || (ClassPage(s_md) && i == s_ui.selClass)) && s_ui.chosen < 0;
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
		pose.scale = FigureScale(p, ScreenHeight, (float)r.h, FIG_DIST, FIG_HEIGHT);
		const int n = Columns(s_md), sel = Selected(s_md, s_ui);
		const bool busy = s_md.page == PAGE_SLOTS && (s_md.slots[i].flags & 4) != 0;
		pose.ghost = s_md.page == PAGE_SLOTS && s_md.slots[i].state != 1;
		pose.yaw = ((n - 1) * 0.5f - i) * 7.0f; // the side ones turned a little to the middle
		const bool dim = s_ui.chosen >= 0 && s_ui.chosen != i;
		const bool lit = (i == s_ui.hover || i == sel || i == s_ui.chosen) && !dim;
		pose.ambient = dim ? 24.0f : (lit ? 120.0f : 88.0f); // Classic's MSRDR_LIGHT_DIM and _NORMAL, and brighter under the mouse
		pose.shade = dim ? 48.0f : (lit ? 130.0f : 120.0f);
		if (busy)
		{
			pose.ambient = 14.0f;
			pose.shade = 26.0f;
		}
		pose.gun = f.gun;
		if (i == sel && s_ui.chosen < 0)
			pose.yaw = 14.0f * sinf(Now() * 0.6f); // the one selected turns slowly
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
	s_cvInfo = CVAR_CREATE("_mschar", want, 0); // the server sends MSChar only to a game that says this
	gEngfuncs.pfnHookUserMsg("MSChar", __MsgFunc_MSChar);
	gEngfuncs.pfnHookUserMsg("H9Adv", __MsgFunc_H9Adv);
	gEngfuncs.pfnAddCommand("h9_charsel_demo", CmdDemo);
	s_md.Clear();
	s_ui.Reset();
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSCharSel_VidInit()
{
	s_Hud.VidInit();
}

void MSCharSel_DrawBackdrop()
{
	DrawBackdrop();
}

void MSCharSel_Draw()
{
	if (s_md.open)
		DrawScreen();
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
		else if (MustChoose(s_md) && !s_bDemo)
			EngineClientCmd("escape"); // no character yet: the screen stays, the main menu comes over it (that is the way out of the server)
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
		else if (s_md.page != PAGE_SLOTS && Selected(s_md, s_ui) >= 0)
			Create();
		else if (typing)
			s_ui.nameFocus = false; // Classic's Submit Name: on to the class
		else if (s_md.page == PAGE_SLOTS && CanPlay(s_md, s_ui.selSlot))
			ClickColumn(s_ui.selSlot);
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
	// 1 to 8: a column, as Classic's SlotInput
	if (keynum >= '1' && keynum < '1' + SLOTS)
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
