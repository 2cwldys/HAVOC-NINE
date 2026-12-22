// ---- H9 Strategy tablet: what the client knows and what a click does --------------------------------------------------------------------
// The Strategy menu on the menu key (arp_menu, M) and in the commander's top-down view (docs\STRATEGY.txt 15.8): a window of tabs (Loadout,
// Spawn, Team, and the commander's Build, Vehicles, Research, Units, Raze), a strip of live status chips (credits, income, commander, the
// phase), the rows of the tab on show with a value, a progress bar and a help line each, and a line for what the server answered. The server's
// st_menu.amxx sends the user message H9StTab; a click, a number key or a tab answers with the client command "sttab pick|tab|close <serial> ..".
// What a row means, whether it is enabled and why not are the server's alone: it builds the tab again at every choice and twice a second while
// the window is up. The client only draws and asks.
//
// It has no engine in it (tests\sttab_test.cpp feeds it messages and clicks; tests\render_sttab.cpp draws the previews). A server is untrusted
// here: every index and string is checked and cut to the client's own limits, whatever a message says. The byte reader and the row flags are the
// ARP context menu's (h9_arpctx_model.h), so both windows read text the same way.
#pragma once

#include "h9_arpctx_model.h"

namespace sttab
{
using arpctx::Reader;

const int TABS_MAX = 9;     // tabs, whatever the server says
const int TAB_LEN = 14;     // a tab's name, 13 characters
const int CHIPS_MAX = 6;    // status chips in the strip
const int CHIP_LEN = 16;    // a chip's label or value, 15 characters
const int ROWS_MAX = 12;    // rows of a tab
const int LABEL_LEN = 28;   // a row's label, 27 characters
const int NOTE_LEN = 24;    // a row's value at its right, 23 characters
const int TIP_LEN = 96;     // a row's help line, 95 characters
const int VERB_LEN = 16;    // the word on a row's button, 15 characters
const int TITLE_LEN = 40;   // the heading and the line under it
const int STATUS_LEN = 80;  // the line the server's answer is said in
const int MSG_MAX = 192;    // bytes a message may have
const float STATUS_SECONDS = 4.0f;
const float CONFIRM_SECONDS = 3.0f; // a row that asks for a second click waits this long for it
const int PROTOCOL = 2;     // what "sttab_hello" tells the server: 2 the map's clicks and pings (st_map_mark, st_map_ping, H9StPing)

// H9StTab ops (server to client)
enum
{
	OP_OPEN = 1,  // byte serial, byte flags (W_*), byte tabs, byte active tab, byte rows, string title, string line under it
	OP_TABS = 2,  // byte serial, byte first, byte count, then for each: byte flags (T_*), string name
	OP_CHIPS = 3, // byte serial, byte count, then for each: byte tone (TONE_*), string label, string value
	OP_ROWS = 4,  // byte serial, byte first, byte count, then for each: byte flags (F_*), byte key, byte progress (0-200, 255 none), string label, string note
	OP_TIP = 5,   // byte serial, byte row, string help line
	OP_NOTE = 6,  // byte serial, byte level (0 plain, 1 refusal, 2 done), string text
	OP_CLOSE = 7, // byte serial (0: whatever is up), byte reason
	OP_VERBS = 8  // byte serial, byte count, then for each: byte row, string verb (what the row's button says it does: "Order"); after ROWS
};

// the window's flags (OPEN)
enum
{
	W_SAME = 1,      // the same window, refreshed: the hover, the armed row and the status stay
	W_COMMANDER = 2, // the player is his side's commander: the commander's tabs are lit
	W_TOPDOWN = 4    // drawn in the commander's top-down view
};

// a tab's flags
enum
{
	T_ON = 1,    // it can be opened
	T_ALERT = 2, // something there wants the player (a vote, a request): a dot on it
	T_CMDR = 4,  // a commander's tab: drawn with his mark
	T_MAP = 8    // the map (docs\STRATEGY.txt 15.6): the game draws the overview and the side's things in the body, the rows beside it
};

// a row's flags; 1, 2, 4 and 8 are the ARP context menu's (h9_arpctx_model.h)
enum
{
	F_ON = arpctx::F_ON,     // it can be chosen
	F_MORE = arpctx::F_MORE, // it opens a page of choices
	F_RED = arpctx::F_RED,   // drawn in red (a destructive action)
	F_GAP = arpctx::F_GAP,   // a blank half row above it
	F_CONFIRM = 16,          // destructive: its button's first click arms it, a second one within CONFIRM_SECONDS does it
	F_SEL = 32,              // the current choice (the class he plays, the spawn he picked): drawn with a mark
	F_HEAD = 64              // a section's heading, never chosen
};

// the tones of a chip
enum
{
	TONE_PLAIN = 0,
	TONE_GOOD,
	TONE_WARN,
	TONE_BAD,
	TONE_ACCENT
};

// the reasons of a CLOSE
enum
{
	CLOSE_SERVER = 0, // the mode ended, or the game cannot draw it any more
	CLOSE_DONE = 1,   // a choice was carried out and wants the world (a ghost to place, a seat taken)
	CLOSE_DIED = 2
};

struct Tab
{
	int flags;
	char name[TAB_LEN];
	bool On() const { return (flags & T_ON) != 0; }
};

struct Chip
{
	int tone;
	char label[CHIP_LEN];
	char value[CHIP_LEN];
};

struct Row
{
	int flags;
	int key;      // 1 to 9, 10 for the 0 key, 0 for none
	int progress; // 0 to 200 (half percents), -1 for none
	char label[LABEL_LEN];
	char note[NOTE_LEN];
	char tip[TIP_LEN];
	char verb[VERB_LEN]; // empty: the client's own word for the tab

