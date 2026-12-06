// ---- MS weapon slots: the rules alone (weaponslots_calc.h), with no engine ---------------------------------------------------------
//   cmake --build <dir> --target weaponslots_test --config Release, then run weaponslots_test
#include "weaponslots_calc.h"

#include <stdio.h>

using namespace msslots;

static int s_fail = 0, s_pass = 0;
#define CHECK(c)                                                \
	do                                                          \
	{                                                           \
		if (c)                                                  \
			s_pass++;                                           \
		else                                                    \
		{                                                       \
			s_fail++;                                           \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
		}                                                       \
	} while (0)

// TS weapon ids (dlls/ts_weapon_info.h) and their own columns and rows (ts_weaponbar.cpp's tables)
enum
{
	W_KUNGFU = 0,
	W_M3 = 4,
	W_MP5SD = 6,
	W_AK47 = 13,
	W_BARRETT = 18,
	W_UMP = 23,
	W_M60 = 32,
	W_KATANA = 34,
	W_SEALKNIFE = 35,
	W_LASER = 40,
	W_MECHROCKET = 41,
};
static int TsColumn(int t)
{
	switch (t)
	{
	case W_KUNGFU: case W_KATANA: case W_SEALKNIFE: return 1;
	case W_MP5SD: case W_UMP: return 3;
	default: return 4;
	}
}
static int TsRow(int t)
{
	switch (t)
	{
	case W_KUNGFU: return 6;
	case W_M3: return 1;
	case W_AK47: return 3;
	case W_KATANA: return 2;
	case W_M60: return 9;
	default: return 5;
	}
}

static bool Send(State& s, int primary, int special, int heavy, int melee)
{
	unsigned char b[MSG_SIZE] = {OP_SLOTS, (unsigned char)primary, (unsigned char)special, (unsigned char)heavy, (unsigned char)melee};
	return Decode(b, sizeof(b), s);
}

int main()
{
	State s;
	s.Clear();

	// no message: TS's own columns and rows, the AK47, the M3 and the M60 all under key 4
	CHECK(!s.on);
	CHECK(Column(s, W_AK47, TsColumn(W_AK47)) == 4 && Column(s, W_M3, TsColumn(W_M3)) == 4 && Column(s, W_M60, TsColumn(W_M60)) == 4);
	CHECK(Row(s, W_KUNGFU, TsRow(W_KUNGFU)) == 6);
	CHECK(SlotOf(s, W_AK47) == -1);

	// the Heavy's kit: AK47 primary, M3 special, M60 heavy, the club held as the katana
	CHECK(Send(s, W_AK47, W_M3, W_M60, W_KATANA));
	CHECK(s.on);
	CHECK(Column(s, W_AK47, TsColumn(W_AK47)) == 1);
	CHECK(Column(s, W_M3, TsColumn(W_M3)) == 2);
	CHECK(Column(s, W_M60, TsColumn(W_M60)) == 3);
	CHECK(Column(s, W_KATANA, TsColumn(W_KATANA)) == 4);
	CHECK(Column(s, W_KUNGFU, TsColumn(W_KUNGFU)) == OTHER_COLUMN); // a melee weapon is equipped: the fists go aside
	CHECK(Row(s, W_KUNGFU, TsRow(W_KUNGFU)) == 0);
	CHECK(Row(s, W_AK47, TsRow(W_AK47)) == TsRow(W_AK47)); // rows stay TS's: one weapon a column
	CHECK(Column(s, W_LASER, TsColumn(W_LASER)) == OTHER_COLUMN); // held but in no slot

	// the Recon's: MP5SD, Barrett, M60, the knife as the seal knife
	CHECK(Send(s, W_MP5SD, W_BARRETT, W_M60, W_SEALKNIFE));
	CHECK(Column(s, W_MP5SD, 3) == 1 && Column(s, W_BARRETT, 4) == 2 && Column(s, W_M60, 4) == 3 && Column(s, W_SEALKNIFE, 1) == 4);
	CHECK(Column(s, W_AK47, 4) == OTHER_COLUMN); // the last message counts

	// the Engineer's: UMP45, laser rifle, Mech Rocket, the machete as the katana
	CHECK(Send(s, W_UMP, W_LASER, W_MECHROCKET, W_KATANA));
	CHECK(Column(s, W_UMP, 3) == 1 && Column(s, W_LASER, 4) == 2 && Column(s, W_MECHROCKET, 4) == 3 && Column(s, W_KATANA, 1) == 4);

	// empty slots and the fists: kung fu is the melee key's
	CHECK(Send(s, W_AK47, NONE, NONE, NONE));
	CHECK(Column(s, W_AK47, 4) == 1);
	CHECK(Column(s, W_KUNGFU, 1) == SLOTS);
	CHECK(Row(s, W_KUNGFU, 6) == 0);
	CHECK(SlotOf(s, NONE) == -1); // an empty slot is no weapon's
	CHECK(SlotOf(s, W_M60) == -1);

	// refused: a short message, an unknown op, nothing; the state stays
	{
		State before = s;
		unsigned char shortMsg[3] = {OP_SLOTS, W_M3, W_M60};
		unsigned char unknown[MSG_SIZE] = {9, W_M3, W_M60, W_M60, W_M60};
		CHECK(!Decode(shortMsg, sizeof(shortMsg), s));
		CHECK(!Decode(unknown, sizeof(unknown), s));
		CHECK(!Decode(nullptr, 0, s));
		CHECK(s.on == before.on && s.weapon[0] == before.weapon[0] && s.weapon[1] == before.weapon[1]);
	}

	// off: TS's columns again
	{
		unsigned char off[1] = {OP_OFF};
		CHECK(Decode(off, sizeof(off), s));
		CHECK(!s.on);
		CHECK(Column(s, W_AK47, 4) == 4 && Row(s, W_KUNGFU, 6) == 6);
	}

	// a new map clears (the bar's VidInit)
	CHECK(Send(s, W_AK47, W_M3, W_M60, W_KATANA));
	s.Clear();
	CHECK(!s.on && Column(s, W_M3, 4) == 4);

	printf("weaponslots_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
