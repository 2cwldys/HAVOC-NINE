// ---- H9 ARP inventory and exchange: what the client knows ----------------------------------------------------------------
// The data of the inventory window, the exchange window and the search window, and the decoding of the three messages that fill them,
// H9Inv, H9Trade and H9Search (the byte layouts are docs\ARP_INVENTORY.txt; D:\temp\wf\arpinv\DESIGN.md section 3 and DESIGN-M5.md are the
// contracts they were written from). It has no engine in it, so a test can feed it messages and read what it holds
// (reTS\cl_dll\tests\test_arpinv.cpp).
//
// A server is untrusted here: every count, index and string is checked and cut to the client's own limits, whatever a message says.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace arpinv
{
const int MAX_CELLS = 128;   // cells a window holds, whatever the server says
const int MAX_KINDS = 2048;  // item kinds the client keeps a name for: as many as ARP_Inventory has
const int NAME_LEN = 33;     // an item's, a player's or a character's name, 32 characters
const int DESC_LEN = 124;    // an item's description, 123 characters
const int NOTE_LEN = 124;    // a line of the status row
const int SUMMARY_LEN = 164; // the result lines of an exchange
const int OFFER_CELLS = 12;  // cells of one side's offer
const int MAX_COUNT = 9999;  // the largest count the client believes

// H9Inv ops
enum
{
	INV_OPEN = 1,
	INV_CATALOG = 2,
	INV_SLOTS = 3,
	INV_MONEY = 4,
	INV_DESC = 5,
	INV_NOTE = 6,
	INV_CLOSE = 7,
	INV_RESERVE = 8,
	INV_CARRY = 9 // byte flags (bit 0: shown); short load; short capacity (tenths of a kg each); byte slow (the percent of the capacity from which he is slower)
};

// What he carries (H9Inv CARRY, ARP_H9Carry: docs\ARP_CARRY.txt), for the line in the window's title: sent to a game that says _msinv 4 or more
struct CarryLine
{
	bool shown;   // the server has carry weight on and said so; false: no line
	int load;     // tenths of a kg
	int cap;      // tenths of a kg, 1 and up
	int slow;     // percent of the capacity from which he is slower (the line is yellow from there, red at a full load)
};

// The colour of the carry line: 0 green (under the slow point), 1 yellow (from it), 2 red (at a full load or more)
inline int CarryLevel(const CarryLine& c)
{
	if (c.cap <= 0)
		return 0;
	if (c.load >= c.cap)
		return 2;
	return (long long)c.load * 100 >= (long long)c.cap * c.slow ? 1 : 0;
}

// tenths of a kg as the line words them: "22.5", "50"
inline void CarryKg(char* out, int size, int tenths)
{
	if (tenths < 0)
		tenths = 0;
	if (tenths % 10)
		snprintf(out, size, "%d.%d", tenths / 10, tenths % 10);
	else
		snprintf(out, size, "%d", tenths / 10);
}

// MSInv ops: msscript's addition on an adventure map (docs\ARP_INVENTORY.txt, section 5, "MSInv"). A server sends it only to a game that says
// _msinv 1 in its userinfo; Apollo RP's never does, so on a roleplay map none of it is ever set and the window is as it was.
enum
{
	MS_TIERS = 1,  // byte n; n of { byte r, g, b; string name }
	MS_HEAD = 2,   // byte level; short power; byte class (255 none); string class name
	MS_KINDS = 3,  // byte n; n of { short item; byte tier (0 plain); string picture }
	MS_MARKS = 4,  // short first; byte count; count of { byte flags }
	MS_DETAIL = 5, // short item; byte tier; short rating; byte n; n of { string stat }
	MS_PERK = 6,   // short item; byte index; string name; string text
	MS_IMPLANTS = 7, // byte doctor; byte capacity; byte used; 7 of { short cell (-1 empty); short item (0 empty) } (msscript/design/implants.md, 8)
	MS_FITS = 9,   // byte n; n of { short cell; byte slot; byte cost }: his implants, installed or not, while a doctor's implant window is open (h9_arpclinic_v2.h)
	MS_ATTACH = 8  // byte grid (0 his own cells, 1 the searched grid); short first; byte count; count of { byte: bit 7 told, bits 0 to 3 what is mounted }
};
const int MS_PROTOCOL = 4;   // the userinfo key _msinv: the MSInv this client reads (3: MS_ATTACH; 4: and H9Inv CARRY, the load in the window's title)
const int CELL_ATTACH_TOLD = 0x80; // a Cell's attach: the server said what is mounted on that cell's own (MS_ATTACH)
const int MS_TIERS_MAX = 8;  // tiers the client keeps
const int MS_TIER_LEN = 16;  // a tier's name, 15 characters
const int MS_STATS = 3;      // stat lines of a rolled item
const int MS_STAT_LEN = 44;  // a stat line, 43 characters
const int MS_PERKS = 2;      // perks of a rolled item
const int MARK_WIELDED = 1;  // a cell's markers: in a weapon slot
const int MARK_WORN = 2;     // the armour worn
const int MARK_INSTALLED = 4; // an implant installed in a body slot (MSInv MARKS, MSI_MARK_INSTALLED)

// The body's slots for implants (MSInv IMPLANTS), in the order the server numbers them
const int IMP_SLOTS = 7;
inline const char* ImplantSlotName(int s)
{
	static const char* const names[IMP_SLOTS] = {"OPERATING SYSTEM", "OPTICS", "ARMS", "LEGS", "NERVOUS SYSTEM", "CIRCULATORY", "SKELETON"};
	return s >= 0 && s < IMP_SLOTS ? names[s] : "";
}
// The shorter words where the column is narrow
inline const char* ImplantSlotShort(int s)
{
	static const char* const names[IMP_SLOTS] = {"OS", "OPTICS", "ARMS", "LEGS", "NERVES", "BLOOD", "SKELETON"};
	return s >= 0 && s < IMP_SLOTS ? names[s] : "";
}

// What msscript's server said of the implants (IMPLANTS): told once, the window has the body's column, on an adventure map with implants
struct MsImplants
{
	bool told;
	bool doctor;   // install mode: a doctor's window is open, tiles may be dragged into the slots and out
	int capacity;
	int used;
	int cell[IMP_SLOTS]; // the cell each slot's implant lies in, -1 for none (the one sign of an empty slot)
	int item[IMP_SLOTS]; // its item number (a kind of the catalog), 0 when the server did not say (SlotKind looks in the cell)
};

// One of the player's implants (FITS): the cell it lies in, the slot of the body it fits and what it takes of the capacity
const int IMP_FITS = 40;
struct MsFit
{
	int cell, slot, cost;
};

// What is mounted on a gun: bits 0 to 3 of a CATALOG entry's flags byte (docs\ARP_INVENTORY.txt, section 5), TS's own bits. Bits 4 to 7 are not read.
const int ATTACH_SILENCER = 1;
const int ATTACH_LASER = 2;
const int ATTACH_FLASHLIGHT = 4;
const int ATTACH_SCOPE = 8;
const int ATTACH_KINDS = 4;     // a bit, a frame of sprites/h9_attach.spr, in this order
const int ATTACH_MASK = 15;

inline const char* AttachName(int i)
{
	static const char* const names[ATTACH_KINDS] = {"Silencer", "Laser sight", "Flashlight", "Scope"};
	return i >= 0 && i < ATTACH_KINDS ? names[i] : "";
}

// "Silencer, Scope": the names of what the bits say is mounted, "" for none. Returns how many.
inline int AttachText(int attach, char* out, int size)
{
	int n = 0, o = 0;
	if (size > 0)
		out[0] = 0;
	for (int i = 0; i < ATTACH_KINDS && size > 0; i++)
	{
		if (!(attach & (1 << i)))
			continue;
		o += snprintf(out + o, o < size ? size - o : 0, "%s%s", n ? ", " : "", AttachName(i));
		if (o >= size)
			o = size - 1;
		n++;
	}
	return n;
}

struct MsTier
{
	char name[MS_TIER_LEN];
	int r, g, b;
};

// What msscript's server has said beside H9Inv on this map.
struct MsState
{
	bool active;  // an MSInv message has been read since the map started: the pictures of msscript's own sheet are looked in too
	int tiers;
	MsTier tier[MS_TIERS_MAX];
	bool head;    // the title's words came
	int level;
	int power;
	int cls;      // the class's number, -1 none
	char className[NAME_LEN];
	// The window had two bags to switch between, the gear (msscript's) and the belongings (Apollo RP's), told by op 7. No server ever sent it,
	// and op 7 is IMPLANTS now (msscript/design/implants.md, 8): the switch stays drawn and clicked for a model that sets these, as a test does.
	bool bags;
	int bag;      // the one it shows
	char bagName[2][MS_TIER_LEN];
	MsImplants imp;
	int fits;
	MsFit fit[IMP_FITS];
};

// H9Trade ops
enum
{
	TR_INVITE = 1,
	TR_OPEN = 2,
	TR_OFFER = 3,
	TR_MONEY = 4,
	TR_SEAL = 5,
	TR_CLOSE = 6
};

// H9Search ops (the search of a handcuffed player: docs\ARP_INVENTORY.txt, docs\ARP_INVENTORY_WINDOW.txt, 7)
enum
{
	SR_OPEN = 1,
	SR_SLOTS = 2,
	SR_CLOSE = 3,
	SR_NOTE = 4,
	SR_MONEY = 5 // his wallet, so that the searcher can take money (a game that says _h9vgui 9)
};

// H9Search CLOSE reasons
enum
{
	SC_YOU_CLOSED = 0, // the answer to "h9inv s close"
	SC_FREED = 1,      // he is no longer handcuffed or jailed
	SC_DIED = 2,
	SC_LEFT = 3,       // he left the game, or his character was loaded again
	SC_RANGE = 4,      // the searcher moved away from him
	SC_YOU = 5,        // the searcher died, was handcuffed, or lost his own inventory window to the server
	SC_MAP = 6,        // the map is changing, or the search was switched off
	SC_BODY = 7,       // the body is gone
	SC_THING = 8       // the container is gone (a ship that left)
};

// The words of a search that has ended, for the status row; none for one the player closed himself.
inline const char* SearchCloseText(int reason)
{
	switch (reason)
	{
	case SC_YOU_CLOSED: return "";
	case SC_FREED: return "The search ended: he is free.";
	case SC_DIED: return "The search ended: he died.";
	case SC_LEFT: return "The search ended: he left.";
	case SC_RANGE: return "The search ended: you moved away.";
	case SC_BODY: return "The body is gone.";
	case SC_THING: return "It is gone.";
	default: return "The search ended.";
	}
}

// H9Trade CLOSE reasons
enum
{
	TC_DONE = 0,
	TC_YOU_WITHDREW = 1,
	TC_THEY_WITHDREW = 2,
	TC_DECLINED = 3,
	TC_LAPSED = 4,
	TC_RANGE = 5,
	TC_YOU_DIED = 6,
	TC_THEY_DIED = 7,
	TC_DISCONNECTED = 8,
	TC_JAILED = 9,
	TC_YOUR_FULL = 10,
	TC_THEIR_FULL = 11,
	TC_CHECK_FAILED = 12,
	TC_MAP = 13,
	TC_BUSY = 14,
	TC_TIMEOUT = 15
};

// A reader over one message: little-endian, never past the end.
struct Reader
{
	const unsigned char* p;
	int n;
	int i;
	bool ok;

	Reader(const void* buf, int size) : p((const unsigned char*)buf), n(size < 0 ? 0 : size), i(0), ok(buf != nullptr) {}

	int Byte()
	{
		if (!ok || i + 1 > n)
		{
			ok = false;
			return 0;
		}
		return p[i++];
	}
	int Short() // signed 16 bit, as the engine's READ_SHORT
	{
		if (!ok || i + 2 > n)
		{
			ok = false;
			return 0;
		}
		const int v = (int)(int16_t)(uint16_t)(p[i] | (p[i + 1] << 8));
		i += 2;
		return v;
	}
	int Long() // signed 32 bit
	{
		if (!ok || i + 4 > n)
		{
			ok = false;
			return 0;
		}
		const uint32_t v = (uint32_t)p[i] | ((uint32_t)p[i + 1] << 8) | ((uint32_t)p[i + 2] << 16) | ((uint32_t)p[i + 3] << 24);
		i += 4;
		return (int)v;
	}
	// A NUL-terminated string cut to size - 1 characters; the rest of a longer one is skipped. A string that never ends is not ok.
	void String(char* out, int size)
	{
		int o = 0;
		bool ended = false;
		while (ok && i < n)
		{
			const char c = (char)p[i++];
			if (c == 0)
			{
				ended = true;
				break;
			}
			if (o < size - 1)
				// ASCII, and the credit sign (the byte 0xA2, which TSHud_DrawString draws); any other byte a server sends is a "?"
				out[o++] = ((c >= 32 && c < 127) || (unsigned char)c == 0xA2) ? c : '?';
		}
		out[o] = 0;
		if (!ended)
			ok = false;
	}
};

inline int ClampInt(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

struct Kind
{
	bool used;
	int id;
	int stackMax;
	char name[NAME_LEN];
	char desc[DESC_LEN];
	bool haveDesc;
	// MSInv's (none of it on a roleplay map)
	int tier;                // 0 plain, else a tier of MsState::tier, from 1
	char icon[NAME_LEN];     // the name the picture is found by ("AK47" for "Fine AK47 (equipped)"), "" the kind's name
	bool haveDetail;         // the roll's parts came (with the description): Model::Detail has them
	unsigned char attach;    // what is mounted on a gun (ATTACH_*): the CATALOG entry's flags (a byte: it fits beside haveDetail, the model stays its size)
};

// A rolled item's parts (MSInv DETAIL and PERK), kept for the last MS_DETAILS items asked about: the model is a value the tests copy, and the parts of
// every kind would make it too large for a stack.
const int MS_DETAILS = 16;
struct MsDetail
{
	int id; // the kind's, 0 free
	int rating;
	int nstats;
	char stats[MS_STATS][MS_STAT_LEN];
	int nperks;
	char perkName[MS_PERKS][NAME_LEN];
	char perkText[MS_PERKS][DESC_LEN];
};

struct Cell
{
	int kind;     // 0 empty
	int n;
	int reserved; // held by an open exchange
	int marks;    // MARK_WIELDED, MARK_WORN (MSInv)
	int attach;   // CELL_ATTACH_TOLD and what is mounted on this cell's own (MS_ATTACH); 0: not told, the kind's (the CATALOG flags)
};

struct Offer
{
	int kind; // 0 empty
	int n;
	char name[NAME_LEN];
};

struct Trade
{
	bool open;
	char partner[NAME_LEN];
	int wallet;     // this player's wallet when the window opened
	int cells;      // cells a side's offer has
	bool credits;
	Offer mine[OFFER_CELLS];
	Offer theirs[OFFER_CELLS];
	int myMoney;
	int theirMoney;
	bool mySealed;
	bool theirSealed;
	float lockUntil; // client time before which this player's seal cannot be pressed

	bool invite;
	char inviter[NAME_LEN];
	float inviteUntil;

	bool result; // the result overlay of an exchange that has just closed
	int reason;
	char summary[SUMMARY_LEN];
	float resultUntil;
};

// The search of a handcuffed player: his cells, as he sees them in his own window, beside the searcher's own.
// A crafting bench (ARP_H9Craft, docs\ARP_CRAFTING.txt): what lies on its nine tiles, what that makes, and the bench's recipes. The things on the tiles
// stay in the inventory, held (Cell::reserved), until the server says that the work is done.
const int CRAFT_CELLS = 9;     // three by three
const int CRAFT_RECIPES = 64;  // a bench's recipes at most
const int CRAFT_NEED_LEN = 48; // what is missing for one
enum CraftOp // H9Craft's first byte
{
	CO_OPEN = 1,
	CO_RECIPES = 2,
	CO_GRID = 3,
	CO_RESULT = 4,
	CO_WORK = 5,
	CO_CLOSE = 6,
	CO_SKILL = 7
};
enum CraftState
{
	CR_READY = 0,   // everything is at hand
	CR_MISSING = 1, // something is missing
	CR_LEVEL = 2    // the Crafting level is too low
};
struct CraftRecipe
{
	char name[NAME_LEN];
	int kind;  // the item it makes, 0 for one that has an effect alone
	int state; // CraftState
	bool pattern; // its things have to lie in its pattern
	char need[CRAFT_NEED_LEN];
};
struct Craft
{
	bool open;
	char name[NAME_LEN]; // the bench's
	int level, levelPct; // the player's Crafting level, and how far he is to the next (0 to 100); level -1: the server has none
	Cell grid[CRAFT_CELLS];
	// what the tiles make now
	bool match;
	char what[NAME_LEN]; // the recipe's name
	int outKind, outN;
	char effect[CRAFT_NEED_LEN]; // what it does beside the item or in its place
	int times;           // how often the tiles' stacks are enough for it
	int secs, chance, price, needLevel;
	char why[CRAFT_NEED_LEN]; // why it cannot be made now; empty when it can
	// the work
	float workFrom, workTo; // its bar; workTo 0: none
	int workLeft;           // how many are still to be made, this one among them
	CraftRecipe recipes[CRAFT_RECIPES];
	int nrecipes;
};

struct Search
{
	bool open;
	bool over;         // his cells are over capacity
	bool body;         // a dead player's body: what he carried
	bool store;        // a hold or a crate: things go in as well
	bool takeall;      // the server knows "h9inv s all"
	bool smove;        // the server knows "h9inv s move": a tile moves inside the container
	int cells;         // the length of his grid
	int money;         // his wallet as the server last told it, -1 when it has not: the window has no money row then
	char name[NAME_LEN];
	Cell theirs[MAX_CELLS];
};

struct Model
{
	bool open;
	int flags;
	int slots;      // cells shown
	int wallet;
	int bank;
	char name[NAME_LEN];
	char job[NAME_LEN];
	bool credits;   // the money is called credits
	bool over;      // over capacity
	bool unlimited;
	CarryLine carry;  // the load, in the title (H9Inv CARRY)
	Cell cells[MAX_CELLS];
	Kind kinds[MAX_KINDS];
	Trade trade;
	Search search;
	Craft craft;
	MsState ms;
	MsDetail msDetails[MS_DETAILS];
	int msDetailNext;

	char note[NOTE_LEN];
	int noteLevel;
	float noteUntil;

	// what a test or the command can say of the messages read
	int msgsInv, msgsTrade, msgsSearch, msgsBad;
	int msgsCraft, lastOpCraft;
	int lastOpInv, lastOpTrade, lastOpSearch;
	int msgsMs, lastOpMs;

	Model() { Clear(); }

	void ClearTrade()
	{
		memset(&trade, 0, sizeof(trade));
		trade.cells = OFFER_CELLS;
	}

	void ClearCraft()
	{
		memset(&craft, 0, sizeof(craft));
	}
	int CraftUsed() const // the tiles of the bench that hold something
	{
		int n = 0;
		for (int i = 0; i < CRAFT_CELLS; i++)
			if (craft.grid[i].kind != 0)
				n++;
		return n;
	}
	void ClearSearch()
	{
		memset(&search, 0, sizeof(search));
		search.money = -1;
	}

	void ClearCells()
	{
		memset(cells, 0, sizeof(cells));
	}

	void ClearImplants()
	{
		memset(&ms.imp, 0, sizeof(ms.imp));
		for (int k = 0; k < IMP_SLOTS; k++)
			ms.imp.cell[k] = -1;
	}

	// The body slot a cell's implant is installed in, -1 for none
	int SlotOfCell(int cell) const
	{
		if (!ms.imp.told || cell < 0)
			return -1;
		for (int k = 0; k < IMP_SLOTS; k++)
			if (ms.imp.cell[k] == cell)
				return k;
		return -1;
	}

	// A body slot holds an implant: its cell is told (an item number of 0 does not make it empty)
	bool SlotFilled(int k) const
	{
		return ms.imp.told && k >= 0 && k < IMP_SLOTS && ms.imp.cell[k] >= 0 && ms.imp.cell[k] < MAX_CELLS;
	}

	// The kind a slot's implant is shown as: the item number the server sent, else its cell's kind; 0 for none
	int SlotKind(int k) const
	{
		if (!SlotFilled(k))
			return 0;
		return ms.imp.item[k] > 0 ? ms.imp.item[k] : cells[ms.imp.cell[k]].kind;
	}

	// A new map or a new server: everything is forgotten.
	void Clear()
	{
		open = false;
		flags = 0;
		slots = 0;
		wallet = 0;
		bank = 0;
		name[0] = 0;
		job[0] = 0;
		credits = true;
		over = false;
		unlimited = false;
		memset(&carry, 0, sizeof(carry));
		ClearCells();
		memset(kinds, 0, sizeof(kinds));
		ClearTrade();
		ClearSearch(); ClearCraft();
		memset(&ms, 0, sizeof(ms));
		ms.cls = -1;
		ClearImplants();
		memset(msDetails, 0, sizeof(msDetails));
		msDetailNext = 0;
		note[0] = 0;
		noteLevel = 0;
		noteUntil = 0.0f;
		msgsInv = msgsTrade = msgsSearch = msgsBad = 0;
		lastOpInv = lastOpTrade = lastOpSearch = 0;
		msgsMs = lastOpMs = 0;
	}

	Kind* FindKind(int id)
	{
		if (id <= 0)
			return nullptr;
		// a kind stands at its number, or in the next free place after it; none is ever taken out alone
		for (int i = 0; i < MAX_KINDS; i++)
		{
			Kind& k = kinds[(id + i) % MAX_KINDS];
			if (!k.used)
				return nullptr;
			if (k.id == id)
				return &k;
		}
		return nullptr;
	}

	const Kind* FindKind(int id) const
	{
		return const_cast<Model*>(this)->FindKind(id);
	}

	Kind* SetKind(int id, int stackMax, const char* nm, int attach = 0)
	{
		Kind* k = FindKind(id);
		if (!k)
		{
			for (int i = 0; i < MAX_KINDS && !k; i++)
				if (!kinds[(id + i) % MAX_KINDS].used)
					k = &kinds[(id + i) % MAX_KINDS];
			if (!k)
				k = &kinds[id % MAX_KINDS]; // the table is full: the one in its place goes
			memset(k, 0, sizeof(*k));
		}
		else if (0 != strncmp(k->name, nm, NAME_LEN - 1) || k->attach != (attach & ATTACH_MASK))
		{
			// the number names another thing now (msscript names a rolled cell's entry by the copy in it), or the same with other attachments, whose
			// description says them: what was told of the last is not this one's
			k->haveDesc = false;
			k->desc[0] = 0;
			k->haveDetail = false;
		}
		k->used = true;
		k->id = id;
		k->stackMax = ClampInt(stackMax, 1, MAX_COUNT);
		strncpy(k->name, nm, NAME_LEN - 1);
		k->name[NAME_LEN - 1] = 0;
		k->attach = (unsigned char)(attach & ATTACH_MASK);
		return k;
	}

	// What is mounted on a kind's gun (ATTACH_*), 0 for none or a kind not known
	int AttachOf(int id) const
	{
		const Kind* k = FindKind(id);
		return k ? k->attach : 0;
	}

	const char* KindName(int id) const
	{
		const Kind* k = FindKind(id);
		return k ? k->name : "ITEM";
	}

	// The tier of a kind (MSInv), nullptr for a plain one or one whose tier the server has not described.
	const MsTier* TierOf(int id) const
	{
		const Kind* k = FindKind(id);
		return (k && k->tier > 0 && k->tier <= ms.tiers) ? &ms.tier[k->tier - 1] : nullptr;
	}

	// The parts of a rolled item, nullptr when they have not come (or have been let go for others since).
	const MsDetail* Detail(int id) const
	{
		const Kind* k = FindKind(id);
		if (!k || !k->haveDetail)
			return nullptr;
		for (int i = 0; i < MS_DETAILS; i++)
			if (msDetails[i].id == id)
				return &msDetails[i];
		return nullptr;
	}

	// The place for a kind's parts: its own, else the oldest; the kind that had that one asks again when it is next selected.
	MsDetail* DetailSlot(int id)
	{
		for (int i = 0; i < MS_DETAILS; i++)
			if (msDetails[i].id == id)
				return &msDetails[i];
		MsDetail* d = &msDetails[msDetailNext];
		msDetailNext = (msDetailNext + 1) % MS_DETAILS;
		Kind* old = d->id ? FindKind(d->id) : nullptr;
		if (old)
		{
			old->haveDetail = false;
			old->haveDesc = false;
		}
		memset(d, 0, sizeof(*d));
		d->id = id;
		return d;
	}

	// What a cell's tile shows mounted: what the server said of that cell (MS_ATTACH), else the kind's CATALOG flags.
	int CellAttach(const Cell& c) const
	{
		return (c.attach & CELL_ATTACH_TOLD) ? (c.attach & ATTACH_MASK) : AttachOf(c.kind);
	}

	// The kind's picture was named by MSInv (KINDS): msscript's sheet is the one to look in first. An item that MSInv never named (Apollo RP's own)
	// keeps H9's picture, also on a map whose server speaks MSInv.
	bool HasMsPicture(int id) const
	{
		const Kind* k = FindKind(id);
		return k && k->icon[0];
	}

	// The name an item's picture is found by: the one MSInv gave, else its name.
	const char* PictureName(int id) const
	{
		const Kind* k = FindKind(id);
		return (k && k->icon[0]) ? k->icon : KindName(id);
	}

	// An item's name on a tile that carries a marker: msscript names an equipped item "<name> (equipped)", which the marker says already.
	void ShownName(int id, int marks, char* out, int size) const
	{
		snprintf(out, size, "%s", KindName(id));
		const char* tail = " (equipped)";
		const int n = (int)strlen(out), t = (int)strlen(tail);
		if (marks && n > t && 0 == strcmp(out + n - t, tail))
			out[n - t] = 0;
	}

	// The short name of a tile that has no room for ShownName: without the tier's word before it ("Sound Beretta 92F" is "Beretta 92F"), the tile's border
	// showing the tier and the panel keeping the whole name. A name that does not start with the tier's word stays whole.
	void TileName(int id, int marks, char* out, int size) const
	{
		ShownName(id, marks, out, size);
		const MsTier* t = TierOf(id);
		if (!t || !t->name[0])
			return;
		const int n = (int)strlen(t->name);
		if (0 == strncmp(out, t->name, n) && out[n] == ' ' && out[n + 1])
			memmove(out, out + n + 1, strlen(out + n + 1) + 1);
	}

	// MSInv. A message is checked as H9Inv's are; one that is not whole changes nothing it had not read before it broke off.
	void OnMs(const void* buf, int size, float now)
	{
		(void)now;
		Reader r(buf, size);
		const int op = r.Byte();
		if (!r.ok)
		{
			msgsBad++;
			return;
		}
		msgsMs++;
		lastOpMs = op;
		ms.active = true;
		switch (op)
		{
		case MS_TIERS:
		{
			const int count = r.Byte();
			MsTier t[MS_TIERS_MAX];
			int n = 0;
			for (int k = 0; k < count && r.ok; k++)
			{
				MsTier one;
				one.r = r.Byte();
				one.g = r.Byte();
				one.b = r.Byte();
				r.String(one.name, sizeof(one.name));
				if (r.ok && n < MS_TIERS_MAX)
					t[n++] = one;
			}
			if (!r.ok)
			{
				msgsBad++;
				return;
			}
			memcpy(ms.tier, t, sizeof(t));
			ms.tiers = n;
			return;
		}
		case MS_IMPLANTS:
		{
			MsImplants n;
			memset(&n, 0, sizeof(n));
			n.doctor = r.Byte() != 0;
			n.capacity = r.Byte();
			n.used = r.Byte();
			for (int k = 0; k < IMP_SLOTS; k++)
			{
				const int cell = r.Short();
				const int item = r.Short();
				// a slot is filled when its cell is one the window can hold; -1 is empty. The item number may be 0 with a real cell (Apollo RP's
				// own window in use): the cell's kind says what it is then
				const bool filled = cell >= 0 && cell < MAX_CELLS;
				n.cell[k] = filled ? cell : -1;
				n.item[k] = filled && item > 0 ? item : 0;
			}
			if (!r.ok)
			{
				msgsBad++;
				return;
			}
			n.told = true;
			ms.imp = n;
			return;
		}
		case MS_FITS:
		{
			const int count = r.Byte();
			MsFit f[IMP_FITS];
			int n = 0;
			for (int k = 0; k < count && r.ok; k++)
			{
				MsFit one;
				one.cell = r.Short();
				one.slot = r.Byte();
				one.cost = r.Byte();
				if (r.ok && n < IMP_FITS && one.cell >= 0 && one.cell < MAX_CELLS && one.slot < IMP_SLOTS)
					f[n++] = one;
			}
			if (!r.ok)
			{
				msgsBad++;
				return;
			}
			memcpy(ms.fit, f, sizeof(MsFit) * n);
			ms.fits = n;
			return;
		}
		case MS_HEAD:
		{
			const int level = r.Byte();
			const int power = r.Short();
			const int cls = r.Byte();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok)
			{
				msgsBad++;
				return;
			}
			ms.head = true;
			ms.level = level;
			ms.power = power < 0 ? 0 : power;
			ms.cls = cls == 255 ? -1 : cls;
			memcpy(ms.className, nm, sizeof(ms.className));
			return;
		}
		case MS_KINDS:
		{
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int id = r.Short();
				const int tier = r.Byte();
				char pic[NAME_LEN];
				r.String(pic, sizeof(pic));
				Kind* kd = r.ok ? FindKind(id) : nullptr;
				if (!kd)
					continue;
				if (kd->tier != tier)
					kd->haveDetail = false;
				kd->tier = ClampInt(tier, 0, MS_TIERS_MAX);
				memcpy(kd->icon, pic, sizeof(kd->icon));
			}
			if (!r.ok)
				msgsBad++;
			return;
		}
		case MS_MARKS:
		{
			const int first = r.Short();
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int m = r.Byte();
				const int at = first + k;
				if (r.ok && at >= 0 && at < MAX_CELLS)
					cells[at].marks = cells[at].kind ? (m & (MARK_WIELDED | MARK_WORN | MARK_INSTALLED)) : 0;
			}
			if (!r.ok)
				msgsBad++;
			return;
		}
		case MS_ATTACH:
		{
			const int grid = r.Byte();
			const int first = r.Short();
			const int count = r.Byte();
			Cell* g = grid == 0 ? cells : (grid == 1 ? search.theirs : nullptr);
			for (int k = 0; k < count && r.ok; k++)
			{
				const int a = r.Byte();
				const int at = first + k;
				if (r.ok && g && at >= 0 && at < MAX_CELLS)
					g[at].attach = g[at].kind ? (a & (CELL_ATTACH_TOLD | ATTACH_MASK)) : 0;
			}
			if (!r.ok || !g)
				msgsBad++;
			return;
		}
		case MS_DETAIL:
		{
			const int id = r.Short();
			const int tier = r.Byte();
			const int rating = r.Short();
			const int count = r.Byte();
			char st[MS_STATS][MS_STAT_LEN];
			int n = 0;
			for (int k = 0; k < count && r.ok; k++)
			{
				char line[MS_STAT_LEN];
				r.String(line, sizeof(line));
				if (r.ok && n < MS_STATS)
					memcpy(st[n++], line, sizeof(line));
			}
			Kind* kd = FindKind(id);
			if (!r.ok || !kd)
			{
				if (!r.ok)
					msgsBad++;
				return;
			}
			kd->tier = ClampInt(tier, 0, MS_TIERS_MAX);
			MsDetail* d = DetailSlot(id);
			d->rating = rating < 0 ? 0 : rating;
			d->nstats = n;
			memcpy(d->stats, st, sizeof(st));
			d->nperks = 0; // the PERKs follow
			kd->haveDetail = true;
			return;
		}
		case MS_PERK:
		{
			const int id = r.Short();
			const int idx = r.Byte();
			char nm[NAME_LEN], text[DESC_LEN];
			r.String(nm, sizeof(nm));
			r.String(text, sizeof(text));
			MsDetail* d = (r.ok && Detail(id)) ? DetailSlot(id) : nullptr; // the DETAIL comes first
			if (!r.ok || !d || idx < 0 || idx >= MS_PERKS)
			{
				msgsBad++;
				return;
			}
			memcpy(d->perkName[idx], nm, sizeof(nm));
			memcpy(d->perkText[idx], text, sizeof(text));
			if (d->nperks < idx + 1)
				d->nperks = idx + 1;
			return;
		}
		default:
			msgsBad++;
			return;
		}
	}

	int Used() const // cells that hold something
	{
		int u = 0;
		for (int i = 0; i < slots && i < MAX_CELLS; i++)
			if (cells[i].kind != 0)
				u++;
		return u;
	}

	int SearchUsed() const // the cells of the searched player's grid that hold something
	{
		int u = 0;
		for (int i = 0; i < search.cells && i < MAX_CELLS; i++)
			if (search.theirs[i].kind != 0)
				u++;
		return u;
	}

	void SetNote(const char* text, int level, float now)
	{
		strncpy(note, text, NOTE_LEN - 1);
		note[NOTE_LEN - 1] = 0;
		noteLevel = level;
		noteUntil = now + 6.0f;
	}

	// H9Inv. Returns true when the window should now be open (op OPEN) and false otherwise; a CLOSE sets open to false.
	bool OnInv(const void* buf, int size, float now)
	{
		Reader r(buf, size);
		const int op = r.Byte();
		if (!r.ok)
		{
			msgsBad++;
			return false;
		}
		msgsInv++;
		lastOpInv = op;
		switch (op)
		{
		case INV_OPEN:
		{
			const int fl = r.Byte();
			const int sl = r.Short();
			const int w = r.Long();
			const int b = r.Long();
			char nm[NAME_LEN], jb[NAME_LEN];
			r.String(nm, sizeof(nm));
			r.String(jb, sizeof(jb));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			flags = fl;
			over = (fl & 1) != 0;
			unlimited = (fl & 2) != 0;
			credits = (fl & 4) != 0;
			slots = ClampInt(sl, 0, MAX_CELLS);
			wallet = w < 0 ? 0 : w;
			bank = b < 0 ? 0 : b;
			memcpy(name, nm, sizeof(name));
			memcpy(job, jb, sizeof(job));
			ClearCells();
			if (!open)
				memset(&carry, 0, sizeof(carry)); // a window that opens waits for its CARRY; a second OPEN keeps the line it has
			open = true;
			return true;
		}
		case INV_CATALOG:
		{
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int id = r.Short();
				const int sm = r.Short();
				const int fl = r.Byte(); // flags: bits 0 to 3 what is mounted on a gun
				char nm[NAME_LEN];
				r.String(nm, sizeof(nm));
				if (r.ok && id > 0)
					SetKind(id, sm, nm, fl & ATTACH_MASK);
			}
			if (!r.ok)
				msgsBad++;
			return false;
		}
		case INV_SLOTS:
		{
			const int first = r.Short();
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int kind = r.Short();
				const int n = r.Short();
				const int at = first + k;
				if (!r.ok || at < 0 || at >= MAX_CELLS)
					continue;
				if (at >= slots)
					slots = at + 1;
				const int was = cells[at].kind;
				cells[at].kind = (kind > 0 && n > 0) ? kind : 0;
				cells[at].n = (kind > 0 && n > 0) ? ClampInt(n, 1, MAX_COUNT) : 0;
				if (cells[at].kind != was)
					cells[at].attach = 0; // another item: the kind's flags until the server says what is on it
				if (cells[at].kind == 0)
				{
					cells[at].reserved = 0;
					cells[at].marks = 0;
				}
			}
			if (!r.ok)
				msgsBad++;
			return false;
		}
		case INV_MONEY:
		{
			const int w = r.Long();
			const int b = r.Long();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			wallet = w < 0 ? 0 : w;
			bank = b < 0 ? 0 : b;
			return false;
		}
		case INV_DESC:
		{
			const int id = r.Short();
			char text[DESC_LEN];
			r.String(text, sizeof(text));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			Kind* k = FindKind(id);
			if (k)
			{
				memcpy(k->desc, text, sizeof(k->desc));
				k->haveDesc = true;
			}
			return false;
		}
		case INV_NOTE:
		{
			const int level = r.Byte();
			char text[NOTE_LEN];
			r.String(text, sizeof(text));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			SetNote(text, level ? 1 : 0, now);
			return false;
		}
		case INV_CLOSE:
			open = false;
			memset(&carry, 0, sizeof(carry));
			ClearSearch(); ClearCraft(); // the search stands beside the inventory window: it goes with it
			return false;
		case INV_CARRY:
		{
			const int fl = r.Byte();
			const int load = r.Short();
			const int cap = r.Short();
			const int slow = r.Byte();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			carry.shown = (fl & 1) != 0 && cap > 0;
			carry.load = ClampInt(load, 0, 32767);
			carry.cap = ClampInt(cap, carry.shown ? 1 : 0, 32767);
			carry.slow = ClampInt(slow, 0, 255);
			return false;
		}
		case INV_RESERVE:
		{
			const int first = r.Short();
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int n = r.Short();
				const int at = first + k;
				if (r.ok && at >= 0 && at < MAX_CELLS)
					cells[at].reserved = ClampInt(n, 0, MAX_COUNT);
			}
			if (!r.ok)
				msgsBad++;
			return false;
		}
		default:
			msgsBad++;
			return false;
		}
	}

	// H9Trade. Returns true when a window should now open (OPEN) or an invitation arrived (INVITE), so the glue can react.
	bool OnTrade(const void* buf, int size, float now)
	{
		Reader r(buf, size);
		const int op = r.Byte();
		if (!r.ok)
		{
			msgsBad++;
			return false;
		}
		msgsTrade++;
		lastOpTrade = op;
		switch (op)
		{
		case TR_INVITE:
		{
			const int secs = r.Byte();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			trade.invite = true;
			memcpy(trade.inviter, nm, sizeof(trade.inviter));
			trade.inviteUntil = now + (float)ClampInt(secs, 1, 30);
			return true;
		}
		case TR_OPEN:
		{
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			const int w = r.Long();
			const int cells = r.Byte();
			const int fl = r.Byte();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			ClearTrade();
			trade.open = true;
			memcpy(trade.partner, nm, sizeof(trade.partner));
			trade.wallet = w < 0 ? 0 : w;
			trade.cells = ClampInt(cells, 1, OFFER_CELLS);
			trade.credits = (fl & 1) != 0;
			return true;
		}
		case TR_OFFER:
		{
			const int side = r.Byte();
			const int idx = r.Byte();
			const int kind = r.Short();
			const int n = r.Short();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok || idx < 0 || idx >= OFFER_CELLS)
			{
				msgsBad++;
				return false;
			}
			Offer& o = (side == 0) ? trade.mine[idx] : trade.theirs[idx];
			o.kind = (kind > 0 && n > 0) ? kind : 0;
			o.n = o.kind ? ClampInt(n, 1, MAX_COUNT) : 0;
			memcpy(o.name, nm, sizeof(o.name));
			if (o.kind && !o.name[0])
				strncpy(o.name, KindName(o.kind), NAME_LEN - 1);
			return false;
		}
		case TR_MONEY:
		{
			const int side = r.Byte();
			const int amount = r.Long();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			if (side == 0)
				trade.myMoney = amount < 0 ? 0 : amount;
			else
				trade.theirMoney = amount < 0 ? 0 : amount;
			return false;
		}
		case TR_SEAL:
		{
			const int mine = r.Byte();
			const int theirs = r.Byte();
			const int lock = r.Byte();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			trade.mySealed = mine != 0;
			trade.theirSealed = theirs != 0;
			trade.lockUntil = now + (float)lock / 10.0f;
			return false;
		}
		case TR_CLOSE:
		{
			const int reason = r.Byte();
			char text[SUMMARY_LEN];
			r.String(text, sizeof(text));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			const bool wasInvite = trade.invite && !trade.open;
			ClearTrade();
			trade.result = true;
			trade.reason = reason;
			memcpy(trade.summary, text, sizeof(trade.summary));
			trade.resultUntil = now + (reason == TC_DONE ? 6.0f : 4.0f);
			(void)wasInvite;
			return false;
		}
		default:
			msgsBad++;
			return false;
		}
	}

	// H9Search. Returns true when the window should now be open (OPEN: a second OPEN while it is open replaces the header and starts his cells again,
	// which is how a search of another player, or a snapshot sent again, arrives).
	bool OnSearch(const void* buf, int size, float now)
	{
		Reader r(buf, size);
		const int op = r.Byte();
		if (!r.ok)
		{
			msgsBad++;
			return false;
		}
		msgsSearch++;
		lastOpSearch = op;
		switch (op)
		{
		case SR_OPEN:
		{
			const int fl = r.Byte();
			const int cl = r.Short();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			ClearSearch();
			search.open = true;
			search.over = (fl & 1) != 0;
			search.body = (fl & 2) != 0;
			search.store = (fl & 4) != 0;
			search.takeall = (fl & 8) != 0;
			search.smove = (fl & 16) != 0;
			search.cells = ClampInt(cl, 0, MAX_CELLS);
			memcpy(search.name, nm, sizeof(search.name));
			return true;
		}
		case SR_SLOTS:
		{
			const int first = r.Short();
			const int count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				const int kind = r.Short();
				const int n = r.Short();
				const int at = first + k;
				if (!r.ok || !search.open || at < 0 || at >= MAX_CELLS)
					continue;
				if (at >= search.cells)
					search.cells = at + 1;
				if (search.theirs[at].kind != ((kind > 0 && n > 0) ? kind : 0))
					search.theirs[at].attach = 0;
				search.theirs[at].kind = (kind > 0 && n > 0) ? kind : 0;
				search.theirs[at].n = (kind > 0 && n > 0) ? ClampInt(n, 1, MAX_COUNT) : 0;
				search.theirs[at].reserved = 0;
			}
			if (!r.ok)
				msgsBad++;
			return false;
		}
		case SR_CLOSE:
		{
			const int reason = r.Byte();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			const bool was = search.open;
			ClearSearch();
			if (was)
			{
				const char* text = SearchCloseText(reason);
				if (text[0])
					SetNote(text, 1, now);
			}
			return false;
		}
		case SR_NOTE:
		{
			const int level = r.Byte();
			char text[NOTE_LEN];
			r.String(text, sizeof(text));
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			SetNote(text, level ? 1 : 0, now);
			return false;
		}
		case SR_MONEY:
		{
			const int wallet = r.Long();
			if (!r.ok)
			{
				msgsBad++;
				return false;
			}
			if (search.open)
				search.money = wallet < 0 ? 0 : wallet;
			return false;
		}
		default:
			msgsBad++;
			return false;
		}
	}

	// H9Craft (ARP_H9Craft.sma has the form of every op). Returns true for an OPEN.
	bool OnCraft(const void* buf, int size, float now)
	{
		Reader r(buf, size);
		const int op = r.Byte();
		if (!r.ok || (op != CO_OPEN && !craft.open && op != CO_CLOSE))
		{
			msgsBad += !r.ok;
			return false;
		}
		msgsCraft++;
		lastOpCraft = op;
		switch (op)
		{
		case CO_OPEN:
		{
			r.Byte(); // flags: none yet
			const int level = r.Short(), pct = r.Byte(), n = r.Byte();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok)
				break;
			ClearCraft();
			craft.open = true;
			craft.level = level;
			craft.levelPct = ClampInt(pct, 0, 100);
			craft.nrecipes = ClampInt(n, 0, CRAFT_RECIPES);
			memcpy(craft.name, nm, sizeof(craft.name));
			return true;
		}
		case CO_RECIPES:
		{
			const int first = r.Byte(), count = r.Byte();
			for (int k = 0; k < count && r.ok; k++)
			{
				CraftRecipe e;
				memset(&e, 0, sizeof(e));
				e.kind = r.Short();
				const int state = r.Byte();
				e.state = ClampInt(state & 15, CR_READY, CR_LEVEL);
				e.pattern = (state & 16) != 0;
				r.String(e.name, sizeof(e.name));
				r.String(e.need, sizeof(e.need));
				if (r.ok && first + k < craft.nrecipes)
					craft.recipes[first + k] = e;
			}
			if (r.ok)
				return false;
			break;
		}
		case CO_GRID:
		{
			Cell grid[CRAFT_CELLS];
			memset(grid, 0, sizeof(grid));
			for (int i = 0; i < CRAFT_CELLS; i++)
			{
				const int kind = r.Short(), n = r.Short();
				grid[i].kind = (kind > 0 && n > 0) ? kind : 0;
				grid[i].n = grid[i].kind ? ClampInt(n, 1, MAX_COUNT) : 0;
			}
			if (!r.ok)
				break;
			memcpy(craft.grid, grid, sizeof(craft.grid));
			return false;
		}
		case CO_RESULT:
		{
			const bool any = (r.Byte() & 1) != 0;
			if (!r.ok)
				break;
			if (!any)
			{
				craft.match = false;
				craft.times = 0;
				craft.why[0] = craft.what[0] = craft.effect[0] = 0;
				return false;
			}
			const int kind = r.Short(), n = r.Short(), times = r.Short(), secs = r.Short(), chance = r.Byte(), price = r.Long(), level = r.Byte();
			char what[NAME_LEN], effect[CRAFT_NEED_LEN], why[CRAFT_NEED_LEN];
			r.String(what, sizeof(what));
			r.String(effect, sizeof(effect));
			r.String(why, sizeof(why));
			if (!r.ok)
				break;
			craft.match = true;
			craft.outKind = kind > 0 ? kind : 0;
			craft.outN = ClampInt(n, 0, MAX_COUNT);
			craft.times = times < 0 ? 0 : times;
			craft.secs = secs;
			craft.chance = ClampInt(chance, 0, 100);
			craft.price = price < 0 ? 0 : price;
			craft.needLevel = level;
			memcpy(craft.what, what, sizeof(craft.what));
			memcpy(craft.effect, effect, sizeof(craft.effect));
			memcpy(craft.why, why, sizeof(craft.why));
			return false;
		}
		case CO_WORK:
		{
			const int all = r.Short(), done = r.Short(), left = r.Byte();
			if (!r.ok)
				break;
			craft.workFrom = all > 0 ? now - done / 10.0f : 0.0f;
			craft.workTo = all > 0 ? craft.workFrom + all / 10.0f : 0.0f;
			craft.workLeft = all > 0 ? left : 0;
			return false;
		}
		case CO_CLOSE:
			ClearCraft();
			return false;
		case CO_SKILL:
		{
			const int level = r.Short(), pct = r.Byte();
			if (!r.ok)
				break;
			craft.level = level;
			craft.levelPct = ClampInt(pct, 0, 100);
			return false;
		}
		}
		msgsBad++;
		return false;
	}
};

