// ---- MS objective panel: the rules alone (objpanel_calc.h), with no engine ---------------------------------------------------------
//   cmake --build <dir> --target objpanel_test --config Release, then run objpanel_test
#include "objpanel_calc.h"

using namespace msobj;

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

// The messages as msscript's strike.cpp writes them
static bool List(State& s, int part, const char* text, float now)
{
	unsigned char b[MSG_MAX];
	b[0] = OP_LIST;
	b[1] = (unsigned char)part;
	strcpy((char*)b + 2, text);
	return Decode(b, 3 + (int)strlen(text), now, s);
}
static bool Pop(State& s, int kind, int have, int need, const char* text, float now)
{
	unsigned char b[MSG_MAX];
	b[0] = OP_POPUP;
	b[1] = (unsigned char)kind;
	b[2] = (unsigned char)have;
	b[3] = (unsigned char)need;
	strcpy((char*)b + 4, text);
	return Decode(b, 5 + (int)strlen(text), now, s);
}

static void Lists()
{
	static State s;
	s.Clear();
	CHECK(List(s, 0, "ORestore the pow", 1) && s.count == 0);
	CHECK(List(s, 1 | PART_LAST, "er\nC1/2\nDBreaker one is on\nOFind the key", 1));
	CHECK(s.count == 4 && s.changedAt == 1);
	CHECK(s.rows[0].kind == 'O' && !strcmp(s.rows[0].text, "Restore the power"));
	CHECK(s.rows[1].kind == 'C' && s.rows[1].have == 1 && s.rows[1].need == 2);
	CHECK(s.rows[2].kind == 'D' && s.rows[3].kind == 'O');
	const char* same = "ORestore the power\nC1/2\nDBreaker one is on\nOFind the key";
	CHECK(List(s, 0 | PART_LAST, same, 9) && s.changedAt == 1); // the server's regular send: no change
	CHECK(List(s, 0 | PART_LAST | PART_ASKED, same, 10) && s.changedAt == 10);
	CHECK(!List(s, 2 | PART_LAST, "Olost", 11) && s.count == 4); // a part out of order
	CHECK(List(s, 0, "Oa", 11) && !List(s, 2 | PART_LAST, "b", 11) && s.count == 4);
	CHECK(List(s, 0 | PART_LAST, "OA\nCx\nC3/0\nQ?\nC5/2", 12) && s.count == 2 && s.rows[1].have == 2); // bad rows are left out
	CHECK(List(s, 0 | PART_LAST, "", 13) && s.count == 0 && s.changedAt == 13);
	// too long a list is refused whole
	char big[181];
	memset(big, 'x', 180);
	big[0] = 'O', big[180] = 0;
	CHECK(List(s, 0, big, 14) && List(s, 1, big, 14) && !List(s, 2 | PART_LAST, big, 14) && s.count == 0);
	unsigned char bad[4] = {OP_LIST, PART_LAST, 'O', 'x'};
	CHECK(!Decode(bad, 4, 1, s) && !Decode(bad, 1, 1, s) && !Decode(nullptr, 4, 1, s)); // no end, too short
}

