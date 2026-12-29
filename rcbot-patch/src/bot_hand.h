// H9 (CHANGE 45): what a TS bot really holds, and what it does when that is empty.
//
// A bot threw loaded guns away. TS's "drop" throws the gun in the hand, and the bot sent it on what it believed, which was wrong in two ways:
//   - any weapon that left its arsenal (a thrown grenade, a foreign gun a plugin takes off after a spawn) made it believe that it held
//     nothing, and that belief (weapon 36 with no clip and no rounds) counted as an empty gun three frames later;
//   - WeaponInfo with no rounds (bare hands at a spawn, before the kit is given) queued a "drop" that ran when the kit was already there.
// The other way round it never learned that the gun in its hand had run empty: the game sends no message for the last round fired.
// So the hand is read from the game itself (UpdateClientData, the numbers a player's own client gets), and only that decides.
#ifndef BOT_HAND_H
#define BOT_HAND_H

namespace hand
{
	constexpr float LOOK_EVERY = 0.2f;   // between two looks at the hand
	constexpr float ACT_EVERY = 1.0f;    // between two weapon commands
	constexpr float DROP_EVERY = 3.0f;   // between two "drop"s, as before
	constexpr float BARE_CALM = 6.0f;    // bare hands with a gun on him: this long to pick the lost one up again (CHANGE 24), then the other comes out
	constexpr float BARE_FIGHT = 1.0f;   // the same with an enemy in sight
	constexpr float FRAG_HELD = 1.0f;    // the frag in the hand of a bot with a kit: this long, then a gun (its throws are quick ones, from the belt)

	// the game's weapon ids (reTS, ts_weapon_info.h)
	constexpr int NO_WEAPON = 0, FRAG = 24, KNIFE = 25, KATANA = 34, SEAL_KNIFE = 35, FLASHLIGHT = 46;
	constexpr int ARMY_FIRST = 54, ARMY_LAST = 63, ARMY_PISTOL = 62;   // Strategy's own guns: the Halcyon to the Breaker, the Warden a pistol

	inline bool isArmyGun(const int t) { return t >= ARMY_FIRST && t <= ARMY_LAST; }

	// A gun: not hands, the grenade, a blade, the flag, a rocket launcher (CHANGE 13 and 39 see to those), the mining laser or a tool.
	inline bool isGun(const int t)
	{
		return isArmyGun(t) || (t >= 1 && t <= 44 && t != FRAG && t != KNIFE && t != 29 && t != KATANA && t != SEAL_KNIFE && t != 38 && t != 41);
	}

	inline bool isPistol(const int t)
	{
		return t == 1 || t == 2 || t == 8 || t == 9 || t == 10 || t == 12 || t == 14 || t == 21 || t == 22 || t == 28 || t == 30 ||
			t == 31 || t == 36 || t == 43 || t == ARMY_PISTOL;
	}

	struct Read
	{
		bool ok = false;         // the game answered
		int type = 0;
		int clip = 0;
		int reserve = 0;
		bool reloading = false;
	};

	// Whether the reload key reloads what is in the hand (CHANGE 57). With bare hands and with a blade it is the block, and there is nothing to load
	// in a grenade or the held flashlight. A hand that could not be read: as before.
	inline bool reloads(const Read& r)
	{
		return !r.ok || (r.type != NO_WEAPON && r.type != FRAG && r.type != KNIFE && r.type != KATANA && r.type != SEAL_KNIFE && r.type != FLASHLIGHT);
	}

	// no round in the gun and none to load
	inline bool spent(const Read& r)
	{
		return r.ok && isGun(r.type) && !r.reloading && r.clip <= 0 && r.reserve <= 0;
	}

	enum Kind { NONE, DROP, SELECT };

	struct Act
	{
		Kind kind = NONE;
		int type = 0;
	};

	struct State
	{
		unsigned int owned[2] = { 0, 0 };
		unsigned int dry[2] = { 0, 0 };
		int reserve[64];         // of each caliber, -1 not told yet
		int back = 0;            // the gun put away empty, taken up again when it has rounds
		bool wasSpent = false;   // the last look said so
		float nextLook = 0.0f, nextAct = 0.0f, bareSince = -1.0f, fragSince = -1.0f;

