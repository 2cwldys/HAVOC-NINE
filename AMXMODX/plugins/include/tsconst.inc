// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
// Copyright (C) 2005 Suzuka.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// TSFUN Constants
//

#if defined _tsconst_included
  #endinput
#endif
#define _tsconst_included

#define TSMAX_WEAPONS 70	// 38 TS 3.0 weapons (0-37) + throwing knife + H9's 39-63 + kung fu stats (64) + 5 custom weapon slots (65-69)

#define TSPWUP_NONE			0
#define TSPWUP_RANDOM			0
#define TSPWUP_SLOWMO 			1
#define TSPWUP_INFAMMO		 	2
#define TSPWUP_KUNGFU		 	4
#define TSPWUP_SLOWPAUSE 		8
#define TSPWUP_DFIRERATE		16
#define TSPWUP_GRENADE			32
#define TSPWUP_HEALTH			64
#define TSPWUP_ARMOR			128
#define TSPWUP_SUPERJUMP		256

#define TSITEM_KUNGFU			1<<0
#define TSITEM_SUPERJUMP		1<<1

#define TSKF_STUNTKILL			1<<0
#define TSKF_SLIDINGKILL		1<<1
#define TSKF_DOUBLEKILL			1<<2
#define TSKF_ISSPEC			1<<3
#define TSKF_KILLEDSPEC			1<<4

#define TSA_SILENCER			1
#define TSA_LASERSIGHT			2
#define TSA_FLASHLIGHT			4
#define TSA_SCOPE				8

#define TSMSG_NORMAL			6
#define TSMSG_WAITING			11
#define TSMSG_DEAD			1
#define TSMSG_KILLER			2
#define TSMSG_DEMOLITION		3
#define TSMSG_SPECIALIST		4
#define TSMSG_UNSTOPPABLE		5
#define TSMSG_THEONE			10

#define STUNT_NONE 0
#define STUNT_DUCK 1
#define STUNT_ROLL 2
#define STUNT_DIVE 3
#define STUNT_GETUP 4
#define STUNT_FLIP 5

enum {
  TSW_KUNG_FU = 0,
  TSW_GLOCK18,
  TSW_UNK1,
  TSW_UZI,
  TSW_M3,
  TSW_M4A1,
  TSW_MP5SD,
  TSW_MP5K,
  TSW_ABERETTAS,
  TSW_MK23,
  TSW_AMK23,
  TSW_USAS,
  TSW_DEAGLE,
  TSW_AK47,
  TSW_57,
  TSW_AUG,
  TSW_AUZI,
  TSW_TMP,
  TSW_M82A1,
  TSW_MP7,
  TSW_SPAS,
  TSW_GCOLTS,
  TSW_GLOCK20,
  TSW_UMP,
  TSW_M61GRENADE,
  TSW_CKNIFE,
  TSW_MOSSBERG,
  TSW_M16A4,
  TSW_MK1,
  TSW_C4,
  TSW_A57,
  TSW_RBULL,
  TSW_M60E3,
  TSW_SAWED_OFF,
  TSW_KATANA,
  TSW_SKNIFE,
  TSW_CONTENDER,
  TSW_ASKORPION,
  TSW_TKNIFE,    // 38: TSX's thrown knife stats, no game weapon
  TSW_PPSH41,    // 39: the PPSh-41 of H9's reTS (not in TS 3.0)
  TSW_LASERRIFLE,// 40: the laser rifle of H9's reTS (not in TS 3.0)
  TSW_MECHROCKET,// 41: the Mech rocket launcher of H9's reTS (not in TS 3.0, not in the buy menu)
  TSW_MG42,      // 42: the red laser MG42 of H9's reTS (not in TS 3.0)
  TSW_SMARTPISTOL,// 43: the smart pistol of H9's reTS (not in TS 3.0, not in the buy menu)
  TSW_SMARTSMG,  // 44: the smart SMG of H9's reTS (not in TS 3.0, not in the buy menu)
  TSW_MININGLASER,// 45: the mining laser of H9's reTS, a tool (not in TS 3.0, not in the buy menu)
  TSW_FLASHLIGHT, // 46: the held flashlight of H9's reTS, Apollo RP's Flashlight item (not in TS 3.0, not in the buy menu)
  TSW_SAPPERSTORCH,// 47: Strategy's Sapper's Torch, the build tool (H9's reTS only, only on h9_st_ maps, not in the buy menu)
  TSW_BUILDKIT,  // 48: Strategy's construction kit, the build menu (H9's reTS only, only on h9_st_ maps, not in the buy menu)
  TSW_MEDPACK,   // 49: Strategy's medpack, the Medic's heal (H9's reTS only, only on h9_st_ maps, not in the buy menu; st_medic)
  TSW_SENTRYKIT, // 50: Strategy's sentry kit in the hands (H9's reTS only, only on h9_st_ maps, not in the buy menu; st_sentry)
  TSW_SATCHEL, // 51: Strategy's satchel charge in the hand (likewise; st_antiveh)
  TSW_ENTMOVER, // 52: EntMod's entity mover, the phaser (H9's reTS only; EntMod's weapon_entmover alone gives it)
  TSW_TELEPORTER, // 53: Strategy's teleporter kit (H9's reTS only; st_tpad's h9_teleporter_set alone gives it)
  TSW_HALCYON, // 54: the HR-7 Halcyon, Strategy's MSR assault rifle (H9's reTS only, only on h9_st_ maps, not in the buy menu)
  TSW_RIPSAW, // 55: the KV-7 Ripsaw, the insurgents' assault rifle, likewise
  TSW_KESTREL, // 56: the HR-3 Kestrel, MSR's submachine gun, likewise
  TSW_JACKAL, // 57: the KV-3 Jackal, the insurgents' submachine gun, likewise
  TSW_MONSOON, // 58: the HR-9 Monsoon, MSR's light machine gun, likewise
  TSW_MAULER, // 59: the KV-12 Mauler, the insurgents' light machine gun, likewise
  TSW_MERIDIAN, // 60: the HR-11 Meridian, MSR's sniper rifle, likewise
  TSW_VULTURE, // 61: the KV-50 Vulture, the insurgents' sniper rifle, likewise
  TSW_WARDEN, // 62: the S-9 Warden, either side's sidearm, likewise
  TSW_BREAKER, // 63: the S-12 Breaker, either side's shotgun, likewise
};

