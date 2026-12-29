// H9 Strategy: aiming with the ten army guns and its rocket launcher (st_aim; docs/STRATEGY.txt 10.2f), as the game library, the client's prediction and pm_shared all
// work it out. No engine in here: plain functions of what is given, tested by cl_dll/tests/aim_test.cpp. tools/strategy/gun_handling.mjs reads
// the table below (keep one gun a line) and works out what it does to a fight.
//
//   Held attack2 aims: the gun comes to the middle, the view closes in, the cone, the kick and what each round adds are smaller, and he walks.
//   From the hip a gun is what its row in ts_weapon_info.cpp says while he stands, and wider the faster he goes.
//   The sniper rifles have their scopes instead, and their own rule for the move (CTSGun::StandardFire).
//
// THE WAY IT TRAVELS: two bits of the player's iuser3, beside the MG42's (ts_weapon_info.h MG42_IU3_*; the field has five bits in delta.lst).
// CAN is the server's: this gun aims here and now. ON: he does. The client predicts ON from CAN and his own button, and pm_shared reads it.
#pragma once

namespace h9aim
{
enum { IU3_CAN = 2, IU3_ON = 4, IU3_BITS = 6 };

const int kFirst = 54, kCount = 10; // TSW_HALCYON and the nine after it
const int kLauncher = 41;            // TSW_MECHROCKET: Strategy's own launcher, where the server says it is that (ts_mechrocket.h)
const float kSettle = 0.2f;         // seconds from the hip to the full aim
const float kWalk = 0.6f;           // the share of his speed he keeps
const float kStill = 60.0f;         // units a second: up to this he counts as standing
const float kRun = 220.0f;          // and from this as running

struct Gun
{
	bool aims;
	bool stance;          // his arms have a raised stance that looks down the gun: it is played; the others are only moved
	float run;            // what running adds to the cone, from the hip (a tangent, as the cone)
	float cone;           // aimed: times the cone
	float grow;           // aimed: times what each round adds to it
	float kick;           // aimed: times the kick
	float zoom;           // aimed: how much closer
	float left, up, ahead; // units the view model is moved to stand in the middle
	float calm;            // aimed: the share of a shot's movement of the hands that is not shown, so that the target stays in sight
};

inline const Gun& Of(int weapon)
{
	static const Gun kNone = {false, false, 0, 1, 1, 1, 1, 0, 0, 0, 0};
	static const Gun kGuns[kCount] = {
		{true, true, 0.012f, 0.75f, 0.8f, 0.75f, 1.25f, 0.0f, 0.35f, 0.0f, 0.0f},    // Halcyon
		{true, true, 0.012f, 0.75f, 0.8f, 0.75f, 1.25f, 0.0f, 1.2f, 0.0f, 0.0f},   // Ripsaw
		{true, false, 0.005f, 0.8f, 0.85f, 0.8f, 1.25f, 5.95f, 2.1f, 2.0f, 0.0f},   // Kestrel
		{true, false, 0.005f, 0.78f, 0.85f, 0.8f, 1.25f, 6.0f, 2.3f, -2.0f, 0.0f},    // Jackal
		{true, false, 0.014f, 0.65f, 0.8f, 0.75f, 1.25f, 2.75f, 1.2f, 1.0f, 0.0f},   // Monsoon
		{true, false, 0.014f, 0.62f, 0.8f, 0.75f, 1.25f, 3.1f, 1.3f, 1.0f, 0.0f},   // Mauler
		{false, false, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},       // Meridian
		{false, false, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},       // Vulture
		{true, false, 0.006f, 0.75f, 0.8f, 0.8f, 1.2f, 4.8f, 1.7f, 2.0f, 0.35f},    // Warden
		{true, false, 0.004f, 0.94f, 1.0f, 0.85f, 1.15f, 5.75f, 1.4f, -2.0f, 0.7f},   // Breaker
	};
	// the S-4 Quarrel: to the middle and a little closer; a rocket flies where he looks either way, so nothing else changes
	static const Gun kTube = {true, false, 0, 1, 1, 1, 1.25f, 3.4f, 1.95f, 2.0f, 0.5f};
	if (weapon == kLauncher)
		return kTube;
	return weapon >= kFirst && weapon < kFirst + kCount ? kGuns[weapon - kFirst] : kNone;
}

inline float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float Mix(float a, float b, float k) { return a + (b - a) * k; }

// The stunt bits of iuser4 (dlls/ts_stunt.h) a gun cannot be aimed in: in the air or on the way down. Lying where a dive ended he can.
const int kLying = 0x20; // TSSTUNT_SLIDE
const int kStunts = 0x130c10 | 0x7000 | 0x8000 | 0x40000 | 0x200000; // dive, wheels, wall jumps and climbs, the roll

// Whether he aims, with CAN true. `busy`: a reload or a bash is going on.
inline bool Wants(bool held, bool busy, int stunt, float speed)
{
	return held && !busy && (stunt & kStunts) == 0 && ((stunt & kLying) == 0 || speed < kStill);
}

// How far he has come from the hip (0) to the full aim (1), `left` seconds of kSettle before it is done.
inline float Settled(bool on, float left) { return on ? 1 - Clamp01(left / kSettle) : 0; }

// How much he runs: 0 standing or creeping, 1 at a run. Aiming he is never past kWalk of it, so it needs no rule of its own.
inline float Moving(float speed) { return Clamp01((speed - kStill) / (kRun - kStill)); }

// What a round's cone is before the burst's own, from the gun's (`aimed` 0..1).
inline float Cone(const Gun& g, float base, float speed, float aimed)
{
	return Mix(base + g.run * Moving(speed), base * g.cone + g.run * 0.5f * Moving(speed), aimed);
}
inline float Growth(const Gun& g, float recoil, float aimed) { return recoil * Mix(1, g.grow, aimed); }
// A bot does not aim: it fires from the hip at any speed. On the move its cone opens by this share (st_aim_bots) of what a man's does.
inline float BotCone(const Gun& g, float base, float speed, float share) { return g.aims ? base + g.run * Moving(speed) * Clamp01(share) : base; }
inline float Kick(const Gun& g, float kick, float aimed) { return kick * Mix(1, g.kick, aimed); }
}
