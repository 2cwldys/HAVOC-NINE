// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// TSFUN Functions
//

#if defined _tsxfun_included
	#endinput
#endif
#define _tsxfun_included

#include <tsx>
#include <tsconst>

/************* Shared Natives Start ********************************/

/* Forward types */
enum {
  XMF_DAMAGE = 0,
  XMF_DEATH,
};

#pragma reqlib tsfun
#if !defined AMXMODX_NOAUTOLOAD
	#pragma loadlib tsfun
#endif

/************* Shared Natives End ********************************/

/* Function is called just before a kung foo attack is done,
 * damage and time length may be altered with natives.
 * Return PLUGIN_HANDLED to stop attack.
 * UNAVAILABLE IN 1.70
 */
forward Melee_Attack(id,Float:time,Float:damage,UNAVAILABLE);


// Returns when someone stunts, after they do it.
//UNAVAILABLE IN 1.70
forward client_stunt(id,stunttype,UNAVAILABLE);

/* Function is called when powerups are ran,
 * Returns value of powerup. Use TSPWUP_*'s
 * to find exactly which one it is. 
 * UNAVAILABLE IN 1.70
 */
forward client_powerup(id,powerup,UNAVAILABLE);

/* weapon logname to weapon name convertion */
native ts_wpnlogtoname(const logname[],name[],len);

/* weapon logname to weapon index convertion */
native ts_wpnlogtoid(const logname[]);

//UNAVAILABLE IN 1.70
//native Float:ts_getusertime( index );		//!
//native ts_setusertime( index, Float:time );	//!

native ts_getusercash( index );
native ts_setusercash( index, money );

/* Gets or sets a player's free slots. His move speed follows them, as it does when the game
 * changes them. */
native ts_getuserslots( index );
native ts_setuserslots( index, slots );

native ts_getuserstate( index );
native ts_getuserwpn( index,&clip=0,&ammo=0,&mode=0,&extra=0 );

/* Gets or sets a player's ammo for a weapon, by The Specialists 3.0 weapon id (36 is the
 * Contender there; kung fu has no ammo): for a gun, the spare rounds of its caliber, which every
 * gun of that caliber reloads from, up to the most the game lets a player carry (set by the
 * ammocount cvar); for the grenade and the knives, how many the player carries (at least 1, only
 * if he has the weapon, and each one takes free slots, which set his move speed).
 * The player's HUD follows as it does for the game's own changes.
 * ts_setuserammo returns 1 if it set the amount, 0 otherwise (the player has no gun or not that
 * grenade or knife, not enough free slots, a weapon without ammo). */
native ts_getuserammo( index,weapon );
native ts_setuserammo( index,weapon,ammo );

native ts_getuserspace( index );

native ts_getuserkillflags(killer);
native ts_getkillingstreak( index );
native ts_getuserlastfrag( index );

native ts_giveweapon( index,weapon,clips,extra );

/* One weapon exactly as it is: its rounds, fire mode, attachments and spare rounds. All three answer 0 with a game library other than
 * H9's reTS (interface 9). */
enum
{
	TSWS_CLIP = 0,	// rounds in it (of a pair, both together; of a grenade or a knife, how many)
	TSWS_LEFT,	// a pair's left and right clip
	TSWS_RIGHT,
	TSWS_MODE,	// the fire mode
	TSWS_ATTACH,	// what is mounted (TSA_*)
	TSWS_ACTIVE,	// what of it is switched on
	TSWS_BARRELS,	// a pair's barrels in use
	TSWS_RESERVE,	// spare rounds of its caliber
	TSWS_SIZE
}

#define TSPUT_ASWAS	1	// without the weight and duplicate rules, for a loadout handed back whole
#define TSPUT_HOLD	2	// and into the hands

/* 1 and the state of a weapon the player carries, or 0. */
native ts_weaponstate( index,weapon,info[TSWS_SIZE] );

/* Takes the weapon from the player, with none on the ground; a pair goes whole. Its spare rounds go with it when no other weapon the player
 * carries fires them. The weapon taken (the pair's number for a pair), or 0. */
native ts_takeweapon( index,weapon,info[TSWS_SIZE] );

/* Gives the player the weapon in that state. 0 and nothing changed when the player has it already, has no room, or it is not on this server. */
native ts_putweapon( index,weapon,const info[TSWS_SIZE],flags = 0 );

