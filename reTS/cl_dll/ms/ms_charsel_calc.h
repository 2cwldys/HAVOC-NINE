// ---- MS character screen: the model, the layout and the rules, with no engine --------------------------------------------------
// Master Sword's character selection screen, ported from Master Sword Rebirth's client (MSRevive/MasterSwordRebirth,
// src/game/client/ui/ms/vgui_choosecharacter.cpp and .h: CNewCharacterPanel and CRenderChar; Half-Life SDK license, as reTS).
// This header is the part that needs no engine: what the server said (the slots and the classes), where everything is on the
// screen, what the mouse is over, the name box's typing, where a figure stands in front of the view, and the commands sent back.
// ms_charsel.cpp is the engine's part; ms_charsel_test.cpp checks this file alone.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace mscharsel
{
const int SLOTS = 8;    // the most characters a player can have; the server says how many (Model::count)
const int CLASSES = 3;  // Heavy, Recon, Engineer (the server names them)
const int NAME_LETTERS = 31; // letters a name may have (Classic's name box: m_MaxLetters 32 with its end)
const int GENDERS = 2;  // a new character: a man, a woman (msscript's gender_e 0 and 1)
const int LOOKS = 4;    // or, while the server takes a base look (Model::flags 8), a man in either of his two looks and a woman in either of hers

// One slot as the server sent it (MSChar op 1)
struct SlotInfo
{
	int state; // 0 empty, 1 a character, 2 a file that could not be read
	int flags; // 1 being played now, 2 made before classes, 4 in play on another server
	int level;
	int cls; // 0-2, -1 none
	char name[32], title[48], map[32], model[32], gun[48];
	int hold; // 0 no gun, 1 one hand, 2 two hands, 3 akimbo
};
// One class (op 2 and op 3)
struct ClassInfo
{
	bool have;
	char name[32], model[32], gun[48], desc[184], numbers[184];
	int hold;
};

enum PageId
{
	PAGE_SLOTS = 0,   // the player's characters and empty slots
	PAGE_RECLASS = 1, // the class of the loaded character, made before classes
	PAGE_NEW = 2,     // a new character in a slot: its name, and a man or a woman, each in one of two looks while the server takes them (or its class, while the server has classes)
};

struct Model
{
	bool open;
	int page;
	int flags; // 1: the player has a character now, 4: a new character picks a class, 8: a new character picks a base look
	int slot;  // the slot of PAGE_NEW and PAGE_RECLASS
	int count; // the slots the player has
	char map[32];
	char account[32]; // the havoc9.org account the characters belong to, "" when they are this server's own
	SlotInfo slots[SLOTS];
	ClassInfo classes[CLASSES];
	char note[128]; // why the server refused the last answer
	float noteUntil;
	void Clear() { memset(this, 0, sizeof(*this)); }
};

// The player's side: what the mouse is over, the name typed, the delete question, the choice on its way
struct Ui
{
	int hover;      // the column under the mouse, -1 none
	int hoverWhat;  // Hit, below
	int confirmDel; // the slot whose delete is asked, -1 none
	bool nameFocus;
	char name[32];
	int selClass; // PAGE_NEW and PAGE_RECLASS: the class picked, -1 none
	int selSlot;  // PAGE_SLOTS: the character picked, -1 none
	int gender;   // PAGE_NEW: the one picked, 0 a man, 1 a woman
	int look;     // and the base look picked, 0 the gender's first, 1 its second
	bool shift;
	char pending[160]; // a command sent once the chosen figure has played its animation
	float pendingAt;
	int chosen; // the column chosen, -1 none
	void Reset()
	{
		hover = -1;
		hoverWhat = 0;
		confirmDel = -1;
		nameFocus = false;
		name[0] = 0;
		selClass = -1;
		selSlot = -1;
		gender = 0;
		look = 0;
		pending[0] = 0;
		pendingAt = 0;
		chosen = -1;
	}
};

struct Rect
{
	int x, y, w, h;
	bool In(int px, int py) const { return w > 0 && h > 0 && px >= x && px < x + w && py >= y && py < y + h; }
	int R() const { return x + w; }
	int B() const { return y + h; }
};

typedef int (*TextWidthFn)(const char* s);

struct Layout
{
	int W, H, base;  // base: the line the figures stand on
	float scale;     // of the figures and pedestals: 1, less when many must fit
	Rect col[SLOTS]; // a whole column, clicked to choose
	Rect fig[SLOTS]; // where the figure stands
	Rect nameBox;
	Rect ok, delBtn, back;
	Rect leave; // PAGE_SLOTS, while a character is in play
	Rect confirm, yes, no;
};

// Whether the page shows the classes: the loaded character's, or a new one's while the server has them on
inline bool ClassPage(const Model& md)
{
	return md.page == PAGE_RECLASS || (md.page == PAGE_NEW && (md.flags & 4) != 0);
}
// Whether a new character's page shows the four plain looks (the server takes a base look) rather than the two genders
inline bool LookPage(const Model& md)
{
	return md.page == PAGE_NEW && !ClassPage(md) && (md.flags & 8) != 0;
}
inline int Columns(const Model& md)
{
	return md.page == PAGE_SLOTS ? md.count : (ClassPage(md) ? CLASSES : (LookPage(md) ? LOOKS : GENDERS));
}
inline int Selected(const Model& md, const Ui& ui)
{
	return md.page == PAGE_SLOTS ? ui.selSlot : (ClassPage(md) ? ui.selClass : (LookPage(md) ? ui.gender * 2 + ui.look : ui.gender));
}
// A column of the gender page: its gender and its base look
inline int ColumnGender(const Model& md, int i)
{
	return LookPage(md) ? i / 2 : i;
}
inline int ColumnLook(const Model& md, int i)
{
	return LookPage(md) ? i % 2 : 0;
}
// Whether the picked slot can be played, and whether it can be deleted (never the character in play, here or elsewhere)
inline bool CanPlay(const Model& md, int i)
{
	return i >= 0 && i < md.count && md.slots[i].state == 1 && (md.slots[i].flags & 4) == 0;
}
inline bool CanDelete(const Model& md, int i)
{
	return i >= 0 && i < md.count && md.slots[i].state != 0 && (md.slots[i].flags & (1 | 4)) == 0;
}
// The player model a new character starts in, by gender and base look (msscript's MSClass_PlainModel)
inline const char* PlainModel(int gender, int look)
{
	static const char* const m[2][2] = {{"proletarian_healthy", "proletarian"}, {"prole_fem", "prole_bfem"}};
	return m[gender == 1 ? 1 : 0][look == 1 ? 1 : 0];
}
inline const char* GenderModel(int gender)
{
	return PlainModel(gender, 0);
}
// A base look's line under its figure
inline const char* LookName(int gender, int look)
{
	static const char* const n[2][2] = {{"Healthy", "Plain"}, {"Plain", "Blonde"}};
	return n[gender == 1 ? 1 : 0][look == 1 ? 1 : 0];
}

// A character is in play: it can leave the world
inline bool CanLeave(const Model& md)
{
	return md.page == PAGE_SLOTS && (md.flags & 1) != 0;
}
// Nobody is in play and none is loaded: Escape does not close the screen, a player without a character would walk about with nothing saved
inline bool MustChoose(const Model& md)
{
	return md.page != PAGE_RECLASS && (md.flags & 1) == 0;
}

inline int Clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

// Where everything is, in the pixels of a 720-line screen times k: n columns spread evenly and centred
inline Layout BuildLayout(int page, int W, int H, int n, bool leave = false)
{
	Layout L;
	memset(&L, 0, sizeof(L));
	L.W = W;
	L.H = H;
	const float k = H / 720.0f, room = W / (n + 0.4f);
	const float step = room < 330 * k ? room : 330 * k;
	L.scale = room / (250 * k) < 1.0f ? room / (250 * k) : 1.0f;
	if (page != PAGE_SLOTS)
		L.scale *= 0.92f; // the name box stands over them
	L.base = (int)(500 * k);
	const int h = (int)(345 * L.scale * k);
	for (int i = 0; i < n && i < SLOTS; i++)
	{
		const int cx = (int)(W * 0.5f + (i - (n - 1) * 0.5f) * step);
		L.fig[i] = {cx - (int)(step * 0.5f), L.base - h + (int)(5 * k), (int)step, h};
		L.col[i] = {cx - (int)(step * 0.47f), L.fig[i].y, (int)(step * 0.94f), h + (int)(102 * k)};
	}
	const int bw = (int)(160 * k), bh = (int)(42 * k), by = (int)(638 * k), gap = (int)(18 * k);
	L.nameBox = {(int)(W * 0.5f - 150 * k), (int)(101 * k), (int)(300 * k), (int)(36 * k)};
	if (page == PAGE_SLOTS && leave)
	{
		const int lw = (int)(200 * k), x = W / 2 - (bw * 3 + lw + gap * 3) / 2;
		L.ok = {x, by, bw, bh};
		L.delBtn = {x + bw + gap, by, bw, bh};
		L.leave = {x + (bw + gap) * 2, by, lw, bh};
		L.back = {L.leave.R() + gap, by, bw, bh};
	}
	else if (page == PAGE_SLOTS)
	{
		L.ok = {W / 2 - bw / 2 - bw - gap, by, bw, bh};
		L.delBtn = {W / 2 - bw / 2, by, bw, bh};
		L.back = {W / 2 + bw / 2 + gap, by, bw, bh};
	}
	else
	{
		L.ok = {W / 2 - bw - gap / 2, by, bw, bh};
		L.back = {W / 2 + gap / 2, by, bw, bh};
	}
	L.confirm = {(int)(W * 0.5f - 200 * k), (int)(270 * k), (int)(400 * k), (int)(142 * k)};
	L.yes = {W / 2 - gap / 2 - (int)(130 * k), L.confirm.B() - (int)(54 * k), (int)(130 * k), (int)(38 * k)};
	L.no = {W / 2 + gap / 2, L.yes.y, L.yes.w, L.yes.h};
	return L;
}

enum Hit
{
	HIT_NONE,
	HIT_COLUMN,
	HIT_DELETE,
	HIT_NAME,
	HIT_OK,
	HIT_BACK,
	HIT_LEAVE,
	HIT_YES,
	HIT_NO,
};
struct HitResult
{
	int what;
	int index;
};

// Whether a column can be clicked: never a character another server holds
inline bool ColumnLive(const Model& md, int i)
{
	if (i < 0 || i >= Columns(md))
		return false;
	if (md.page == PAGE_SLOTS)
		return (md.slots[i].flags & 4) == 0;
	return !ClassPage(md) || md.classes[i].have;
}

// What is under the mouse. The delete question takes every click while it is up.
inline HitResult HitTest(const Layout& L, const Model& md, const Ui& ui, int mx, int my)
{
	if (ui.confirmDel >= 0)
		return {L.yes.In(mx, my) ? HIT_YES : (L.no.In(mx, my) ? HIT_NO : HIT_NONE), -1};
	if (L.ok.In(mx, my))
		return {HIT_OK, -1};
	if (L.back.In(mx, my))
		return {HIT_BACK, -1};
	if (L.leave.In(mx, my))
		return {HIT_LEAVE, -1};
	if (L.delBtn.In(mx, my))
		return {HIT_DELETE, ui.selSlot};
	if (md.page == PAGE_NEW && L.nameBox.In(mx, my))
		return {HIT_NAME, -1};
	for (int i = 0; i < Columns(md); i++)
		if (ColumnLive(md, i) && L.col[i].In(mx, my))
			return {HIT_COLUMN, i};
	return {HIT_NONE, -1};
}

// ---- the figures in front of the view ---------------------------------------------------------------------------------------------
// Classic stands each figure five units in front of the eye, shrunk to 0.025 (CRenderChar::Render, CHAR_SCALE), so that no wall is
// ever between it and the eye. Here the size and place come from the column it stands in: the screen point and the height in pixels
// are turned into the offsets right and up at that distance, through the view's field of view as Xash3D makes it (a wide screen keeps
// the height of a 4:3 one's view, V_AdjustFov).

struct Projection
{
	float tanX, tanY; // the tangents of half the horizontal and vertical field of view
};

inline Projection MakeProjection(float fovX, int W, int H)
{
	if (fovX < 1.0f || fovX > 179.0f)
		fovX = 90.0f;
	const float t = tanf(fovX * 3.14159265f / 360.0f);
	Projection p;
	const float aspect = H > 0 ? (float)W / (float)H : 4.0f / 3.0f;
	if (aspect >= 4.0f / 3.0f - 0.001f)
	{
		p.tanY = t * 0.75f; // the height of a 4:3 view
		p.tanX = p.tanY * aspect;
	}
	else
	{
		p.tanX = t;
		p.tanY = t / aspect;
	}
	return p;
}

// The offsets right and up, at the distance dist in front of the eye, of the screen point (sx, sy)
inline void ScreenToView(const Projection& p, int W, int H, float sx, float sy, float dist, float& right, float& up)
{
	right = (sx - W * 0.5f) / (W * 0.5f) * p.tanX * dist;
	up = (H * 0.5f - sy) / (H * 0.5f) * p.tanY * dist;
}

// The scale that shows a model modelH units high as pxH pixels, at dist
inline float FigureScale(const Projection& p, int H, float pxH, float dist, float modelH)
{
	if (H <= 0 || modelH <= 0)
		return 0.0f;
	const float worldH = pxH / (H * 0.5f) * p.tanY * dist; // the height at dist that covers pxH
	return worldH / modelH;
}

// ---- the name box -----------------------------------------------------------------------------------------------------------------

// Whether a character may stand in a name (the server cleans it again: charwindow.cpp CleanName)
inline bool NameChar(int c)
{
	return c >= 32 && c <= 126 && c != '"' && c != ';' && c != '%' && c != '\\' && c != '\'' && c != '`' && c != '~';
}

// The character a key types, a US keyboard's, shift held or not; 0 for none
inline int KeyChar(int keynum, bool shift)
{
	if (keynum >= 'a' && keynum <= 'z')
		return shift ? keynum - 'a' + 'A' : keynum;
	if (!shift)
		return (keynum >= 32 && keynum <= 126) ? keynum : 0;
	static const char from[] = "1234567890-=[],./";
	static const char to[] = "!@#$%^&*()_+{}<>?";
	for (int i = 0; from[i]; i++)
		if (keynum == from[i])
			return to[i];
	return (keynum >= 32 && keynum <= 126) ? keynum : 0;
}

// A typed key into the name: true when it changed. backspace: 127 (keydefs.h K_BACKSPACE)
inline bool TypeName(char* name, int size, int keynum, bool shift, int backspaceKey)
{
	int len = (int)strlen(name);
	if (keynum == backspaceKey)
	{
		if (len == 0)
			return false;
		name[len - 1] = 0;
		return true;
	}
	const int c = KeyChar(keynum, shift);
	if (!c || !NameChar(c) || len >= NAME_LETTERS || len >= size - 1 || (c == ' ' && len == 0))
		return false;
	name[len] = (char)c;
	name[len + 1] = 0;
	return true;
}

// A name made safe for a command line: the characters NameChar refuses dropped, spaces at its ends gone, NAME_LETTERS letters at most
inline void CleanName(const char* in, char* out, int size)
{
	int n = 0;
	for (; in && *in && n < size - 1 && n < NAME_LETTERS; in++)
	{
		const int c = (unsigned char)*in;
		if (!NameChar(c) || (c == ' ' && n == 0))
			continue;
		out[n++] = (char)c;
	}
	while (n > 0 && out[n - 1] == ' ')
		n--;
	out[n] = 0;
}

// The commands to the server (msscript's charwindow.cpp, ms_charsel). Slots count from 1, as its keys do.
inline void CmdLoad(char* out, int size, int slot)
{
	snprintf(out, size, "ms_charsel load %d", slot + 1);
}
// cls: -1 while the server has no classes; look: the base look, -1 for a server that takes none
inline void CmdNew(char* out, int size, int slot, int cls, int gender, const char* name, int look = -1)
{
	char clean[32];
	CleanName(name, clean, sizeof(clean));
	if (look >= 0)
		snprintf(out, size, "ms_charsel new %d %d %d \"%s\" %d", slot + 1, cls, gender, clean, look == 1 ? 1 : 0);
	else
		snprintf(out, size, "ms_charsel new %d %d %d \"%s\"", slot + 1, cls, gender, clean);
}
inline void CmdClass(char* out, int size, int cls)
{
	snprintf(out, size, "ms_charsel class %d", cls);
}
inline void CmdDelete(char* out, int size, int slot)
{
	snprintf(out, size, "ms_charsel delete %d", slot + 1);
}

// A text cut into lines no wider than maxW at its spaces (a word wider than a line is cut where it must be); the lines that fit in
// maxLines, the last ending in "..." when the text went on
inline int Wrap(const char* text, int maxW, TextWidthFn textW, char lines[][192], int maxLines)
{
	int n = 0;
	const char* p = text ? text : "";
	while (*p == ' ')
		p++;
	while (*p && n < maxLines)
	{
		char buf[192];
		int len = 0, lastSpace = -1;
		while (p[len] && len < 190)
		{
			memcpy(buf, p, len + 1);
			buf[len + 1] = 0;
			if (len > 0 && textW && textW(buf) > maxW)
				break;
			if (p[len] == ' ')
				lastSpace = len;
			len++;
		}
		int take = len;
		if (p[len] && lastSpace > 0)
			take = lastSpace;
		if (take <= 0)
			take = 1;
		memcpy(lines[n], p, take);
		lines[n][take] = 0;
		n++;
		p += take;
		while (*p == ' ')
			p++;
		if (*p && n == maxLines)
		{
			int l = (int)strlen(lines[n - 1]);
			if (l > 186)
				l = 186;
			while (l > 0 && textW)
			{
				char t[192];
				snprintf(t, sizeof(t), "%.*s...", l, lines[n - 1]);
				if (textW(t) <= maxW)
					break;
				l--;
			}
			memcpy(lines[n - 1] + l, "...", 4); // l is at most 186: it fits
		}
	}
	return n;
}

// The map's name as Classic shows it ("Entering: Edana"): the first letter raised
inline void MapTitle(const char* map, char* out, int size)
{
	snprintf(out, size, "%s", map ? map : "");
	if (out[0] >= 'a' && out[0] <= 'z')
		out[0] = (char)(out[0] - 'a' + 'A');
}

// A model name from the server made a path, refused when it could leave the game's folder: models/player/<n>/<n>.mdl
inline bool PlayerModelPath(const char* name, char* out, int size)
{
	if (!name || !name[0] || strlen(name) > 31)
		return false;
	for (const char* p = name; *p; p++)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-'))
			return false;
	snprintf(out, size, "models/player/%s/%s.mdl", name, name);
	return true;
}
// A gun's model path from the server: models/....mdl, no "..", no backslash, no drive
inline bool GunModelPath(const char* path, char* out, int size)
{
	if (!path || strncmp(path, "models/", 7) != 0 || strstr(path, "..") || strchr(path, '\\') || strchr(path, ':'))
		return false;
	const size_t len = strlen(path);
	if (len < 12 || len > 47 || strcmp(path + len - 4, ".mdl") != 0)
		return false;
	for (const char* p = path; *p; p++)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '/' || *p == '.'))
			return false;
	snprintf(out, size, "%s", path);
	return true;
}

