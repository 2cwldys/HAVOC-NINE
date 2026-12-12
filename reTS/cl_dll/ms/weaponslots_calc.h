// ---- MS weapon slots: the rules alone, with no engine (tested by weaponslots_test.cpp) --------------------------------------------
// On an adventure map a character holds one weapon a slot (msscript's equip.cpp: primary, special, heavy, melee), and the server says
// which TS weapon each slot is held as in the user message MSSlots. The weapon bar (ts_weaponbar.cpp) then puts each slot's weapon in
// its own column, so keys 1 to 4 are the four slots, in place of TS's own columns (which put the AK47, the M3 and the M60 all under
// key 4). Kung fu goes under the melee key when no melee weapon is equipped, else in column 5 with anything else held. Without the
// message (any other server, any other map) the bar keeps TS's columns and rows.
#pragma once

namespace msslots
{
const int PROTOCOL = 3; // _msslots: the MSSlots this client reads: 1 msscript's SLOTS_PROTOCOL, 2 and op 3 (sheen.cpp, h9_sheen_calc.h),
                        // 3 and op 4 (equip.cpp NameThink: the name of the item in the hands, weaponslots.cpp)
const int SLOTS = 4;	// primary, special, heavy, melee: keys 1 to 4
const int NONE = 255;	// a slot with nothing the bar shows (empty, or the fists)
const int KUNGFU = 0;	// TS's kung fu, always held
const int OTHER_COLUMN = 5;
const int MSG_SIZE = 1 + SLOTS;

enum
{
	OP_SLOTS = 1, // a byte a slot: the TS weapon id, NONE for none
	OP_OFF = 2,	  // nothing: back to TS's columns
};

struct State
{
	bool on;
	int weapon[SLOTS];
	void Clear()
	{
		on = false;
		for (int s = 0; s < SLOTS; s++)
			weapon[s] = NONE;
	}
};

// The message's bytes into the state. False (and the state untouched) when it is not one this client reads
inline bool Decode(const unsigned char* p, int size, State& s)
{
	if (!p || size < 1)
		return false;
	if (p[0] == OP_OFF)
	{
		s.Clear();
		return true;
	}
	if (p[0] != OP_SLOTS || size < MSG_SIZE)
		return false;
	State n;
	n.on = true;
	for (int i = 0; i < SLOTS; i++)
		n.weapon[i] = p[1 + i];
	s = n;
	return true;
}

// The slot weapon t is held for, -1 for none
inline int SlotOf(const State& s, int t)
{
	if (!s.on || t < 0 || t == NONE)
		return -1;
	for (int i = 0; i < SLOTS; i++)
		if (s.weapon[i] == t)
			return i;
	return -1;
}

// The bar's column (1 to 5) for weapon t: tsColumn (TS's own) without slots
inline int Column(const State& s, int t, int tsColumn)
{
	if (!s.on)
		return tsColumn;
	const int slot = SlotOf(s, t);
	if (slot >= 0)
		return slot + 1;
	if (t == KUNGFU && s.weapon[SLOTS - 1] == NONE)
		return SLOTS; // the fists are the melee key's when nothing is in the melee slot
	return OTHER_COLUMN;
}

// The bar's row for weapon t: tsRow (TS's own) without slots. Kung fu takes row 0, which no other weapon has, so it never shares a cell
inline int Row(const State& s, int t, int tsRow)
{
	if (s.on && t == KUNGFU)
		return 0;
	return tsRow;
}
} // namespace msslots
// ---- end MS weapon slots: the rules alone -----------------------------------------------------------------------------------------
