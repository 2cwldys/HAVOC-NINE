// msscript: checks of the hit's numbers (hitmath.h: the skill's factors, the level's penalty, critical hits) and of the hit
// log's sentences (hitline.h), with no engine. Run by the harness (msharness --selftest; test/hitmath.mjs) and by the
// plugin's msscript_crit test on a server. Check is called once a check, with its verdict and what it checked.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hitmath.h"
#include "hitline.h"
#include "travelrules.h"
#include "guards_calc.h"
#include "salecalc.h"
#include "looks.h"
#include "smartlink_calc.h"
#include "carry_calc.h"
#include "../host/msscript_sounds.h"
#include "../character/implants.h" // MSImplant_SelfTest: implants' slots, capacity, cost and neural load

void MSAnim_SelfTest(void (*Check)(bool Ok, const char *pszWhat)); // the sequence checks of src/monsters/animation.cpp

static inline bool MSSelfTest_Near(float a, float b) { return fabs(a - b) < 0.0005f; }

static void MSSelfTest_Run(void (*Check)(bool Ok, const char *pszWhat))
{
	char What[256];
	MSTravel_SelfTest(Check); // the exits' vote and light (travelrules.h)
	MSGuard_SelfTest(Check);  // the soldiers' foes, chase, posts and models (guards_calc.h)
	MSSale_SelfTest(Check);   // what a salesman pays for gear by its rating and condition (salecalc.h)
	MSLook_SelfTest(Check);   // the look a character keeps for the character screen, and the figure it wears there (looks.h)
	MSImplant_SelfTest(Check); // implants' rules (src/character/implants.cpp)
	MSSmart_SelfTest(Check);  // the Smart Link's lock rule (smartlink_calc.h)
	MSCarry_SelfTest(Check);  // what a strike's monster carries and its chest gives besides its rolls (carry_calc.h)
	MSAnim_SelfTest(Check);   // a sequence outside the model's table gives no event, flags, rate, blend or box (animation.cpp)
#define MSST_NUM(got, want, text)                                                                                       \
	do                                                                                                                  \
	{                                                                                                                   \
		float g_ = (float)(got), w_ = (float)(want);                                                                    \
		snprintf(What, sizeof(What), "%s: %.4f (want %.4f)", text, g_, w_);                                             \
		Check(MSSelfTest_Near(g_, w_), What);                                                                           \
	} while (0)

	// The skill's part
	MSST_NUM(MSHit_GunSkillFactor(0), 1.0f, "a gun at Power 0");
	MSST_NUM(MSHit_GunSkillFactor(50), 1.25f, "a gun at Power 50");
	MSST_NUM(MSHit_GunSkillFactor(100), 1.5f, "a gun at Power 100");
	MSST_NUM(MSHit_GunSkillFactor(250), 1.5f, "a gun above the most Power stays at the most");
	MSST_NUM(MSHit_GunSkillFactor(-5), 1.0f, "a gun under Power 0 stays at the least");
	MSST_NUM(MSHit_MeleeSkillFactor(0), 0.8f, "a melee blow at Power 0");
	MSST_NUM(MSHit_MeleeSkillFactor(100), 1.5f, "a melee blow at Power 100");
	MSST_NUM(MSHit_LevelFactor(2, 3), 0.6f, "under the item's level");
	MSST_NUM(MSHit_LevelFactor(3, 3), 1.0f, "at the item's level");
	MSST_NUM(MSHit_LevelFactor(0, 0), 1.0f, "an item with no level");
	MSST_NUM(20 * MSHit_GunSkillFactor(100) * MSHit_LevelFactor(0, 5), 18.0f, "a 20 bullet, Power 100, under the gun's level");

	// The chance by the skill's level, and the build-up
	MSST_NUM(MSCrit_Chance(0, 0), 2.0f, "crit chance at skill 0");
	MSST_NUM(MSCrit_Chance(10, 0), 3.0f, "crit chance at skill 10");
	MSST_NUM(MSCrit_Chance(100, 0), 12.0f, "crit chance at skill 100");
	MSST_NUM(MSCrit_Chance(0, 0.5f), 2.5f, "crit chance at skill 0 after two rolls that did not crit");

	mscrit_t C;
	memset(&C, 0, sizeof(C));
	Check(!MSCrit_Roll(C, 10.0f, 7, true, 0, 99.0f), "a roll of 99 at 2% does not crit");
	Check(!MSCrit_Landed(C), "a settled roll that did not crit tells nothing");
	MSST_NUM(C.Built, CRIT_WEAPON_BUILD, "a failed roll builds the chance up");
	Check(!MSCrit_Landed(C), "a roll settles once");
	MSST_NUM(C.Built, CRIT_WEAPON_BUILD, "a roll builds up once, however many of its hits land");
	MSCrit_Roll(C, 11.0f, 7, true, 0, 99.0f);
	MSCrit_Landed(C);
	MSST_NUM(C.Built, 2 * CRIT_WEAPON_BUILD, "two failed rolls build up twice");
	MSCrit_Roll(C, 12.0f, 7, true, 0, 99.0f); // a roll whose hits never get through: as if never made
	MSCrit_Roll(C, 13.0f, 7, true, 0, 99.0f);
	MSCrit_Landed(C);
	MSST_NUM(C.Built, 3 * CRIT_WEAPON_BUILD, "a roll that no hit settled builds nothing");
	Check(MSCrit_Roll(C, 14.0f, 7, true, 0, 2.6f), "the built chance (2.75%) takes a roll of 2.6");
	Check(MSCrit_Landed(C), "a settled crit is told");
	MSST_NUM(C.Built, 0, "a crit clears the build-up");
	Check(!MSCrit_Roll(C, 15.0f, 7, true, 0, 2.6f), "after the crit, 2.6 is over the 2% again");

	// The window: a melee blow's roll covers its skill's blows for CRIT_WINDOW, a bullet's one shot
	memset(&C, 0, sizeof(C));
	Check(MSCrit_Roll(C, 20.0f, 1, false, 0, 0.0f), "a melee blow crits on a roll of 0");
	Check(MSCrit_Roll(C, 20.2f, 1, false, 0, 99.0f), "a blow of that skill 0.2 s later shares the crit");
	Check(!MSCrit_Roll(C, 20.0f + CRIT_WINDOW + 0.01f, 1, false, 0, 99.0f), "a blow after the window rolls again");
	Check(MSCrit_Roll(C, 30.0f, 2, true, 0, 0.0f), "a shotgun's first pellet crits");
	Check(MSCrit_Roll(C, 30.0f, 2, true, 0, 99.0f), "its other pellets in the same frame crit with it");
	Check(!MSCrit_Roll(C, 30.1f, 2, true, 0, 99.0f), "an automatic gun's next round, 0.1 s on, rolls its own");
	Check(MSCrit_Roll(C, 30.11f, 3, false, 0, 0.0f), "a blow of another skill inside the window rolls its own");
	Check(!MSCrit_Roll(C, 29.0f, 3, false, 0, 99.0f), "time going back (a new map) rolls again");

	// The multiplier, before the monster's takedmg weighs the element
	MSST_NUM(20 * CRIT_WEAPON_MULT, 30.0f, "a crit of 20");
	MSST_NUM(20 * CRIT_WEAPON_MULT * 1.5f, 45.0f, "a crit Shock hit of 20 on a Robot Grunt (lightning 1.5)");

	// The hit log's sentences
	struct line_t
	{
		const char *Name;
		int Hits, Misses, Crits;
		float Damage;
		const char *Word, *Want;
	};
	static const line_t Lines[] = {
		{"a Robot Grunt", 1, 0, 0, 6.8f, "ballistic", "You hit the Robot Grunt for 6.8 ballistic damage."},
		{"a Robot Grunt", 1, 0, 1, 12, "ballistic", "You critically hit the Robot Grunt for 12 ballistic damage."},
		{"a Robot Grunt", 6, 0, 0, 41, "shock", "You hit the Robot Grunt 6 times for 41 shock damage."},
		{"a Robot Grunt", 6, 0, 2, 41, "ballistic", "You hit the Robot Grunt 6 times for 41 ballistic damage, 2 of them critical."},
		{"a Robot Grunt", 3, 0, 1, 33, "ballistic", "You hit the Robot Grunt 3 times for 33 ballistic damage, one of them critical."},
		{"a Robot Grunt", 2, 0, 2, 30, "ballistic", "You hit the Robot Grunt twice for 30 ballistic damage, both of them critical."},
		{"a Robot Grunt", 8, 0, 8, 120, "ballistic", "You hit the Robot Grunt 8 times for 120 ballistic damage, all of them critical."},
		{"a Robot Grunt", 4, 2, 1, 27, "ballistic", "You hit the Robot Grunt 4 times for 27 ballistic damage, one of them critical, and miss twice."},
		{"a Robot Grunt", 4, 2, 0, 27, "ballistic", "You hit the Robot Grunt 4 times for 27 ballistic damage and miss twice."},
		{"a Robot Grunt", 1, 1, 1, 15, "ballistic", "You critically hit the Robot Grunt for 15 ballistic damage and miss once."},
		{"an Excavator", 1, 0, 1, 52, "", "You critically hit the Excavator for 52 damage."},
		{"Grimjaw", 2, 0, 1, 40, "slash", "You hit Grimjaw twice for 40 slash damage, one of them critical."},
		{"a Robot Grunt", 0, 3, 0, 0, "", "You miss the Robot Grunt 3 times."},
		{"a Robot Grunt", 0, 1, 0, 0, "", "You miss the Robot Grunt."},
	};
	for (int i = 0; i < (int)(sizeof(Lines) / sizeof(Lines[0])); i++)
	{
		const line_t &L = Lines[i];
		char Got[200];
		MSHitLine(L.Name, L.Hits, L.Misses, L.Crits, L.Damage, L.Word, Got, sizeof(Got));
		snprintf(What, sizeof(What), "hit line \"%s\"%s%s", Got, strcmp(Got, L.Want) ? " want " : "", strcmp(Got, L.Want) ? L.Want : "");
		Check(!strcmp(Got, L.Want), What);
	}
#undef MSST_NUM

	// The kind of a monster's sound (host/msscript_sounds.h)
	struct sound_t
	{
		const char *Event, *Sample;
		soundkind_t Want;
	};
	static const sound_t Sounds[] = {
		{"", "monsters/spider/spideridle.wav", SOUNDKIND_IDLE},
		{"", "monsters/zombie1/zo_attack1.wav", SOUNDKIND_IDLE},
		{"npcatk_hunt", "monsters/spider/spideridle.wav", SOUNDKIND_IDLE},
		{"npcatk_lost_sight", "monsters/zombie1/zo_alert20.wav", SOUNDKIND_IDLE},
		{"game_damaged", "monsters/spider/spiderhiss.wav", SOUNDKIND_PAIN},
		{"npc_flinch", "monsters/spider/spiderdie.wav", SOUNDKIND_PAIN},
		{"game_struck", "weapons/cbar_hitbod1.wav", SOUNDKIND_HIT},
		{"game_struck", "monsters/guardian/struck1.wav", SOUNDKIND_HIT},
		{"game_dodamage", "zombie/claw_miss1.wav", SOUNDKIND_HIT},
		{"frame_run1", "common/npc_step1.wav", SOUNDKIND_STEP},
		{"walk_step", "debris/flesh1.wav", SOUNDKIND_STEP},
		{"game_struck", "debris/flesh1.wav", SOUNDKIND_HIT},
		{"do_fireball", "magic/energy1.wav", SOUNDKIND_EFFECT},
		{"npc_targetsighted", "monsters/zombie1/zo_alert10.wav", SOUNDKIND_CRY},
		{"game_death", "monsters/spider/spiderdie.wav", SOUNDKIND_DEATH},
	};
	for (int i = 0; i < (int)(sizeof(Sounds) / sizeof(Sounds[0])); i++)
	{
		soundkind_t Got = SoundKind(Sounds[i].Event, Sounds[i].Sample);
		snprintf(What, sizeof(What), "sound %s in \"%s\": kind %d (want %d)", Sounds[i].Sample, Sounds[i].Event, Got, Sounds[i].Want);
		Check(Got == Sounds[i].Want, What);
	}
	Check(SoundNumber("0.8") && SoundNumber("0") && SoundNumber(".5") && SoundNumber("-1"), "an attenuation is a number");
	Check(!SoundNumber("common/npc_step2.wav") && !SoundNumber("SOUND_STEP2") && !SoundNumber("") && !SoundNumber("3step.wav"), "a file's name is none");
	Check(VoiceMayStart(SOUNDKIND_IDLE, SOUNDKIND_DEATH, false), "any voice in silence");
	Check(!VoiceMayStart(SOUNDKIND_IDLE, SOUNDKIND_IDLE, true), "no idle noise over another");
	Check(!VoiceMayStart(SOUNDKIND_PAIN, SOUNDKIND_PAIN, true), "no cry of pain over another");
	Check(VoiceMayStart(SOUNDKIND_PAIN, SOUNDKIND_IDLE, true), "pain over an idle noise");
	Check(VoiceMayStart(SOUNDKIND_CRY, SOUNDKIND_CRY, true), "a speaker's next words");
	Check(!VoiceMayStart(SOUNDKIND_CRY, SOUNDKIND_DEATH, true), "nothing over a death cry");
}