static void Popups()
{
	static State s;
	s.Clear();
	float a;
	bool ch;
	CHECK(!Current(s, 1, true, a, ch));
	CHECK(Pop(s, PK_NEW, 0, 0, "Restore the power", 1));
	CHECK(!Current(s, 5, false, a, ch)); // the HUD is not drawn: it waits
	const Popup* p = Current(s, 20, true, a, ch);
	CHECK(p && ch && a == 0 && !strcmp(Heading(*p), "NEW OBJECTIVE"));
	p = Current(s, 21, true, a, ch);
	CHECK(p && !ch && a == 1);
	CHECK(Current(s, 20 + POP_IN + POP_HOLD + POP_OUT / 2, true, a, ch) && a > 0.4f && a < 0.6f);
	CHECK(!Current(s, 20 + POP_IN + POP_HOLD + POP_OUT + 0.01f, true, a, ch) && s.waiting == 0);
	// a finished part and its objective's count at once: one popup
	CHECK(Pop(s, PK_DONE, 0, 0, "Breaker one is on", 30) && Pop(s, PK_PROGRESS, 1, 2, "Restore the power", 30));
	CHECK(s.waiting == 1 && s.queue[0].have == 1 && s.queue[0].need == 2 && s.queue[0].kind == PK_DONE);
	// a later count is its own
	CHECK(Pop(s, PK_PROGRESS, 2, 3, "Restore the power", 32) && s.waiting == 2);
	// with another waiting the first is quicker, and the next follows at once
	CHECK(Current(s, 40, true, a, ch) == &s.queue[0]);
	p = Current(s, 40 + POP_IN + POP_QUICK + POP_OUT, true, a, ch);
	CHECK(p && ch && p->kind == PK_PROGRESS && s.waiting == 1);
	// a full queue keeps the one on the screen and the newest
	for (int i = 0; i < 12; i++)
	{
		char t[16];
		sprintf(t, "n%d", i);
		CHECK(Pop(s, PK_NEW, 0, 0, t, 50));
	}
	CHECK(s.waiting == QUEUE_MAX && s.queue[0].kind == PK_PROGRESS && !strcmp(s.queue[QUEUE_MAX - 1].text, "n11"));
	CHECK(!Pop(s, 0, 0, 0, "x", 60) && !Pop(s, PK_KINDS, 0, 0, "x", 60) && !Pop(s, PK_NEW, 0, 0, "", 60));
	CHECK(Current(s, 1, true, a, ch) && a == 0); // the clock went back (a new map): it starts again
}

static void Keys()
{
	int n;
	const KeyDef* k = KeyDefs(n);
	char out[32];
	int adv = 0, rp = 0, withAbilities = 0, withGrenade = 0, rpNone = 0;
	for (int i = 0; i < n; i++)
	{
		adv += KeyRow(k[i], MODE_ADVENTURE, 0, "x", out, sizeof(out));
		withGrenade += KeyRow(k[i], MODE_ADVENTURE, 1, "x", out, sizeof(out));
		withAbilities += KeyRow(k[i], MODE_ADVENTURE, 2, "x", out, sizeof(out));
		rp += KeyRow(k[i], MODE_ROLEPLAY, 2, "x", out, sizeof(out));
		rpNone += KeyRow(k[i], MODE_ROLEPLAY, 0, "x", out, sizeof(out));
	}
	CHECK(withAbilities == adv + 2 && withGrenade == adv && rp == rpNone);
	CHECK(FreeKeysDue(MODE_ROLEPLAY, 0) == 7 && FreeKeysDue(MODE_ADVENTURE, 0) == 5 && FreeKeysDue(MODE_NONE, 0) == 0);
	CHECK(FreeKeysDue(MODE_ROLEPLAY, 1) == 6 && FreeKeysDue(MODE_ROLEPLAY, 3) == 4 && FreeKeysDue(MODE_ROLEPLAY, 7) == 0 && FreeKeysDue(MODE_ROLEPLAY, -1) == 0);
	CHECK(KeyRow(k[0], MODE_ROLEPLAY, false, "mouse3", out, sizeof(out)) && !strcmp(out, "MOUSE3"));
	CHECK(!KeyRow(k[0], MODE_ROLEPLAY, false, nullptr, out, sizeof(out)));
	CHECK(KeyRow(k[2], MODE_ROLEPLAY, false, nullptr, out, sizeof(out)) && !strcmp(out, "/menu"));
	CHECK(KeyRow(k[2], MODE_ADVENTURE, false, "m", out, sizeof(out)) && !strcmp(out, "M"));
	CHECK(RoleplayMap("maps/h9_tsrp_hive.bsp") && RoleplayMap("maps/TSRP_City.bsp") && RoleplayMap("rp_x") && RoleplayMap("ts_rp_x"));
	CHECK(!RoleplayMap("maps/adv_warp.bsp") && !RoleplayMap("") && !RoleplayMap(nullptr));
}

int main()
{
	Lists();
	Popups();
	Keys();
	printf("objpanel_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
