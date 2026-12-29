// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
// Copyright (C) 2004 Lukasz Wlasinski.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// TSX Module
//

#include "amxxmodule.h"
#include "tsx.h"

// The last field is the points the game gives for a kill (TSGetPointsForFrag): 2 for kung fu (close
// combat) and a thrown knife, 1 for everything else, the knives and the katana in hand included.
weapon_t weaponData[] = { 
	{ 1,"Kung Fu","kung_fu",2 }, // id 0 like in WeaponInfo , DeathMsg 
	{ 0,"Glock-18","glock-18",1 },
	{ 0,"Unk1","Unk1",1 }, // the Beretta 92F in TS 3.0
	{ 0,"Mini-Uzi","mini-uzi",1 }, 
	{ 0,"BENELLI-M3","benelli_m3",1 }, 
	{ 0,"M4A1","m4a1",1 },
	{ 0,"MP5SD","mp5sd",1 },
	{ 0,"MP5K","mp5k",1 },
	{ 0,"Akimbo Berettas","akimbo_berettas",1 },
	{ 0,"SOCOM-MK23","socom-mk23",1 },
	{ 0,"Akimbo MK23","akimbo_mk23",1 },
	{ 0,"USAS-12","usas-12",1 },
	{ 0,"Desert Eagle","desert_eagle",1 },
	{ 0,"AK47","ak47",1 },
	{ 0,"Five-seveN","five-seven",1 },
	{ 0,"STEYR-AUG","steyr-aug",1 },
	{ 0,"Akimbo Mini-Uzi","akimbo_mini-uzi",1 },
	{ 0,"STEYR-TMP","steyr-tmp",1 },
	{ 0,"Barrett M82A1","barrett_m82a1",1 },
	{ 0,"MP7-PDW","mp7-pdw",1 }, 
	{ 0,"SPAS-12","spas-12",1 },
	{ 0,"Golden Colts","golden_colts",1 },
	{ 0,"Glock-20C","glock-20c",1 },
	{ 0,"UMP", "ump",1 }, 
	{ 0,"M61 Grenade","m61_grenade",1 },
	{ 1,"Combat Knife","combat_knife",1 },
	{ 0,"MOSSBERG 500","mossberg_500",1 },
	{ 0,"M16A4","m16a4",1 },
	{ 0,"Ruger-MK1","ruger-mk1",1 },
	{ 0,"C4","c4",1 }, // the Briefcase (CTF flag) in TS 3.0
	{ 0,"Akimbo Five-seveN","akimbo_five-seven",1 },
	{ 0,"Raging Bull","raging_bull",1 },
	{ 0,"M60E3","m60e3",1 }, 
	{ 0,"Sawed-off","sawed-off",1 }, // 33 
	{ 1,"Katana", "katana",1 }, 
	{ 1,"Seal Knife","seal_knife",1 }, // 35 
	{ 0,"Contender G2","contender_g2",1 }, // 36 
	{ 0,"Akimbo Skorpions","akimbo_skorpions",1 }, // 37 
	{ 1,"Throwing Knife","throwing_knife",2 }, // 38, not a game id 
	{ 0,"PPSh-41","ppsh-41",1 }, // 39, H9's reTS weapon: TSWEAPON_PPSH41
	{ 0,"Laser Rifle","laser_rifle",1 }, // 40, H9's reTS weapon: TSWEAPON_LASERRIFLE
	{ 0,"Mech Rocket","mech_rocket",1 }, // 41, H9's reTS weapon: TSWEAPON_MECHROCKET
	{ 0,"Red Laser MG42","red_laser_mg42",1 }, // 42, H9's reTS weapon: TSWEAPON_MG42
	{ 0,"Smart Pistol","smart_pistol",1 }, // 43, H9's reTS weapon: TSWEAPON_SMARTPISTOL
	{ 0,"Smart SMG","smart_smg",1 }, // 44, H9's reTS weapon: TSWEAPON_SMARTSMG
	{ 0,"Mining Laser","mining_laser",1 }, // 45, H9's reTS tool: TSWEAPON_MININGLASER
	{ 1,"Flashlight","flashlight",1 }, // 46, H9's reTS held flashlight (its smack is a melee hit): TSWEAPON_FLASHLIGHT
	{ 1,"Sapper's Torch","sappers_torch",1 }, // 47, H9's reTS Strategy build tool (its whack is a melee hit): TSWEAPON_SAPPERSTORCH
	{ 1,"Construction Kit","construction_kit",1 }, // 48, H9's reTS Strategy build menu, no hit: TSWEAPON_BUILDKIT
	{ 1,"Medpack","medpack",1 }, // 49, H9's reTS Strategy Medic tool, no hit (its heals are st_medic's): TSWEAPON_MEDPACK
	{ 1,"Sentry Kit","sentry_kit",1 }, // 50, H9's reTS Strategy turret in the hands, no hit (it is placed): TSWEAPON_SENTRYKIT
	{ 1,"Satchel","satchel",1 }, // 51, H9's reTS Strategy satchel in the hand, no hit (the charge is an entity of its own): TSWEAPON_SATCHEL
	{ 1,"Entity Mover","entity_mover",1 }, // 52, H9's reTS: EntMod's phaser in the hand, no hit: TSWEAPON_ENTMOVER
	{ 1,"Teleporter","teleporter",1 }, // 53, H9's reTS: Strategy's teleporter kit, no hit: TSWEAPON_TELEPORTER
	{ 0,"HR-7 Halcyon","halcyon",1 }, // 54, H9's reTS: Strategy's MSR assault rifle: TSWEAPON_HALCYON
	{ 0,"KV-7 Ripsaw","ripsaw",1 }, // 55
	{ 0,"HR-3 Kestrel","kestrel",1 }, // 56
	{ 0,"KV-3 Jackal","jackal",1 }, // 57
	{ 0,"HR-9 Monsoon","monsoon",1 }, // 58
	{ 0,"KV-12 Mauler","mauler",1 }, // 59
	{ 0,"HR-11 Meridian","meridian",1 }, // 60
	{ 0,"KV-50 Vulture","vulture",1 }, // 61
	{ 0,"S-9 Warden","warden",1 }, // 62
	{ 0,"S-12 Breaker","breaker",1 }, // 63
	{ 1,"Kung Fu","kung_fu",2 }, // TSWEAPON_KUNGFU_STATS: kung fu's own stats, slot 0 holds every weapon's 
};

bool ignoreBots (edict_t *pEnt, edict_t *pOther){
	if ( !rankBots && ( pEnt->v.flags & FL_FAKECLIENT || ( pOther && pOther->v.flags & FL_FAKECLIENT ) ) )
		return true;
	return false;
}

bool isModuleActive(){
	if ( !(int)CVAR_GET_FLOAT("tsstats_pause") )
		return true;
	return false;
}
