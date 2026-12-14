// ---- MS smart lock: the rules alone, with no engine (tested by smartlock_test.cpp) ---------------------------------------------------
// The Smart Link (an implant of msscript's, plugin/smartlink.cpp) locks the monsters round the crosshair while a smart gun is in hand.
// Its user message MSSmart tells the client which are locked and which lock is being built; this reads the message from its bytes,
// keeps the state on the client's clock, and says how the brackets are drawn: a bracket growing in over the lock time while a lock
// builds, solid once it is locked, each locked one numbered 1 to 3. smartlock.cpp asks the engine for the rest (where an entity is on
// the screen, the drawing) and hands the locks to the fire core (h9_smartlink_client.h).
#pragma once

#include <math.h>
#include <string.h>

namespace mssmart
{
const int PROTOCOL = 1;	 // _msimp: the key the implant meters read (implanthud_calc.h); the server sends MSSmart to a game that says it
const int MSG_MAX = 192; // a user message's most
const int MAX_LOCKS = 3;
const float STALE = 3.0f; // seconds with no message after which nothing is drawn (the server resends each second while anything is locked)

enum
{
	OP_SHOW = 1,
	OP_HIDE = 2,
};

struct State
{
	bool shown;
	float at;		// the client's time the last message came
	int count;		// locks
	int lock[MAX_LOCKS]; // their entity numbers
	int scalePct;	// the damage a bent shot keeps, percent
	float lockTime; // seconds a lock takes to build
	int build;		// the entity a lock is being built on, 0 for none
	float progress; // how far it had come when the message was sent, 0..1
	void Clear() { memset(this, 0, sizeof(*this)); }
};

// OP_SHOW: byte n locks (0..3), byte scale percent, byte lock time in hundredths of a second, short build entity (0 none), byte build
// progress percent, n times short entity. OP_HIDE: nothing. False (and the state untouched) when it is not one this client reads
inline bool Decode(const unsigned char* buf, int size, float now, State& s)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	if (buf[0] == OP_HIDE)
	{
		s.Clear();
		return size == 1;
	}
	if (buf[0] != OP_SHOW || size < 7)
		return false;
	const int n = buf[1];
	if (n > MAX_LOCKS || size != 7 + 2 * n || buf[3] == 0)
		return false;
	State out;
	out.Clear();
	out.count = n;
	out.scalePct = buf[2] > 100 ? 100 : buf[2];
	out.lockTime = buf[3] / 100.0f;
	out.build = buf[4] | (buf[5] << 8);
	out.progress = (buf[6] > 100 ? 100 : buf[6]) / 100.0f;
	for (int i = 0; i < n; i++)
		out.lock[i] = buf[7 + 2 * i] | (buf[8 + 2 * i] << 8);
	out.shown = true;
	out.at = now;
	s = out;
	return true;
}

// Whether anything is drawn at a moment
inline bool Visible(const State& s, float now)
{
	return s.shown && (s.count > 0 || s.build > 0) && now - s.at < STALE && now >= s.at - 1.0f;
}

// How far the lock being built has come now: the message's progress, carried on by the client's clock, 0..1; 0 when none is building
inline float BuildProgress(const State& s, float now)
{
	if (s.build <= 0 || s.lockTime <= 0)
		return 0;
	const float p = s.progress + (now - s.at) / s.lockTime;
	return p < 0 ? 0 : (p > 1 ? 1 : p);
}

// The side of a locked bracket in pixels by how far the target is (units from the eye): at least 12 and at most 60 at 480 lines
inline int BracketSize(float dist, int screenH)
{
	const float sc = screenH / 480.0f;
	float side = 2600.0f / (dist < 100.0f ? 100.0f : dist) * sc;
	const float lo = 12.0f * sc, hi = 60.0f * sc;
	return (int)(side < lo ? lo : side > hi ? hi : side);
}

// The side of a bracket that is building: wide and closing in on the locked size as progress goes from 0 to 1
inline int GrowingSide(int lockedSide, float progress)
{
	const float p = progress < 0 ? 0 : (progress > 1 ? 1 : progress);
	return (int)(lockedSide * (1.0f + 1.6f * (1.0f - p)) + 0.5f);
}

// How strongly it is drawn, 0..255: a building bracket fades in with progress, a locked one is solid
inline int BuildAlpha(float progress)
{
	const float p = progress < 0 ? 0 : (progress > 1 ? 1 : progress);
	return (int)(70.0f + 150.0f * p);
}
const int LOCKED_ALPHA = 240;

// The colours: a lock being built is amber and a lock is red
inline void BuildColour(int& r, int& g, int& b)
{
	r = 255, g = 190, b = 60;
}
inline void LockColour(int& r, int& g, int& b)
{
	r = 255, g = 80, b = 70;
}
} // namespace mssmart
// ---- end MS smart lock ---------------------------------------------------------------------------------------------------------------