/* The Specialists 3.0 names for ids the list above names after older weapons. */
#define TSW_BERETTA	TSW_UNK1	// Beretta 92F
#define TSW_SKORPION	TSW_TMP		// Skorpion
#define TSW_BRIEFCASE	TSW_C4		// Briefcase

/* 
valid tsweaponid in TS_GiveWeapon

1: "Glock 18"
3: "Mini Uzi"
4: "Benelli M3"
5: "M4A1"
6: "MP5SD"
7: "MP5K"
8: "Akimbo Berettas"
9: "Socom Mk23"
11: "Usas12"
12: "Desert Eagle"
13: "Ak47"
14: "FiveSeven"
15: "Steyr Aug"
17: "Steyr Tmp"
18: "Barrett M82"
19: "HK Pdw"
20: "Spas12"
21: "Akimbo colts"
22: "Glock 20"
23: "Mac10"
25: "Combat Knife"
26: "Mossberg 500"
27: "M16A4"
28: "Ruger Mk1"
24: "M61 Grenade"
29: "C4"
31: "Raging Bull"
32: "M60"
33: "Sawed off"
34: "Katana"
35: "Seal Knife"
36: "Contender G2"
39: "PPSh-41" (H9's reTS only)
40: "Laser Rifle" (H9's reTS only)
41: "Mech Rocket" (H9's reTS only)
42: "Red Laser MG42" (H9's reTS only)
43: "Smart Pistol" (H9's reTS only)
44: "Smart SMG" (H9's reTS only)
45: "Mining Laser" (H9's reTS only)
46: "Flashlight" (H9's reTS only)
47: "Sapper's Torch" (H9's reTS only, only on a Strategy map: h9_st_)
48: "Construction Kit" (H9's reTS only, only on a Strategy map: h9_st_)
49: "Medpack" (H9's reTS only, only on a Strategy map: h9_st_)
50: "Sentry Kit" (H9's reTS only, only on a Strategy map: h9_st_)
51: "Satchel" (likewise)
52: "Entity Mover" (H9's reTS only, and TS_GiveWeapon cannot give it: EntMod's weapon_entmover does)
53: "Teleporter" (H9's reTS only, and TS_GiveWeapon cannot give it: the plugin st_tpad does)
54: "HR-7 Halcyon" (H9's reTS only, only on a Strategy map: h9_st_)
55: "KV-7 Ripsaw" (likewise)
56: "HR-3 Kestrel" (likewise)
57: "KV-3 Jackal" (likewise)
58: "HR-9 Monsoon" (likewise)
59: "KV-12 Mauler" (likewise)
60: "HR-11 Meridian" (likewise)
61: "KV-50 Vulture" (likewise)
62: "S-9 Warden" (likewise)
63: "S-12 Breaker" (likewise)

valid pwuptype in TS_GivePwUp

0: "Random"
1: "Slow Motion"
2: "Infinite Clip"
4: "Kung Fu"
8: "Slow Pause"
16: "Double Firerate"
32: "Grenade"
64: "Health"
128: "Armor"
256: "Superjump"

*/


