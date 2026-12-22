#pragma once
// H9 Strategy: the side's supplies as st_supply.amxx sends them on H9StRadar (docs/STRATEGY.txt 8.19), its own numbers only. Pure.
//  11 SUPPLY     byte parts (1 the first, 2 the last), byte n, n x { short place (a building's handle; 0 the home stock), short amount,
//                short cap, byte bits, byte rate a minute, short depot that supplies it (-1 none) }; after every HELLO and on change
//  12 SUPTRUCKS  byte n, n x { short entity, short x, short y, short load, short cap, short from, short to (0 home, -1 none), byte driver
//                (0 nobody, 1-128 a player, 255 a soldier) }; once a second
//  13 SUPCRATES  byte n, n x { short x, short y, byte amount, byte the side that lost it }
#include "h9_strategy_calc.h"

namespace h9sup
{
enum
{
	OP_SUPPLY = 11,
	OP_SUPTRUCKS = 12,
	OP_SUPCRATES = 13
};
enum
{
	B_DEPOT = 1,
	B_LOW = 2,
	B_EMPTY = 4,
	B_IDLE = 8 // a frame, or being razed
};
const int MAX_ROWS = 40, MAX_TRUCKS = 8, MAX_CRATES = 12;
struct Row
{
	int place, amount, cap, bits, rate, depot;
};
struct Truck
{
	int ent;
	float x, y;
	int load, cap, from, to, driver;
};
struct Crate
{
	float x, y;
	int amount, side;
};
struct Model
{
	Row rows[MAX_ROWS], next[MAX_ROWS];
	int n = 0, nNext = 0;
	bool part = false;
	Truck trucks[MAX_TRUCKS];
	int nTrucks = 0;
	Crate crates[MAX_CRATES];
	int nCrates = 0;

	bool On() const { return n > 0; }
	const Row* Of(int place) const
	{
		for (int i = 0; i < n; i++)
			if (rows[i].place == place)
				return &rows[i];
		return nullptr;
	}
};

// True when the message is one of these three; what it says is held as far as it could be read.
inline bool Apply(Model& m, const void* buf, int size)
{
	h9st::Reader r(buf, size);
	const int op = r.Byte();
	if (op == h9st::OP_HELLO)
		m = Model(); // the server tells all of it again; the radar reads the message itself
	if (op < OP_SUPPLY || op > OP_SUPCRATES)
		return false;
	if (op == OP_SUPPLY)
	{
		const int parts = r.Byte(), n = r.Byte();
		if (parts & 1)
			m.nNext = 0, m.part = true;
		if (!m.part)
			return true; // its first part was lost
		for (int i = 0; i < n; i++)
		{
			Row t;
			t.place = r.Short(), t.amount = r.Short(), t.cap = r.Short(), t.bits = r.Byte(), t.rate = r.Byte(), t.depot = r.Short();
			if (r.bad)
				return true; // cut short: the last whole set stays
			if (m.nNext < MAX_ROWS)
				m.next[m.nNext++] = t;
		}
		if (parts & 2)
		{
			memcpy(m.rows, m.next, sizeof(Row) * m.nNext);
			m.n = m.nNext;
			m.part = false;
		}
	}
	else if (op == OP_SUPTRUCKS)
	{
		const int n = r.Byte();
		m.nTrucks = 0;
		for (int i = 0; i < n && m.nTrucks < MAX_TRUCKS; i++)
		{
			Truck t;
			t.ent = r.Short(), t.x = (float)r.Short(), t.y = (float)r.Short(), t.load = r.Short(), t.cap = r.Short(), t.from = r.Short(), t.to = r.Short(), t.driver = r.Byte();
			if (r.bad)
				break;
			m.trucks[m.nTrucks++] = t;
		}
	}
	else
	{
		const int n = r.Byte();
		m.nCrates = 0;
		for (int i = 0; i < n && m.nCrates < MAX_CRATES; i++)
		{
			Crate t;
			t.x = (float)r.Short(), t.y = (float)r.Short(), t.amount = r.Byte(), t.side = r.Byte();
			if (r.bad)
				break;
			m.crates[m.nCrates++] = t;
		}
	}
	return true;
}

inline float Share(const Row& r) { return r.cap > 0 ? h9st::ClampF((float)r.amount / r.cap, 0, 1) : 0; }
// 0 empty, 1 under a third, 2 more
inline int Level(const Row& r) { return r.amount <= 0 ? 0 : (r.amount * 3 < r.cap ? 1 : 2); }

// The rows, the emptiest first (the list of the full map); a frame, which can hold nothing yet, last.
inline int Order(const Model& m, int out[MAX_ROWS])
{
	auto key = [&](int i) { return Share(m.rows[i]) + ((m.rows[i].bits & B_IDLE) ? 2.0f : 0.0f); };
	for (int i = 0; i < m.n; i++)
	{
		int k = i;
		for (; k > 0 && key(out[k - 1]) > key(i); k--)
			out[k] = out[k - 1];
		out[k] = i;
	}
	return m.n;
}
} // namespace h9sup