	bool On() const { return (flags & F_ON) != 0 && (flags & F_HEAD) == 0; }
};

struct Model
{
	bool open;
	int serial;
	int flags;     // W_*
	int numTabs;
	int active;    // the tab on show
	int announced; // the rows the OPEN said
	int numRows;
	int numChips;
	bool refreshed;
	int lastClose;
	char title[TITLE_LEN];
	char sub[TITLE_LEN];
	Tab tabs[TABS_MAX];
	Chip chips[CHIPS_MAX];
	Row rows[ROWS_MAX];
	char status[STATUS_LEN];
	int statusLevel;
	float statusUntil;
	float openedAt;
	int armed;          // the row a first click armed, -1 for none
	float armedUntil;
	int sel;            // the row the player picked: the detail side shows it and its button does it; -1 for none
	char selLabel[LABEL_LEN]; // its label: it is found again when the rows change under it (an order adds a row to the queue)
	int msgsBad;

	Model()
	{
		Clear();
		msgsBad = 0;
	}

	void Clear()
	{
		open = false;
		serial = 0;
		flags = 0;
		numTabs = 0;
		active = 0;
		announced = 0;
		numRows = 0;
		numChips = 0;
		refreshed = false;
		lastClose = -1;
		title[0] = sub[0] = 0;
		memset(tabs, 0, sizeof(tabs));
		memset(chips, 0, sizeof(chips));
		memset(rows, 0, sizeof(rows));
		status[0] = 0;
		statusLevel = 0;
		statusUntil = 0.0f;
		openedAt = 0.0f;
		armed = -1;
		armedUntil = 0.0f;
		Deselect();
	}

	void Deselect()
	{
		sel = -1;
		selLabel[0] = 0;
	}
	void Select(int row)
	{
		if (row < 0 || row >= numRows || (rows[row].flags & F_HEAD))
			return;
		if (row != sel)
			armed = -1;
		sel = row;
		memcpy(selLabel, rows[row].label, sizeof(selLabel));
	}
	// A row that acts on one click: it opens a page, it is Back or Close (the 0 key), or it stands beside the map, where no detail side is.
	bool OneClick(int row) const
	{
		return row >= 0 && row < numRows && ((rows[row].flags & F_MORE) != 0 || rows[row].key == 10 || MapTab());
	}

	bool Commander() const { return (flags & W_COMMANDER) != 0; }
	bool MapTab() const { return active >= 0 && active < numTabs && (tabs[active].flags & T_MAP) != 0; }
	bool TopDown() const { return (flags & W_TOPDOWN) != 0; }

	void SetStatus(const char* text, int level, float now)
	{
		snprintf(status, sizeof(status), "%s", text);
		statusLevel = level;
		statusUntil = now + STATUS_SECONDS;
	}
	bool HasStatus(float now) const { return status[0] && now < statusUntil; }
	bool IsArmed(int row, float now) const { return row >= 0 && row == armed && now < armedUntil; }

	int RowOfKey(int key) const
	{
		for (int i = 0; i < numRows; i++)
			if (rows[i].key == key)
				return i;
		return -1;
	}

	// The tab after (dir 1) or before (dir -1) the one on show that can be opened, -1 for none.
	int NextTab(int dir) const
	{
		if (numTabs <= 0)
			return -1;
		for (int k = 1; k <= numTabs; k++)
		{
			const int t = ((active + dir * k) % numTabs + numTabs) % numTabs;
			if (tabs[t].On())
				return t == active ? -1 : t;
		}
		return -1;
	}

	bool OnMessage(const void* buf, int size, float now)
	{
		if (size <= 0 || size > MSG_MAX)
		{
			msgsBad++;
			return false;
		}
		Reader r(buf, size);
		switch (r.Byte())
		{
		case OP_OPEN: return OnOpen(r, now);
		case OP_TABS: return OnTabs(r);
		case OP_CHIPS: return OnChips(r);
		case OP_ROWS: return OnRows(r);
		case OP_TIP: return OnTip(r);
		case OP_NOTE: return OnNote(r, now);
		case OP_CLOSE: return OnClose(r);
		case OP_VERBS: return OnVerbs(r);
		default: msgsBad++; return false;
		}
	}

private:
	bool Bad()
	{
		msgsBad++;
		return false;
	}

