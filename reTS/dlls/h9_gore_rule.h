// H9 gore: what a killing blow, or a hit on a body, takes off. A pure function of the blow, the numbers of the cvars (h9_gore.cpp) and a
// seed, with no engine: the same for players, bots and the adventure's monsters, and tested by cl_dll/tests/gore_test.cpp.
//
//   how hard   the damage the blow did to the part, a quarter of what it did elsewhere, and half of what the part took in the seconds
//              before (Wear). A creature with more health than a player counts it by the root of its health: 400 health halve it.
//   a limb     the part that was hit, if the blow was as hard as the kind of weapon needs: at that damage its chance, more above it in
//              proportion, at most LIMB_MOST. At the joint nearer to the hit.
//              A leg needs LEG_NEED of it, as the game halves the damage there; not for a blast, which has no hit place.
//   the head   a bullet or pellets burst it, by a chance and a need of their own (HEAD_STRONG times for a heavy calibre and a shotgun
//              close up); a blast bursts it and a blade takes it off whole, by the numbers of a limb.
//   a bullet   of any gun that kills may take the part it hit, however little damage it did: its chance up to the damage of its kind, more
//              above it in proportion, at most BULLET_LIMB_MOST and BULLET_HEAD_MOST, which keeps it under the strong kinds.
//   a fist     takes nothing off, nor does a fire or a car.
//   a fall     that kills takes a leg, by lot which, at the knee: its chance at the damage it needs, more above it in proportion, at most
//              LIMB_MOST. FALL_BOTH times as hard as it needs, the other leg too by the same chance.
//   a blast    hits the whole body: half its damage counts for every part. It tries every part, by how near to it the part was: the side turned to
//              it loses its limbs. At most blastParts. In proportion to the damage and less from far away (BlastAway), but the part
//              nearest to a blast that kills always has BLAST_LEAST of the kind's chance.
//   a droid    (and any machine of human shape): every chance times droid, at most LIMB_MOST and HEAD_MOST.
//              A mech loses nothing and bleeds nothing; the rule is never asked.
//   a body     on the ground: the chance times corpse, at most corpseMost, and at most corpseParts after the death. And what it takes adds up
//              for as long as it lies (Taken, Worn): a part comes off for certain at limb, and at pile the trunk bursts with all that is left.
//              A blast near it counts up to BLAST_CLOSE times.
#pragma once

#include "h9_gore_parts.h"

