// H9 (CHANGE 64): how a bot uses the infantry's movement of a Strategy map (mp.dll, st_move; docs/STRATEGY.txt 10.6): the sprint on a long way with
// nobody near, the crouch to fire from where it stands, and lying down where it is posted. The rules alone, no engine in here: test\test_bot_march.cpp.
#ifndef BOT_MARCH_H
#define BOT_MARCH_H

#include <algorithm>
#include <cmath>

namespace march
{
	constexpr int KEY = 1 << 12;             // IN_RUN: the sprint
	constexpr int LYING = 0x24;              // pev->iuser4: it lies on the ground
	constexpr float QUIET = 2.5f;            // seconds without an enemy in sight or a hit before it runs with its gun down
	constexpr float BEGIN = 0.3f, END = 0.95f; // the share of its breath that may be spent when it begins, and at which it stops
	constexpr float LONG_WAY = 350.0f;       // units it still has to go

	constexpr float CROUCH_FROM = 600.0f;    // an enemy so far off is fired at crouched
	constexpr float LIE_FROM = 900.0f;       // and from so far off lying, where it is posted
	constexpr float POSTED_WITHIN = 100.0f, POSTED_FOR = 4.0f; // posted: so many seconds within so many units
	constexpr float LIE_QUIET = 4.0f;        // it stays down so long after the last enemy
	constexpr float WALKS_OFF = 0.4f;        // it wants to be elsewhere for so long: up
	constexpr float BLIND = 1.0f;            // it sees nobody from down there for so long although there is one: up
	constexpr float LOOK_EVERY = 0.4f;       // the traces

	struct Now
	{
		float time;
		bool seen, hit;        // an enemy is in sight; it was hurt
		bool ground;
		float forward, side;   // its move, and
		float full;            // its full speed
		float to;              // how far it still has to go; under 0: not known
		float spent;           // the breath
		bool halted;           // it stands to fire (fight::Halt)
		float dist;            // the enemy
		bool lies;
		float at[2];
		bool openLow, openLying; // from crouched and from lying it could still hit him
		bool room;             // nobody of its own close by, no doorway
	};

	struct State
	{
		float alarm = -1000.0f;  // the last enemy or hit
		bool sprint = false;
		float post[2] = {};
		float postSince = 0.0f;
		float offSince = 0.0f, blindSince = 0.0f;
		float pressed = 0.0f;
		float nextLook = 0.0f, last = 0.0f;
		bool openLow = false, openLying = false, room = false;
		float health = 0.0f;

		bool posted(const float now) const { return now - postSince >= POSTED_FOR; }
	};

	struct Do
	{
		bool sprint, crouch;
		bool down, up;           // press the one key, or the other
	};

	inline Do step(State& s, const Now& n)
	{
		Do d = {};

		if (n.time < s.last || n.time - s.last > 5.0f)
		{
			s = State();             // a new map's clock, or a new life
			s.post[0] = n.at[0];
			s.post[1] = n.at[1];
			s.postSince = n.time;
		}

		s.last = n.time;

		if (n.seen || n.hit)
			s.alarm = n.time;

		if (std::hypot(n.at[0] - s.post[0], n.at[1] - s.post[1]) > POSTED_WITHIN)
		{
			s.post[0] = n.at[0];
			s.post[1] = n.at[1];
			s.postSince = n.time;
		}

		const bool walks = std::hypot(n.forward, n.side) > n.full * 0.5f && !n.halted;

		if (n.lies)
		{
			s.sprint = false;

			if (!walks)
				s.offSince = n.time;
			if (!n.seen || n.openLying)
				s.blindSince = n.time;

			// one press at a time: the key has to come up between two
			d.up = n.time >= s.pressed && (n.time - s.alarm > LIE_QUIET || n.time - s.offSince > WALKS_OFF || n.time - s.blindSince > BLIND);
			if (d.up)
				s.pressed = n.time + 0.5f;
			return d;
		}

		s.offSince = s.blindSince = n.time;

		if (n.halted && n.seen)
		{
			s.sprint = false;

			if (s.posted(n.time) && n.ground && n.room && n.openLying && n.dist >= LIE_FROM && n.time >= s.pressed)
			{
				d.down = true;
				s.pressed = n.time + 1.5f;
			}
			else
				d.crouch = n.openLow && n.dist >= CROUCH_FROM;
			return d;
		}

		const bool may = n.ground && n.time - s.alarm > QUIET && n.forward > n.full * 0.7f && std::fabs(n.side) < n.forward * 0.6f && (n.to < 0.0f || n.to > LONG_WAY);

		s.sprint = may && n.spent < (s.sprint ? END : BEGIN);
		d.sprint = s.sprint;
		return d;
	}
}

#endif