native ts_getuserpwup( index );

stock ts_has_slowmo(id) {
	return (ts_getuserpwup(id) &TSPWUP_SLOWMO);
}

stock ts_has_infammo(id) {
	return (ts_getuserpwup(id) &TSPWUP_INFAMMO);
}

stock ts_has_slowpause(id) {
	return (ts_getuserpwup(id) &TSPWUP_SLOWPAUSE);
}

stock ts_has_dfirerate(id) {
	return (ts_getuserpwup(id) &TSPWUP_DFIRERATE);
}

stock ts_has_grenade(id) {
	return (ts_getuserpwup(id) &TSPWUP_GRENADE);
}

stock ts_has_health(id) {
	return (ts_getuserpwup(id) &TSPWUP_HEALTH);
}

stock ts_has_armor(id) {
	return (ts_getuserpwup(id) &TSPWUP_ARMOR);
}

/* Function will create pwup entity at origin and return its index (pwupent) */
native ts_createpwup( pwup, const Float:origin[3] = {0.0, 0.0, 0.0} );

native ts_givepwup( index,pwupent );

native ts_setpddata( knifeoffset );

// Alters a fu attack. Use with fu forward
// UNAVAILABLE IN 1.70
// native ts_set_fuattack(id,Float:time,Float:damage);	//!

// Changes board message
native ts_set_message(id,message);

// Gets the message board message
native ts_get_message(id);

stock ts_is_normal(id)
{
	new msg = ts_get_message(id);
	if( (msg > 11) || (msg > 6 && msg < 10) ) return 1;
	return 0;
}

stock ts_is_waiting(id) {
	return (ts_get_message(id) == TSMSG_WAITING);
}

stock ts_is_dead(id) {
	return (ts_get_message(id) == TSMSG_DEAD);
}

stock ts_is_killer(id) {
	return (ts_get_message(id) == TSMSG_KILLER);
}

stock ts_is_demolition(id) {
	return (ts_get_message(id) == TSMSG_DEMOLITION);
}

stock ts_is_specialist(id) {
	return (ts_get_message(id) == TSMSG_SPECIALIST);
}

stock ts_is_unstoppable(id) {
	return (ts_get_message(id) == TSMSG_UNSTOPPABLE);
}

stock ts_is_theone(id) {
	return (ts_get_message(id) == TSMSG_THEONE);
}

// Return one on true, 0 on false
native ts_has_superjump(id);
native ts_has_fupowerup(id);

// Returns the game time (a Float) the slow motion the player runs ends at: his ts_set_speed, or
// his slow motion or slow pause powerup. 0 if he runs none.
native ts_is_in_slowmo(id);

// Get and set consecutive frags
//UNAVAILABLE IN 1.70
//native ts_get_cons_frags(id);
//native ts_set_cons_frags(id,num);

// Set to see cool bullet trails. Only id will see them. This is the game's bullet time flag,
// which its slow pause powerup sets and clears.
native ts_set_bullettrail(id,yesorno);

// Runs slow motion or slow pause for time seconds, as if the player had picked up the powerup
// and used it. Use ts_set_speed for more options.
native ts_set_fakeslowmo(id,Float:time);
native ts_set_fakeslowpause(id,Float:time);

/* Sets speed artificially. 1.0 is default, Go into fractions and decimals for slower
* and put in higher numbers for higher speeds. Aura is how far (in units) players around you are
* effected, Time is the time until it wears off. 0.0 for speed will freeze people (so does
* anything below 0.1). Negatives are an error. As with the game's own slow motion, grenades in the
* aura are slowed too, and so are thrown knives and dropped guns while they move. */

native ts_set_speed(id,Float:speed,Float:auradist,Float:time);

/* Sets physics speed artificially. Things like sparks and sounds will be effected: this is the
* slow motion amount the game sends the player's client, which plays them at that rate. His own
* movement keeps its speed. The game sets it again when slow motion reaches or leaves him. */
native ts_set_physics_speed(id,Float:speed);

// Returns 0 if no powerup is running. Returns the powerup type otherwise.
native ts_is_running_powerup(id);

// Highly experimental command which overrides powerup types.
// Use if a powerup is already running, or if a powerup is not running.
// Safe to use in powerup forward.
native ts_force_run_powerup(id,PWUP_TYPE);