		State() { reset(); }

		static bool bit(const unsigned int* set, const int t) { return t > 0 && t < 64 && (set[t >> 5] & (1u << (t & 31))) != 0; }
		static void put(unsigned int* set, const int t, const bool on)
		{
			if (t > 0 && t < 64)
				set[t >> 5] = on ? (set[t >> 5] | (1u << (t & 31))) : (set[t >> 5] & ~(1u << (t & 31)));
		}

		void reset()
		{
			owned[0] = owned[1] = dry[0] = dry[1] = 0;
			for (int& r : reserve)
				r = -1;
			back = 0;
			wasSpent = false;
			nextLook = nextAct = 0.0f;
			bareSince = fragSince = -1.0f;
		}

		void onWStatus(const int t, const bool has)
		{
			put(owned, t, has);
			put(dry, t, false);
			if (!has && t == back)
				back = 0;
		}

		// H9Reserve (Strategy's maps): more rounds of a caliber than before are a restock. Which gun fires it is not known here: all are tried again.
		void onReserve(const int caliber, const int rounds)
		{
			if (caliber < 0 || caliber >= 64)
				return;
			if (reserve[caliber] >= 0 && rounds > reserve[caliber])
				dry[0] = dry[1] = 0;
			reserve[caliber] = rounds;
		}

		// the best gun it owns that is not known to be empty: Strategy's own before the others, no pistol if it can be helped; 0 none
		int gun() const
		{
			int pistol = 0;
			for (int t = ARMY_FIRST; t <= ARMY_LAST; t++)
				if (!isPistol(t) && bit(owned, t) && !bit(dry, t))
					return t;
			for (int t = 1; t < 64; t++)
			{
				if (!isGun(t) || !bit(owned, t) || bit(dry, t))
					continue;
				if (!isPistol(t))
					return t;
				if (!pistol)
					pistol = t;
			}
			return pistol;
		}

		int blade() const
		{
			return bit(owned, KATANA) ? KATANA : bit(owned, SEAL_KNIFE) ? SEAL_KNIFE : bit(owned, KNIFE) ? KNIFE : NO_WEAPON;
		}

		// One look. kit: the server gives each bot its kit (rcbot_kit_only): nothing of it is thrown away, an empty gun is put by for
		// another. Without it an empty gun is dropped, as TS's bots always did, and the game takes out the next.
		Act look(const Read& r, const bool kit, const bool enemy, const float now)
		{
			Act a;
			if (nextAct > now + 10.0f)
				nextAct = 0.0f;   // a new map's clock
			if (bareSince > now)
				bareSince = -1.0f;
			wasSpent = spent(r);
			if (!r.ok)
				return a;
			if (r.type != NO_WEAPON)
				bareSince = -1.0f;
			else if (bareSince < 0.0f)
				bareSince = now;
			if (r.type != FRAG)
				fragSince = -1.0f;
			else if (fragSince < 0.0f || fragSince > now)
				fragSince = now;
			if (kit && wasSpent)
			{
				put(dry, r.type, true);
				if (!back)
					back = r.type;
			}
			if (now < nextAct)
				return a;

			if (!kit)
			{
				if (wasSpent)
				{
					a.kind = DROP;
					nextAct = now + DROP_EVERY;
				}
				return a;
			}

			int want = -1;
			if (wasSpent)
			{
				want = gun();
				if (!want)
					want = blade();
			}
			else if (back && back != r.type && !bit(dry, back) && bit(owned, back) && !enemy && (isGun(r.type) || r.type == blade()))
			{
				want = back;
				back = 0;
			}
			else if (back && back == r.type)
				back = 0;
			else if (r.type == NO_WEAPON && now - bareSince >= (enemy ? BARE_FIGHT : BARE_CALM))
			{
				want = gun();   // one he owns: else his hands are what he has
				if (!want)
					want = -1;
			}
			else if (r.type == FRAG && now - fragSince >= FRAG_HELD)
			{
				want = gun();
				if (!want)
					want = -1;
			}
			if (want >= 0 && want != r.type)
			{
				a.kind = SELECT;
				a.type = want;
				nextAct = now + ACT_EVERY;
			}
			return a;
		}
	};
}

#endif