// The words of a close reason.
inline const char* CloseReasonText(int reason)
{
	switch (reason)
	{
	case TC_DONE: return "EXCHANGE COMPLETE";
	case TC_YOU_WITHDREW: return "YOU WITHDREW FROM THE EXCHANGE";
	case TC_THEY_WITHDREW: return "THEY WITHDREW FROM THE EXCHANGE";
	case TC_DECLINED: return "THE OFFER WAS DECLINED";
	case TC_LAPSED: return "THE OFFER LAPSED";
	case TC_RANGE: return "EXCHANGE CANCELLED: OUT OF RANGE";
	case TC_YOU_DIED: return "EXCHANGE CANCELLED: YOU DIED";
	case TC_THEY_DIED: return "EXCHANGE CANCELLED: THEY DIED";
	case TC_DISCONNECTED: return "EXCHANGE CANCELLED: THEY LEFT";
	case TC_JAILED: return "EXCHANGE CANCELLED: JAILED OR CUFFED";
	case TC_YOUR_FULL: return "EXCHANGE REFUSED: YOUR INVENTORY IS FULL";
	case TC_THEIR_FULL: return "EXCHANGE REFUSED: THEIR INVENTORY IS FULL";
	case TC_CHECK_FAILED: return "EXCHANGE REFUSED: AN ITEM OR THE MONEY CHANGED";
	case TC_MAP: return "EXCHANGE CANCELLED: NEW MAP";
	case TC_BUSY: return "THEY ARE BUSY";
	case TC_TIMEOUT: return "EXCHANGE CANCELLED: TIMED OUT";
	default: return "EXCHANGE ENDED";
	}
}

// Money as the window words it: credits "<sign> 1,250", cash "$ 1,250". The credit sign is the single byte 0xA2, which
// TSHud_DrawString draws (the HUD font has no glyph of its own for it).
inline void FormatMoney(char* out, int size, int amount, bool credits)
{
	char digits[16];
	snprintf(digits, sizeof(digits), "%d", amount < 0 ? 0 : amount);
	char grouped[24];
	int len = (int)strlen(digits), o = 0;
	for (int i = 0; i < len; i++)
	{
		if (i > 0 && (len - i) % 3 == 0)
			grouped[o++] = ',';
		grouped[o++] = digits[i];
	}
	grouped[o] = 0;
	if (credits)
		snprintf(out, size, "%c %s", (char)0xA2, grouped);
	else
		snprintf(out, size, "$ %s", grouped);
}
} // namespace arpinv
// ---- end H9 ARP inventory model ---------------------------------------------------------------------------------------
