/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/

#pragma once

extern void GameDLLInit( void );
void GameDLLShutdown();


extern cvar_t	displaysoundlist;

// multiplayer server rules
extern cvar_t fragsleft;
extern cvar_t timeleft;
extern cvar_t teamplay;
extern cvar_t fraglimit;
extern cvar_t timelimit;
extern cvar_t friendlyfire;
extern cvar_t falldamage;
extern cvar_t weaponstay;
extern cvar_t forcerespawn;
extern cvar_t aimcrosshair;
extern cvar_t decalfrequency;
extern cvar_t teamlist;
extern cvar_t teammodels;
extern cvar_t teammodels_force;
extern cvar_t teamchange_spectate;
extern cvar_t flashlight; // mp_flashlight: the hand light of impulse 100 (game.cpp)
extern cvar_t h9_customweapons;
extern cvar_t h9_realfall, h9_realfall_safe, h9_realfall_lethal, h9_realfall_curve; // fall damage by the height fallen (game.cpp)
extern cvar_t h9_story_jumpkick;
bool H9_StoryMap(); // multiplay_gamerules.cpp: a roleplay or adventure map
bool H9_CustomWeaponsOn(); // game.cpp: h9_customweapons is not 0 (the weapons H9 adds to TS are in play)
extern cvar_t h9_mechrocket_damage, h9_mechrocket_radius, h9_mechrocket_speed, h9_mechrocket_rate, h9_mechrocket_clip,
	h9_mechrocket_salvo, h9_mechrocket_stagger, h9_mechrocket_spread, h9_mechrocket_reload,
	h9_mechrocket_nodrop, h9_mechrocket_selfdamage, h9_mechrocket_push, h9_mechrocket_lift,
	h9_mechrocket_side; // the Mech rocket launcher (ts_mechrocket.cpp)
extern cvar_t h9_corpse_dm; // how long a body lies on a ts_ map (player.cpp)
extern cvar_t h9_corpse; // how long a body lies on every other map (ts_deadcorpse.cpp)
extern cvar_t h9_pvp_plain; // a player's or a bot's blow on a player is TS's own (player.cpp)
extern cvar_t teamoverride;
extern cvar_t defaultteam;
extern cvar_t allowmonsters;
extern cvar_t mp_chattime;
extern cvar_t st_slowmotion; // Strategy maps: 0 no slow motion

// The Specialists
extern cvar_t initial_cash, cashforwin, cashforlose, roundtime, respawntime, damagemult, slowmatch,
	nopowerup, botlearn, realbullet, dmcashbased, cv_ammocount, bottalk, weaponstay_time, mp_theonemode,
	mp_theone, mp_theothers, lastmanstanding, spectacularness, respawnnumber, customweapons, banfortk,
	dmgreport, botarmor;



// Engine Cvars
inline cvar_t* g_psv_gravity;
inline cvar_t* g_psv_aim;
inline cvar_t* g_psv_allow_autoaim;
inline cvar_t* g_footsteps;
inline cvar_t* g_psv_cheats;
// sv_cheats as it was when the map started (CWorld::Spawn @0xe448f, the stock SDK's latch): every cheat
// gate in the original reads this, not the live cvar, so a changed sv_cheats counts from the next map.
inline float g_flWeaponCheat;