namespace h9gore
{
enum Kind
{
	KIND_BLADE = 0,
	KIND_HEAVY,
	KIND_SHOTGUN, // close up; from afar its pellets are KIND_OTHER
	KIND_BLAST,
	KIND_OTHER,
	KIND_FALL, // the damage is on both legs, half each
	KIND_N
};

// What a player's model is, by its name: the words h9_tts gives a Mech's, a droid's and a bot's voice for. A sentry gun and a gunship are
// machines of no human shape: as a mech
enum Machine
{
	MACHINE_NOT = 0,
	MACHINE_DROID,
	MACHINE_MECH
};

inline int MachineOf(const char* model)
{
	char name[128];
	int n = 0;
	for (; model != nullptr && model[n] != 0 && n < (int)sizeof(name) - 1; n++)
		name[n] = (char)(model[n] >= 'A' && model[n] <= 'Z' ? model[n] + 32 : model[n]);
	name[n] = 0;
	const char* mech = strstr(name, "mech");
	if ((mech != nullptr && strncmp(mech, "mechanic", 8) != 0) || strstr(name, "ed209") != nullptr || strstr(name, "sentry") != nullptr || strstr(name, "gunship") != nullptr)
		return MACHINE_MECH;
	return strstr(name, "droid") != nullptr || strstr(name, "robo") != nullptr || strstr(name, "_bot") != nullptr ? MACHINE_DROID : MACHINE_NOT;
}

const float LIMB_MOST = 0.9f;
const float HEAD_MOST = 0.95f;
const float HEAD_STRONG = 2.0f;
const float BULLET_LIMB_MOST = 0.2f;
const float BULLET_HEAD_MOST = 0.45f;
const float BLAST_LEAST = 0.12f;
const float BLAST_CLOSE = 3.0f;
const float LEG_NEED = 0.5f; // the game deals half the damage to a leg
const float WEAR_SECONDS = 3.0f; // how long a hit still counts for the next one
const float FALL_BOTH = 2.0f;    // a fall this many times as hard as it needs may take both legs

struct Numbers
{
	float all;            // times every chance
	float chance[KIND_N]; // 0..1, at the damage it needs
	float need[KIND_N];
	float headChance, headNeed;
	float droid; // times every chance for a droid
	int blastParts;
	float limb, pile; // the damage a body's part, and the whole body, can take; 0: never by that
	float corpse, corpseMost;
	int corpseParts;
	float fist; // how much of a fist's blow (a punch, a kick, a pistol whip) counts on a body towards limb and pile, 0..1; 0: none
};

// What somebody took in the last seconds, part by part; every blow adds to it
struct Wear
{
	float time;
	float part[PART_N], trunk;
	void Age(float now)
	{
		float left = 1.0f - (now - time) / WEAR_SECONDS;
		left = left < 0.0f ? 0.0f : (left > 1.0f ? 1.0f : left);
		for (int p = 0; p < PART_N; p++)
			part[p] *= left;
		trunk *= left;
		time = now;
	}
};

struct Blow
{
	int kind;
	bool shot;               // a bullet or pellets (KIND_OTHER is also a fist)
	bool corpse;
	bool droid;
	float part[PART_N];      // the damage this blow did, part by part
	float trunk;
	Wear before;             // aged to now, without this blow
	float maxHealth;
	float chance;            // the victim's own factor (a monster's script), 1 usually
	bool has[PART_N];        // the model has it
	unsigned char off[PART_N]; // and it is gone already (a Level)
	int offAsCorpse;         // how many came off after the death
	unsigned char joint[PART_N]; // the joint nearer to the hit, a Level
	float near01[PART_N];    // a blast: 1 the part nearest to it .. 0 the far side
	float away, close;       // and BlastAway, BlastClose
};

struct Cuts
{
	unsigned char level[PART_N]; // newly off; 0 nothing
	int count;
};

// Numbers out of a seed, the same on every machine
struct Dice
{
	unsigned int s;
	explicit Dice(unsigned int seed) : s(seed * 2654435761u + 0x9e3779b9u) {}
	unsigned int Next()
	{
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		if (s == 0)
			s = 0x6d2b79f5u;
		return s;
	}
	float F01() { return (float)(Next() >> 8) * (1.0f / 16777216.0f); }
	float Range(float a, float b) { return a + (b - a) * F01(); }
};

inline float HealthScale(float maxHealth)
{
	return maxHealth > 100.0f ? sqrtf(100.0f / maxHealth) : 1.0f;
}

// By how far a blast was from him: what is left of its force on limbs, and how much more of it a body on the ground takes
inline float BlastAway(float dist) { return dist < 250.0f ? 1.0f : (dist > 800.0f ? 0.0f : 1.0f - (dist - 250.0f) / 550.0f); }
inline float BlastClose(float dist) { return dist < 120.0f ? 1.0f : (dist > 400.0f ? 0.0f : 1.0f - (dist - 120.0f) / 280.0f); }

inline float HowHard(const Blow& b, int part)
{
	float all = b.trunk;
	for (int p = 0; p < PART_N; p++)
		all += b.part[p];
	if (b.kind == KIND_BLAST) // it hits the whole body at once
		return (0.5f * all + 0.5f * b.before.part[part]) * HealthScale(b.maxHealth);
	return (b.part[part] + 0.25f * (all - b.part[part]) + 0.5f * b.before.part[part]) * HealthScale(b.maxHealth);
}

// How hard a fall was: all its damage, whatever part it is on
inline float FallHard(const Blow& b)
{
	float all = b.trunk;
	for (int p = 0; p < PART_N; p++)
		all += b.part[p];
	return all * HealthScale(b.maxHealth);
}

// The chance that the part comes off, 0..1
inline float Chance(const Blow& b, const Numbers& n, int part)
{
	if (!b.has[part] || b.off[part] != 0 || (b.part[part] <= 0.0f && b.kind != KIND_BLAST) || (b.corpse && b.offAsCorpse >= n.corpseParts))
		return 0.0f;
	if (b.kind == KIND_OTHER && !b.shot)
		return 0.0f; // a fist, a fire
	if (b.kind == KIND_FALL && part != PART_LEGL && part != PART_LEGR)
		return 0.0f;
	const float hard = HowHard(b, part);
	const bool strong = b.kind != KIND_OTHER, burst = part == PART_HEAD && b.kind != KIND_BLADE && b.kind != KIND_BLAST;
	const float most = burst ? HEAD_MOST : LIMB_MOST;
	const float leg = (part == PART_LEGL || part == PART_LEGR) && b.kind != KIND_BLAST ? LEG_NEED : 1.0f;
	float p = 0.0f;
	if (b.kind == KIND_FALL)
	{
		const float hard = FallHard(b);
		if (n.need[KIND_FALL] > 0.0f && hard >= n.need[KIND_FALL])
			p = n.chance[KIND_FALL] * hard / n.need[KIND_FALL];
	}
	else if (b.kind == KIND_BLAST)
	{
		p = n.need[KIND_BLAST] > 0.0f ? n.chance[KIND_BLAST] * hard / n.need[KIND_BLAST] * b.away : 0.0f;
		p = p > n.chance[KIND_BLAST] * BLAST_LEAST ? p : n.chance[KIND_BLAST] * BLAST_LEAST;
	}
	else if (strong)
	{
		const float need = burst ? n.headNeed : n.need[b.kind] * leg;
		if (need > 0.0f && hard >= need)
			p = (burst ? n.headChance * HEAD_STRONG : n.chance[b.kind]) * hard / need;
	}
	if (b.shot && b.kind != KIND_BLADE && b.kind != KIND_BLAST)
	{
		const float need = burst ? n.headNeed : n.need[KIND_OTHER] * leg, cap = burst ? BULLET_HEAD_MOST : BULLET_LIMB_MOST;
		float bullet = burst ? n.headChance : n.chance[KIND_OTHER];
		if (need > 0.0f && hard > need)
			bullet *= hard / need;
		bullet = bullet > cap ? cap : bullet;
		p = p > bullet ? p : bullet;
	}
	if (b.kind == KIND_BLAST)
		p *= b.near01[part];
	if (b.droid)
		p *= n.droid;
	p = p > most ? most : p;
	p *= n.all * b.chance;
	if (b.corpse)
	{
		p *= n.corpse;
		p = p > n.corpseMost ? n.corpseMost : p;
	}
	return p > 1.0f ? 1.0f : (p < 0.0f ? 0.0f : p);
}

inline void TakeOff(const Blow& b, Cuts& out, int p)
{
	if (p == PART_HEAD)
		out.level[p] = b.kind == KIND_BLADE ? HEAD_CUT : HEAD_BURST;
	else
		out.level[p] = b.joint[p] == LEVEL_FAR ? LEVEL_FAR : LEVEL_NEAR;
	out.count++;
}

inline Cuts Roll(const Blow& b, const Numbers& n, unsigned int seed)
{
	Cuts out;
	memset(&out, 0, sizeof(out));
	Dice dice(seed);
	float roll[PART_N];
	for (int p = 0; p < PART_N; p++)
		roll[p] = dice.F01();

	const auto take = [&](int p) { TakeOff(b, out, p); };
	if (b.kind == KIND_BLAST)
	{
		// the nearest first
		bool tried[PART_N] = {false, false, false, false, false};
		int most = b.corpse ? n.corpseParts - b.offAsCorpse : n.blastParts;
		most = most > n.blastParts ? n.blastParts : most;
		for (int k = 0; k < PART_N && out.count < most; k++)
		{
			int best = -1;
			for (int p = 0; p < PART_N; p++)
				if (!tried[p] && (best < 0 || b.near01[p] > b.near01[best]))
					best = p;
			tried[best] = true;
			if (roll[best] < Chance(b, n, best))
				take(best);
		}
		return out;
	}
	if (b.kind == KIND_FALL)
	{
		// one leg by lot; the other only after a fall much harder than it needs
		int first = dice.F01() < 0.5f ? PART_LEGL : PART_LEGR, second = PART_LEGL + PART_LEGR - first;
		if (Chance(b, n, first) <= 0.0f)
			first = second, second = -1;
		if (roll[first] < Chance(b, n, first))
			take(first);
		if (second >= 0 && out.count > 0 && n.need[KIND_FALL] > 0.0f && FallHard(b) >= FALL_BOTH * n.need[KIND_FALL] && (!b.corpse || b.offAsCorpse + out.count < n.corpseParts) &&
			roll[second] < Chance(b, n, second))
			take(second);
		return out;
	}
	// the part the blow did most to
	int hit = -1;
	for (int p = 0; p < PART_N; p++)
		if (b.part[p] > 0.0f && b.has[p] && b.off[p] == 0 && (hit < 0 || b.part[p] > b.part[hit]))
			hit = p;
	if (hit >= 0 && roll[hit] < Chance(b, n, hit))
		take(hit);
	return out;
}

// The stock numbers of the cvars
// What a body has taken since the death. It does not wear off
struct Taken
{
	float part[PART_N], all;
};

// One hit more on a body: a gun's, a blade's or a blast's; a fist's (a punch, a kick, a pistol whip) at fist of its damage (Numbers::fist),
// so it takes many more of them; nothing else counts, a fall neither. part and trunk: this hit's alone, where b may hold a volley
inline void Count(Taken& t, const Blow& b, const float* part, float trunk, float fist = 0.0f)
{
	if (b.kind == KIND_FALL)
		return;
	const bool byFist = b.kind == KIND_OTHER && !b.shot;
	if (byFist && fist <= 0.0f)
		return;
	const bool blast = b.kind == KIND_BLAST;
	const float weight = HealthScale(b.maxHealth) * (blast ? 1.0f + (BLAST_CLOSE - 1.0f) * b.close : 1.0f) * (byFist ? (fist > 1.0f ? 1.0f : fist) : 1.0f);
	float all = trunk;
	for (int p = 0; p < PART_N; p++)
		all += part[p];
	for (int p = 0; p < PART_N; p++)
		t.part[p] += (blast ? 0.5f * all * b.near01[p] : part[p]) * weight;
	t.all += all * weight;
}

// What has added up takes off, besides what the dice took. True: the trunk bursts, and everything that was left on it is in out
inline bool Worn(const Blow& b, const Numbers& n, const Taken& t, Cuts& out)
{
	if (!b.corpse || n.all <= 0.0f || n.corpse <= 0.0f || b.chance <= 0.0f || (b.kind == KIND_OTHER && !b.shot && n.fist <= 0.0f))
		return false;
	const bool pile = n.pile > 0.0f && t.all >= n.pile;
	for (int p = 0; p < PART_N; p++)
		if (b.has[p] && b.off[p] == 0 && out.level[p] == 0 && (pile || (n.limb > 0.0f && t.part[p] >= n.limb && b.offAsCorpse + out.count < n.corpseParts)))
			TakeOff(b, out, p);
	return pile;
}

// A shell that kills: the body bursts, everything it has comes off and a pile is left. direct: what the shell itself struck, always; else
// within the blast's inner radius by the chance. False where the numbers or the creature let nothing come off
inline bool Burst(const Blow& b, const Numbers& n, bool direct, float dist, float inner, float chance, unsigned int seed, Cuts& out)
{
	if (b.kind != KIND_BLAST || n.all <= 0.0f || n.chance[KIND_BLAST] <= 0.0f || b.chance <= 0.0f || (!direct && dist > inner))
		return false;
	Dice dice(seed ^ 0x5bd1u);
	if (!direct && dice.F01() >= chance)
		return false;
	for (int p = 0; p < PART_N; p++)
		if (b.has[p] && b.off[p] == 0 && out.level[p] == 0)
			TakeOff(b, out, p);
	return true;
}

inline Numbers StockNumbers()
{
	Numbers n;
	n.all = 1.0f;
	n.chance[KIND_BLADE] = 0.40f;
	n.need[KIND_BLADE] = 25.0f;
	n.chance[KIND_HEAVY] = 0.30f;
	n.need[KIND_HEAVY] = 45.0f;
	n.chance[KIND_SHOTGUN] = 0.35f;
	n.need[KIND_SHOTGUN] = 40.0f;
	n.chance[KIND_BLAST] = 0.50f;
	n.need[KIND_BLAST] = 50.0f;
	n.chance[KIND_OTHER] = 0.05f;
	n.need[KIND_OTHER] = 30.0f;
	n.chance[KIND_FALL] = 0.25f;
	n.need[KIND_FALL] = 100.0f;
	n.headChance = 0.15f;
	n.headNeed = 30.0f;
	n.droid = 2.0f;
	n.blastParts = 3;
	n.corpse = 0.5f;
	n.corpseMost = 0.25f;
	n.corpseParts = 5;
	n.limb = 100.0f;
	n.pile = 500.0f;
	n.fist = 0.35f;
	return n;
}
} // namespace h9gore
