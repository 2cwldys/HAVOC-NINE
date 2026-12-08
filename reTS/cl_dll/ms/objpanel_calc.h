// ---- MS objective panel: the rules alone, with no engine (tested by objpanel_test.cpp) ---------------------------------------------
// The server's message MSObj read from its bytes, the list of running objectives as rows, the queue of popups with their times, and
// the keys the key list names by mode. objpanel.cpp asks the engine for the rest and draws.
//
//   byte    op: 1 a part of the list, 2 a popup
//   op 1    byte part (bits 0 to 3; bit 7 on the last part; bit 6 when the player asked for it), string text. The parts of one list joined
//           are its rows with "\n" between them, each starting with its kind: O an objective, C a count ("1/2"), D a finished part
//           of the objective above it. An empty list: no objective runs
//   op 2    byte kind (PK_*), byte have, byte need, string text
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace msobj
{
const int PROTOCOL = 1;	   // _msobj: the MSObj this client reads (msscript's OBJ_PROTOCOL)
const int MSG_MAX = 192;   // a user message's most bytes
const int LIST_MAX = 512;  // the list's text, with its end
const int PARTS_MAX = 8;
const int TEXT_MAX = 160;  // a row's or a popup's text, with its end
const int ROWS_MAX = 16;   // the rows of the list
const int QUEUE_MAX = 6;   // popups waiting
const float POP_IN = 0.25f;
const float POP_HOLD = 5.0f;  // seconds a popup stays
const float POP_QUICK = 2.5f; // and when another waits
const float POP_OUT = 0.5f;
const float JOIN_WITHIN = 0.5f; // a count this soon after a finished part is written on that part's popup
const float LIST_SHOW = 12.0f;	// cl_ms_objectives 2: the seconds the list shows after a change, or when asked for
const float KEYS_SHOW = 12.0f;	// the key list

enum
{
	OP_LIST = 1,
	OP_POPUP = 2,
};
enum
{
	PART_MASK = 0x0f,
	PART_ASKED = 0x40,
	PART_LAST = 0x80,
};
enum // a popup's kinds
{
	PK_NEW = 1,		 // an objective starts
	PK_PROGRESS = 2, // a count goes up
	PK_DONE = 3,	 // an objective, or a part of one, is complete
	PK_KINDS
};

struct Row
{
	char kind; // 'O', 'C', 'D'
	int have, need; // of a count
	char text[TEXT_MAX];
};

struct Popup
{
	int kind, have, need;
	char text[TEXT_MAX];
	float at; // when it came, then when it was first drawn
};

struct State
{
	// the list as it comes in, and as it stands
	char in[LIST_MAX];
	int inLen, inNext; // the part wanted next; -1: the parts are out of order, wait for part 0
	Row rows[ROWS_MAX];
	int count;
	float changedAt; // the list last changed or was asked for, below 0 never
	Popup queue[QUEUE_MAX];
	int waiting; // the first is the one on the screen once `showing`
	bool showing;

	void Clear()
	{
		memset(this, 0, sizeof(*this));
		inNext = -1;
		changedAt = -1;
	}
};

inline void Copy(char* out, int size, const char* text, int len)
{
	if (len > size - 1)
		len = size - 1;
	memcpy(out, text, len);
	out[len] = 0;
}

// The joined list as rows; true when they differ from what stood
inline bool SetList(State& s, const char* text)
{
	static Row rows[ROWS_MAX];
	memset(rows, 0, sizeof(rows));
	int n = 0;
	for (const char* p = text; *p && n < ROWS_MAX;)
	{
		const char* e = strchr(p, '\n');
		const int len = e ? (int)(e - p) : (int)strlen(p);
		Row& r = rows[n];
		if (len > 1 && (p[0] == 'O' || p[0] == 'C' || p[0] == 'D'))
		{
			r.kind = p[0];
			Copy(r.text, sizeof(r.text), p + 1, len - 1);
			bool ok = true;
			if (r.kind == 'C')
			{
				ok = sscanf(r.text, "%d/%d", &r.have, &r.need) == 2 && r.need > 0 && r.have >= 0;
				if (ok && r.have > r.need)
					r.have = r.need;
			}
			if (ok)
				n++;
			else
				memset(&r, 0, sizeof(r));
		}
		p += len + (e ? 1 : 0);
	}
	const bool changed = n != s.count || memcmp(rows, s.rows, sizeof(rows)) != 0;
	memcpy(s.rows, rows, sizeof(rows));
	s.count = n;
	return changed;
}

inline void Push(State& s, int kind, int have, int need, const char* text, float now)
{
	if (kind == PK_PROGRESS && s.waiting > 0)
	{
		Popup& last = s.queue[s.waiting - 1];
		if (last.kind == PK_DONE && last.need == 0 && now - last.at <= JOIN_WITHIN && now >= last.at)
		{
			last.have = have;
			last.need = need;
			return;
		}
	}
	if (s.waiting == QUEUE_MAX) // the oldest that is not on the screen goes
	{
		memmove(&s.queue[1], &s.queue[2], sizeof(Popup) * (QUEUE_MAX - 2));
		s.waiting--;
	}
	Popup& p = s.queue[s.waiting++];
	memset(&p, 0, sizeof(p));
	p.kind = kind;
	p.have = have;
	p.need = need;
	Copy(p.text, sizeof(p.text), text, (int)strlen(text));
	p.at = now;
}

// One message; false for one that is not read (nothing changes, but a list whose parts are wrong is waited for afresh)
inline bool Decode(const unsigned char* buf, int size, float now, State& s)
{
	if (!buf || size < 3 || size > MSG_MAX || buf[size - 1] != 0)
		return false;
	if (buf[0] == OP_LIST)
	{
		const int part = buf[1] & PART_MASK;
		const char* text = (const char*)buf + 2;
		const int len = (int)strlen(text);
		if (part == 0)
		{
			s.inLen = 0;
			s.inNext = 0;
		}
		if (part != s.inNext || part >= PARTS_MAX || s.inLen + len > LIST_MAX - 1)
		{
			s.inNext = -1;
			return false;
		}
		memcpy(s.in + s.inLen, text, len + 1);
		s.inLen += len;
		s.inNext++;
		if (buf[1] & PART_LAST)
		{
			s.inNext = -1;
			if (SetList(s, s.in) || (buf[1] & PART_ASKED))
				s.changedAt = now;
		}
		return true;
	}
	if (buf[0] == OP_POPUP)
	{
		if (size < 5 || buf[1] < PK_NEW || buf[1] >= PK_KINDS)
			return false;
		const int need = buf[3], have = buf[2] > need ? need : buf[2];
		const char* text = (const char*)buf + 4;
		if (!text[0])
			return false;
		Push(s, buf[1], have, need, text, now);
		return true;
	}
	return false;
}

// The popup on the screen at this moment and how strong (0 to 1), or NULL. `drawn`: the HUD is drawn; while it is not, time stands
// still for those waiting. `changed` says another one is up than at the last call.
inline const Popup* Current(State& s, float now, bool drawn, float& strength, bool& changed)
{
	strength = 0;
	changed = false;
	if (!s.waiting)
		return nullptr;
	if (!s.showing)
	{
		if (!drawn)
			return nullptr;
		s.showing = changed = true;
		s.queue[0].at = now;
	}
	float t = now - s.queue[0].at;
	if (t < 0)
	{
		t = 0;
		s.queue[0].at = now; // a new clock
	}
	const float hold = s.waiting > 1 ? POP_QUICK : POP_HOLD;
	if (t >= POP_IN + hold + POP_OUT)
	{
		memmove(&s.queue[0], &s.queue[1], sizeof(Popup) * (QUEUE_MAX - 1));
		s.waiting--;
		s.showing = false;
		return Current(s, now, drawn, strength, changed);
	}
	strength = t < POP_IN ? t / POP_IN : (t < POP_IN + hold ? 1.0f : 1.0f - (t - POP_IN - hold) / POP_OUT);
	return &s.queue[0];
}

inline const char* Heading(const Popup& p)
{
	return p.kind == PK_NEW ? "NEW OBJECTIVE" : (p.kind == PK_DONE ? "OBJECTIVE COMPLETE" : "OBJECTIVE UPDATED");
}

// ---- the key list -------------------------------------------------------------------------------------------------------------------

enum
{
	MODE_NONE = 0,
	MODE_ADVENTURE = 1,
	MODE_ROLEPLAY = 2,
};
enum
{
	IN_ADVENTURE = 1,
	IN_ROLEPLAY = 2,
	IN_BOTH = 3,
	IN_ABILITIES = 4, // only while the server shows all the ability meters
	IN_GRENADE = 8,	  // only while it shows the grenade's
};
struct KeyDef
{
	const char* command; // what the key runs
	const char* what;
	int in;
	const char* instead; // without a key: what to type in chat; NULL: the row is left out
};
inline const KeyDef* KeyDefs(int& count)
{
	static const KeyDef k[] = {
		{"+use", "Use, talk, pick up", IN_BOTH, nullptr},
		{"cl_h9_inventory", "Inventory", IN_BOTH, "no key"},
		{"arp_menu", "Roleplay menu", IN_ROLEPLAY, "/menu"},
		{"ts_character", "Characters", IN_ADVENTURE, "/character"},
		{"ts_stats", "Skills", IN_BOTH, "/stats"},
		{"objective", "Objectives", IN_ADVENTURE, "/objective"},
		{"ms_ability grenade", "Grenade", IN_BOTH | IN_GRENADE, "no key"},
		{"ms_ability class", "Class ability", IN_ADVENTURE | IN_ABILITIES, "no key"},
		{"ms_ability super", "Super", IN_ADVENTURE | IN_ABILITIES, "no key"},
		{"+alt1", "Stunt", IN_BOTH, nullptr},
		{"drop", "Drop weapon", IN_BOTH, nullptr},
		{"arp_storegun", "Store weapon", IN_ROLEPLAY, "/store"},
		{"messagemode", "Chat", IN_BOTH, nullptr},
		{"+showscores", "Scoreboard", IN_BOTH, nullptr},
	};
	count = (int)(sizeof(k) / sizeof(k[0]));
	return k;
}

// The commands that came after most players' configs were written: each is given its key once, when the player has left it free
struct FreeKey
{
	const char* key;
	const char* command;
	int in;
};
inline const FreeKey* FreeKeys(int& count)
{
	static const FreeKey k[] = {
		{"p", "ts_stats", IN_BOTH},
		{"o", "arp_storegun", IN_ROLEPLAY},
		{"j", "ms_ability grenade", IN_BOTH},
	};
	count = (int)(sizeof(k) / sizeof(k[0]));
	return k;
}
// Those of this mode not given yet (given: a bit each, cl_h9_freekeys)
inline int FreeKeysDue(int mode, int given)
{
	int n, due = 0;
	const FreeKey* k = FreeKeys(n);
	const int in = mode == MODE_ROLEPLAY ? IN_ROLEPLAY : mode == MODE_ADVENTURE ? IN_ADVENTURE : 0;
	for (int i = 0; i < n; i++)
		if ((k[i].in & in) && !(given & (1 << i)))
			due |= 1 << i;
	return due;
}

// The row of a key in this mode: what stands in the key's column ("" and false: no row). key: the name bound to it, or NULL
// abilities: 0 none of the meters is shown, 1 the grenade's, 2 all
inline bool KeyRow(const KeyDef& d, int mode, int abilities, const char* key, char* out, int size)
{
	out[0] = 0;
	if (!(d.in & (mode == MODE_ROLEPLAY ? IN_ROLEPLAY : IN_ADVENTURE)) || ((d.in & IN_ABILITIES) && abilities < 2) || ((d.in & IN_GRENADE) && abilities < 1))
		return false;
	if (!key || !key[0])
	{
		if (!d.instead)
			return false;
		snprintf(out, size, "%s", d.instead);
		return true;
	}
	snprintf(out, size, "%s", key);
	for (char* p = out; *p; p++)
		if (*p >= 'a' && *p <= 'z')
			*p -= 'a' - 'A';
	return true;
}

// Apollo RP's test of a roleplay map (ARP_Core.sma, H9_RoleplayMap), on "maps/<name>.bsp" or the name alone
inline bool RoleplayMap(const char* level)
{
	char m[128];
	const char* p = level ? level : "";
	for (const char* q = p; *q; q++)
		if (*q == '/' || *q == '\\')
			p = q + 1;
	int n = 0;
	for (; *p && n < (int)sizeof(m) - 1; p++)
		m[n++] = (*p >= 'A' && *p <= 'Z') ? (char)(*p + ('a' - 'A')) : *p;
	m[n] = 0;
	return !strncmp(m, "rp_", 3) || !strncmp(m, "tsrp_", 5) || strstr(m, "_rp_") || strstr(m, "_tsrp_");
}
} // namespace msobj
// ---- end MS objective panel's rules -----------------------------------------------------------------------------------------------
