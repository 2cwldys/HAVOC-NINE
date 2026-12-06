// msscript: the numbers of a player's hit on a monster, with no engine (equip.cpp and tsgame.cpp use them; the harness's
// --selftest and msscript_crit test check them: selftest.h).
//  - The skill's part: a melee blow by its skill's Power from 0.8 (a new character) to 1.5 (STATPROP_MAX_VALUE); a gun's
//    bullet, or the Mech rocket's blast, by its own skill's Power (GUN_STAT, else its GUN_CLASS's) from 1.0 to 1.5: a gun
//    already deals TS's full damage for a new character, and training it raises that. Under the item's level
//    (BASE_LEVEL_REQ, by the skill's Proficiency) either does 60%.
//  - Critical hits: the weapon part of msr-web's design (msr-web, msc/game/server/Player/player.cpp, "Critical hits"; its
//    docs/SPELLS.md and docs/TESTS.md), our own GPLv3 code, brought over and adapted to TS's hits. Master Sword Classic
//    had none. A hit can crit when it is the player's own gun bullet, melee blow or kung fu blow on a monster, by the
//    skill it teaches; not an ability's blast, a Volatile Rounds burst, damage over time, an explosion or a monster's
//    hit on a player. The game sees hits, not attacks: a shotgun's pellets are eight hits. So the roll is not the hit's:
//    the first hit of a kind (a skill) makes it, and every hit of that kind within the window takes the same answer (all
//    the pellets crit, or none does). The first hit of a roll that gets through (deals damage) settles it: a crit is
//    then told and heard, or the next roll's chance grows by the build-up.
#pragma once

// The table
#define HIT_MELEE_SKILL_MIN 0.8f // a melee blow's skill factor at Power 0 ...
#define HIT_MELEE_SKILL_MAX 1.5f // ... and at the most Power
#define HIT_GUN_SKILL_MIN 1.0f	 // a gun's bullet (or the Mech rocket's blast) at Power 0 ...
#define HIT_GUN_SKILL_MAX 1.5f	 // ... and at the most Power
#define HIT_POWER_MAX 100.0f	 // the most Power (statdefs.h STATPROP_MAX_VALUE)
#define HIT_UNDER_LEVEL 0.6f	 // what a hit does under the item's BASE_LEVEL_REQ

#define CRIT_WEAPON_CHANCE 2.0f		  // percent, for a new character
#define CRIT_WEAPON_CHANCE_SKILL 0.1f // percent more for each level of the weapon's own skill (GetSkillStat): 12% at 100
#define CRIT_WEAPON_BUILD 0.25f		  // percent added to the chance by each settled roll that did not crit; a crit clears it
#define CRIT_WEAPON_MULT 1.5f		  // what a crit multiplies the hit by, before the monster's takedmg weighs its element
#define CRIT_WINDOW 0.25f			  // seconds: a melee or kung fu blow's roll covers the blows of its skill this long
#define CRIT_WINDOW_GUN 0.05f		  // a bullet's: one shot. A shotgun's pellets land in one frame and share it; automatic
									  // fire (about 0.1 s apart at 10 rounds a second) rolls each round, so a crit is a
									  // round's and the build-up grows by the round, as a shotgun's grows by the shot
#define CRIT_SOUND "msscript/crit.wav" // to the attacker alone (sounds/make_sounds.mjs makes it)

static inline float MSHit_Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

// The skill's factor by its Power (0..HIT_POWER_MAX)
static inline float MSHit_MeleeSkillFactor(float Power)
{
	return HIT_MELEE_SKILL_MIN + (HIT_MELEE_SKILL_MAX - HIT_MELEE_SKILL_MIN) * MSHit_Clamp01(Power / HIT_POWER_MAX);
}
static inline float MSHit_GunSkillFactor(float Power)
{
	return HIT_GUN_SKILL_MIN + (HIT_GUN_SKILL_MAX - HIT_GUN_SKILL_MIN) * MSHit_Clamp01(Power / HIT_POWER_MAX);
}
// Under the item's level (its BASE_LEVEL_REQ, 0 for none) by the skill's Proficiency
static inline float MSHit_LevelFactor(int Proficiency, int LevelReq)
{
	return Proficiency < LevelReq ? HIT_UNDER_LEVEL : 1.0f;
}

// A player's crit state
struct mscrit_t
{
	float Built;	// percent the rolls that did not crit have added
	float RollTime; // when the roll in force was made
	int RollSkill;	// the skill it was made for
	bool Rolled;	// a roll is in force (or was)
	bool RollCrit;	// its answer
	bool Settled;	// a hit of it has got through
};

// Percent, by the level of the weapon's skill and the build-up
static inline float MSCrit_Chance(int SkillLevel, float Built)
{
	return CRIT_WEAPON_CHANCE + CRIT_WEAPON_CHANCE_SKILL * (SkillLevel > 0 ? SkillLevel : 0) + Built;
}

// Whether this hit crits: a new roll when none of this skill is in force within its window, else the roll's answer.
// Random100 is a fresh number from 0 to 100 (the caller's RANDOM_FLOAT), used only when a roll is made
static inline bool MSCrit_Roll(mscrit_t &C, float Now, int Skill, bool Bullet, int SkillLevel, float Random100)
{
	float Window = Bullet ? CRIT_WINDOW_GUN : CRIT_WINDOW;
	float Since = Now - C.RollTime;
	if (!C.Rolled || C.RollSkill != Skill || Since < 0 || Since >= Window)
	{
		C.Rolled = true;
		C.RollTime = Now;
		C.RollSkill = Skill;
		C.RollCrit = Random100 < MSCrit_Chance(SkillLevel, C.Built);
		C.Settled = false;
	}
	return C.RollCrit;
}

// A hit of the roll in force got through: the first settles it. True when it settles a crit (told and heard now)
static inline bool MSCrit_Landed(mscrit_t &C)
{
	if (!C.Rolled || C.Settled)
		return false;
	C.Settled = true;
	if (!C.RollCrit)
	{
		C.Built += CRIT_WEAPON_BUILD;
		return false;
	}
	C.Built = 0;
	return true;
}