// The animations of a TS player model a figure plays, by name (every TS player model has the same list), as Classic's
// DefaultHUDCharAnims: Idle_Weapon / Idle_NoWeapon, Fidget, Highlighted, and the one played when it is chosen
enum Anim
{
	ANIM_IDLE,
	ANIM_FIDGET,
	ANIM_HIGHLIGHT,
	ANIM_CHOSEN,
};
inline const char* AnimName(int anim, int hold)
{
	static const char* const idle[4] = {"standard_idle", "idle_onehanded", "idle_twohanded", "idle_akimbo"};
	static const char* const fidget[4] = {"combat_idle", "relo_onehanded", "relo_twohanded", "relo_akimbo"};
	static const char* const high[4] = {"combat_idle", "aim_onehanded", "aim_twohanded", "aim_akimbo"};
	static const char* const chosen[4] = {"circkick", "draw_onehanded", "draw_twohanded", "draw_akimbo"};
	hold = Clampi(hold, 0, 3);
	switch (anim)
	{
	case ANIM_FIDGET:
		return fidget[hold];
	case ANIM_HIGHLIGHT:
		return high[hold];
	case ANIM_CHOSEN:
		return chosen[hold];
	default:
		return idle[hold];
	}
}
} // namespace mscharsel
// ---- end MS character screen calc --------------------------------------------------------------------------------------------------