	bool OnOpen(Reader& r, float now)
	{
		const int ser = r.Byte(), fl = r.Byte(), nt = r.Byte(), act = r.Byte(), nr = r.Byte();
		char t[TITLE_LEN], s[TITLE_LEN];
		r.Str(t, TITLE_LEN);
		r.Str(s, TITLE_LEN);
		if (!r.ok || ser < 1 || nt > 32 || nr > 64)
			return Bad();
		const bool same = open && ser == serial && (fl & W_SAME) && act == active;
		if (!same)
		{
			openedAt = open ? openedAt : now;
			status[0] = 0;
			statusUntil = 0.0f;
			armed = -1;
			// the same tab with other rows: the row picked is looked for by its label as they come
			if (open && act == active)
				sel = -1;
			else
				Deselect();
		}
		open = true;
		serial = ser;
		flags = fl & (W_COMMANDER | W_TOPDOWN);
		refreshed = same;
		const int keepTabs = numTabs;
		numTabs = nt < TABS_MAX ? nt : TABS_MAX;
		if (numTabs != keepTabs || !same)
			memset(tabs, 0, sizeof(tabs));
		active = act < numTabs ? act : 0;
		announced = nr < ROWS_MAX ? nr : ROWS_MAX;
		numRows = 0;
		lastClose = -1;
		memcpy(title, t, sizeof(title));
		memcpy(sub, s, sizeof(sub));
		memset(rows, 0, sizeof(rows));
		return true;
	}

	bool OnTabs(Reader& r)
	{
		const int ser = r.Byte(), first = r.Byte(), count = r.Byte();
		if (!r.ok || !open || ser != serial || first < 0 || count < 1)
			return Bad();
		for (int k = 0; k < count; k++)
		{
			Tab t;
			t.flags = r.Byte();
			r.Str(t.name, TAB_LEN);
			if (!r.ok)
				return Bad();
			if (first + k < numTabs)
				tabs[first + k] = t;
		}
		return true;
	}

	bool OnChips(Reader& r)
	{
		const int ser = r.Byte(), count = r.Byte();
		if (!r.ok || !open || ser != serial)
			return Bad();
		numChips = 0;
		for (int k = 0; k < count; k++)
		{
			Chip c;
			c.tone = r.Byte();
			r.Str(c.label, CHIP_LEN);
			r.Str(c.value, CHIP_LEN);
			if (!r.ok)
				return Bad();
			if (c.tone < TONE_PLAIN || c.tone > TONE_ACCENT)
				c.tone = TONE_PLAIN;
			if (numChips < CHIPS_MAX)
				chips[numChips++] = c;
		}
		return true;
	}

	bool OnRows(Reader& r)
	{
		const int ser = r.Byte(), first = r.Byte(), count = r.Byte();
		if (!r.ok || !open || ser != serial || first != numRows || count < 1)
			return Bad();
		for (int k = 0; k < count; k++)
		{
			Row row;
			memset(&row, 0, sizeof(row));
			row.flags = r.Byte();
			row.key = r.Byte();
			const int pr = r.Byte();
			r.Str(row.label, LABEL_LEN);
			r.Str(row.note, NOTE_LEN);
			if (!r.ok)
			{
				msgsBad++;
				return numRows > 0;
			}
			if (row.key < 0 || row.key > 10)
				row.key = 0;
			row.progress = pr <= 200 ? pr : -1;
			if (numRows < announced)
			{
				if (sel < 0 && selLabel[0] && !(row.flags & F_HEAD) && 0 == strcmp(row.label, selLabel))
					sel = numRows;
				else if (sel == numRows)
					memcpy(selLabel, row.label, sizeof(selLabel));
				rows[numRows++] = row;
			}
		}
		if (armed >= numRows)
			armed = -1;
		return true;
	}

	bool OnVerbs(Reader& r)
	{
		const int ser = r.Byte(), count = r.Byte();
		if (!r.ok || !open || ser != serial)
			return Bad();
		for (int k = 0; k < count; k++)
		{
			const int row = r.Byte();
			char v[VERB_LEN];
			r.Str(v, VERB_LEN);
			if (!r.ok)
				return Bad();
			if (row >= 0 && row < numRows)
				memcpy(rows[row].verb, v, sizeof(v));
		}
		return true;
	}

	bool OnTip(Reader& r)
	{
		const int ser = r.Byte(), row = r.Byte();
		char text[TIP_LEN];
		r.Str(text, TIP_LEN);
		if (!r.ok || !open || ser != serial)
			return Bad();
		if (row >= 0 && row < numRows)
			memcpy(rows[row].tip, text, sizeof(text));
		return true;
	}

	bool OnNote(Reader& r, float now)
	{
		const int ser = r.Byte(), level = r.Byte();
		char text[STATUS_LEN];
		r.Str(text, STATUS_LEN);
		if (!r.ok)
			return Bad();
		if (!open || ser != serial)
			return false;
		SetStatus(text, level > 2 ? 1 : level, now);
		return true;
	}

	bool OnClose(Reader& r)
	{
		const int ser = r.Byte(), reason = r.Byte();
		if (!r.ok)
			return Bad();
		if (!open || (ser != 0 && ser != serial))
			return false;
		open = false;
		lastClose = reason;
		armed = -1;
		return true;
	}
};
} // namespace sttab
