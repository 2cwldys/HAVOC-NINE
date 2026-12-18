/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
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
#include "../hud.h"
#include "../cl_util.h"
#include "event_api.h"
#include "pmtrace.h"

/*
======================
Game_HookEvents

Associate script file name with callback functions. Note that the format is
 always the same.  Of course, a clever mod team could actually embed parameters, behavior
 into the actual .sc files and create a .sc file parser and hook their functionality through
 that.. i.e., a scripting system.

That was what we were going to do, but we ran out of time...oh well.
======================
*/
void EV_TSFire(struct event_args_s* args); // The Specialists predicted fire (ev_ts.cpp)
void EV_TSDraw(struct event_args_s* args); // The Specialists deploy: seed the param cache (ts_weapon_predict.cpp)
void EV_TSKnife(struct event_args_s* args); // The Specialists knife slash presentation (ev_ts.cpp)
void EV_TSKatana(struct event_args_s* args); // The Specialists katana swing presentation (ev_ts.cpp)
void EV_TSColdCock(struct event_args_s* args); // The Specialists coldcock bash presentation (ev_ts.cpp)
void EV_TSCloseCombat(struct event_args_s* args); // The Specialists kung-fu punch/kick/block presentation (ev_ts.cpp)
void EV_TSEmpty(struct event_args_s* args);      // TS dry-fire click (ev_ts.cpp)
void EV_TSReload(struct event_args_s* args);     // TS reload presentation: anim/shuck/brass (ev_ts.cpp)
void EV_TSPump(struct event_args_s* args);       // TS pump rack: anim/shell/rack sound (ev_ts.cpp)
void EV_TSGrenadeEv(struct event_args_s* args);  // TS grenade pin/throw for in-eye spectators (ev_ts.cpp)
void EV_TSFireLinked(struct event_args_s* args); // TS akimbo both-barrels fire (ev_ts.cpp)
void EV_H9Shove(struct event_args_s* args);      // H9: someone shoved (the plugin h9_shovemod): his push of both hands (h9_ctxanim.cpp)
void EV_H9StWork(struct event_args_s* args);     // H9: a stroke of Strategy's torch or a press of its kit (ev_ts.cpp)

void Game_HookEvents()
{
	gEngfuncs.pfnHookEvent("events/fire.sc", EV_TSFire); // TS: weapon_tsgun StandardFire
	gEngfuncs.pfnHookEvent("events/draw.sc", EV_TSDraw); // TS: weapon_tsgun Deploy (param-cache seed)
	gEngfuncs.pfnHookEvent("events/knife.sc", EV_TSKnife); // TS: knife slash (whoosh/impact/vm anim)
	gEngfuncs.pfnHookEvent("events/katana.sc", EV_TSKatana); // TS: katana swing (whoosh/impact/vm anim)
	gEngfuncs.pfnHookEvent("events/coldcock.sc", EV_TSColdCock); // TS: coldcock bash (vm anim/whoosh/puff)
	gEngfuncs.pfnHookEvent("events/closecombat.sc", EV_TSCloseCombat); // TS: kung-fu punch/kick/block
	gEngfuncs.pfnHookEvent("events/empty.sc", EV_TSEmpty); // TS: the universal dry click
	gEngfuncs.pfnHookEvent("events/reload.sc", EV_TSReload); // TS: reload anim/shuck/brass (fparam1 = phase)
	gEngfuncs.pfnHookEvent("events/pump.sc", EV_TSPump); // TS: the pump rack half
	gEngfuncs.pfnHookEvent("events/grenade.sc", EV_TSGrenadeEv); // TS: pin/throw for in-eye spectators
	gEngfuncs.pfnHookEvent("events/firelinked.sc", EV_TSFireLinked); // TS: akimbo both-barrels
	gEngfuncs.pfnHookEvent("events/h9_shove.sc", EV_H9Shove); // H9: h9_shovemod's shove, the shover's push (cl_h9_shovepose)
	gEngfuncs.pfnHookEvent("events/h9_stwork.sc", EV_H9StWork); // H9: Strategy's tools: the torch's flame and sparks, the kit's chirp
	// The stock-HL weapon event hooks (glock/shotgun/mp5/python/gauss/crowbar/crossbow/rpg/egon/
	// hornet/tripmine/snark) are DELETED — the original TS client hooks only its own 11 events
	// (registration parity; the stock weapons aren't playable in TS). train.sc/vehicle.sc are
	// engine-func pitch adjust, also absent from the original's hook set.
}
