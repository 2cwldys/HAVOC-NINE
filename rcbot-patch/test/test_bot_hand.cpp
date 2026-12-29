// What a bot does with the gun in its hand (bot_hand.h). cl /std:c++17 /EHsc /I ..\src /I ..\..\reTS\dlls test_bot_hand.cpp
#include "bot_hand.h"
#include <cstdio>
#include <fstream>
#include <regex>
#include <string>
using namespace hand;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }
static Read holds(int type, int clip, int reserve, bool reloading = false) { Read r; r.ok = true; r.type = type; r.clip = clip; r.reserve = reserve; r.reloading = reloading; return r; }
static State kitOf(std::initializer_list<int> l) { State s; for (int t : l) s.onWStatus(t, true); return s; }
int main(int argc, char** argv)
{
	// the ids are the game's own
	if (argc > 1)
	{
		std::ifstream f(argv[1]);
		std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
		auto id = [&](const char* name) { std::smatch m; return std::regex_search(all, m, std::regex(std::string(name) + " = (\\d+),")) ? std::stoi(m[1]) : -1; };
		is(id("TSW_M61") == FRAG && id("TSW_KNIFE") == KNIFE && id("TSW_KATANA") == KATANA && id("TSW_SEALKNIFE") == SEAL_KNIFE, "blades and the grenade");
		for (const char* t : { "TSW_FLAG", "TSW_MECHROCKET", "TSW_MININGLASER", "TSW_FLASHLIGHT", "TSW_SAPPERSTORCH", "TSW_BUILDKIT", "TSW_MEDPACK", "TSW_SENTRYKIT", "TSW_SATCHEL", "TSW_UNUSED" })
			is(id(t) > 0 && !isGun(id(t)), t);
		for (const char* t : { "TSW_M4", "TSW_AK47", "TSW_M60", "TSW_MG42", "TSW_LASERRIFLE", "TSW_PPSH41", "TSW_SMARTSMG", "TSW_BARRETT", "TSW_SPAS12", "TSW_M16",
			"TSW_HALCYON", "TSW_RIPSAW", "TSW_KESTREL", "TSW_JACKAL", "TSW_MONSOON", "TSW_MAULER", "TSW_MERIDIAN", "TSW_VULTURE", "TSW_BREAKER" })
			is(isGun(id(t)) && !isPistol(id(t)), t);
		for (const char* t : { "TSW_GLOCK18", "TSW_BERETTA", "TSW_BERETTA_AKIMBO", "TSW_MK23", "TSW_MK23_AKIMBO", "TSW_DESERT", "TSW_FNH", "TSW_GOLD", "TSW_GLOCK22", "TSW_RUGER", "TSW_FNH_AKIMBO", "TSW_BULL", "TSW_CONTENDER", "TSW_SMARTPISTOL", "TSW_WARDEN" })
			is(isGun(id(t)) && isPistol(id(t)), t);
	}
	// with a kit nothing is ever dropped, whatever the hand holds
	for (int t = 0; t < 64; t++)
		for (int c = -1; c < 3; c++)
			for (int r = 0; r < 3; r++)
			{
				State s = kitOf({ 5, 22, 25, 24 });
				is(s.look(holds(t, c, r), true, (c + r) & 1, 50.0f).kind != DROP, "a kit is never dropped");
			}
	// without one only an empty gun is, and a loaded one, a tool, a blade, bare hands or an unread hand never
	{
		State s;
		is(s.look(holds(13, 0, 0), false, true, 10.0f).kind == DROP, "an empty gun is dropped");
		is(s.look(holds(13, 0, 0), false, true, 11.0f).kind == NONE, "not again at once");
		is(s.look(holds(13, 0, 0), false, true, 13.1f).kind == DROP, "again after 3 s");
		for (int t : { 0, 24, 25, 34, 35, 41, 47, 49 }) { State q; is(q.look(holds(t, 0, 0), false, true, 10.0f).kind == NONE, "no gun: not dropped"); }
		State q;
		is(q.look(holds(13, 1, 0), false, true, 10.0f).kind == NONE, "one round left");
		is(q.look(holds(13, 0, 30), false, true, 10.0f).kind == NONE, "rounds to load");
		is(q.look(holds(13, 0, 0, true), false, true, 10.0f).kind == NONE, "loading");
		is(q.look(Read(), false, true, 10.0f).kind == NONE && q.look(Read(), true, true, 20.0f).kind == NONE, "not read");
	}
	// the faults that threw guns away: another weapon leaves the arsenal with the rifle in hand
	{
		State s = kitOf({ 5, 22, 24 });
		s.onWStatus(24, false);
		is(s.look(holds(5, 30, 90), true, true, 10.0f).kind == NONE && !s.wasSpent, "a thrown grenade changes nothing");
		State q = kitOf({ 13 });
		is(q.look(holds(0, 0, 0), true, false, 1.0f).kind == NONE && q.look(holds(13, 30, 90), true, false, 1.2f).kind == NONE, "bare hands at the spawn, then the kit");
	}
	// a rifle empty: the pistol; that empty too: the knife; the restock: the rifle again
	{
		State s = kitOf({ 5, 22, 25, 24 });
		s.onReserve(3, 90); s.onReserve(3, 0);
		Act a = s.look(holds(5, 0, 0), true, true, 10.0f);
		is(a.kind == SELECT && a.type == 22, "the pistol comes out");
		is(s.look(holds(22, 15, 30), true, true, 11.1f).kind == NONE, "and is kept");
		is(s.look(holds(22, 15, 30), true, false, 12.2f).kind == NONE, "the rifle still empty: not taken up");
		a = s.look(holds(22, 0, 0), true, true, 20.0f);
		is(a.kind == SELECT && a.type == KNIFE, "then the knife");
		is(s.look(holds(KNIFE, 1, 0), true, true, 22.0f).kind == NONE, "a knife stays");
		s.onReserve(3, 90);
		is(s.look(holds(KNIFE, 1, 0), true, true, 23.5f).kind == NONE, "not with an enemy in sight");
		a = s.look(holds(KNIFE, 1, 0), true, false, 24.0f);
		is(a.kind == SELECT && a.type == 5, "restocked: the rifle");
		is(s.look(holds(5, 0, 90), true, false, 25.1f).kind == NONE, "it loads itself");
	}
	// nothing but an empty gun: hands
	{
		State s = kitOf({ 32 });
		Act a = s.look(holds(32, 0, 0), true, true, 10.0f);
		is(a.kind == SELECT && a.type == NO_WEAPON, "hands");
		is(s.look(holds(0, 0, 0), true, true, 30.0f).kind == NONE && s.look(holds(0, 0, 0), true, true, 40.0f).kind == NONE, "and no more asked");
	}
	// knocked out of its hands: first a chance to pick it up, then the other gun
	{
		State s = kitOf({ 5, 22 });
		s.onWStatus(5, false);
		is(s.look(holds(0, 0, 0), true, false, 10.0f).kind == NONE && s.look(holds(0, 0, 0), true, false, 15.9f).kind == NONE, "6 s to pick it up");
		Act a = s.look(holds(0, 0, 0), true, false, 16.0f);
		is(a.kind == SELECT && a.type == 22, "then the pistol");
		State q = kitOf({ 22 });
		q.look(holds(0, 0, 0), true, true, 10.0f);
		is(q.look(holds(0, 0, 0), true, true, 11.0f).type == 22, "1 s with an enemy in sight");
	}
	// the reload key: guns and launchers, never bare hands, a blade, a grenade or the flashlight (there it blocks, or does nothing)
	for (int t : { 0, 24, 25, 34, 35, 46 })
		is(!reloads(holds(t, 0, 30)), "nothing to load in it");
	for (int t : { 1, 13, 22, 36, 38, 39, 41, 42, 45 })
		is(reloads(holds(t, 0, 30)), "a gun is loaded");
	is(reloads(Read()), "a hand not read: as before");
	// a tool in hand (the torch, the medpack) is let be
	{
		State s = kitOf({ 5, 22, 47 });
		s.back = 5;
		is(s.look(holds(47, 1, 0), true, false, 99.0f).kind == NONE, "a tool in hand");
	}
	// the frag stays in the hand after the kit is given (its throws come from the belt): a gun after a second, Strategy's own first
	{
		State s = kitOf({ 24, 5, 54, 62 });
		is(s.look(holds(24, 1, 0), true, false, 10.0f).kind == NONE && s.look(holds(24, 1, 0), true, false, 10.9f).kind == NONE, "a frag for a second");
		Act a = s.look(holds(24, 1, 0), true, false, 11.0f);
		is(a.kind == SELECT && a.type == 54, "then the kit's rifle");
		is(s.look(holds(54, 30, 90), true, false, 12.1f).kind == NONE, "which is kept");
		is(s.look(holds(24, 1, 0), true, false, 13.0f).kind == NONE, "a new second for a new frag");
		State q = kitOf({ 24 });
		q.look(holds(24, 1, 0), true, false, 10.0f);
		is(q.look(holds(24, 1, 0), true, false, 12.0f).kind == NONE, "no gun: the frag stays");
		State w = kitOf({ 24, 54 });
		w.look(holds(24, 1, 0), false, false, 10.0f);
		is(w.look(holds(24, 1, 0), false, false, 12.0f).kind == NONE, "without a kit nothing changes");
	}
	std::printf("%d checks, %d failed\n", n, bad);
	return bad != 0;
}
