/***
*  ts_bullets.h — the client bullet simulation (client.dll's manager object at 0x100eb678).
*
*  When the server's realbullet setting is on or this client is in slow motion, client.dll's fire
*  core does not trace a round at once: it queues it here, and the round flies at its caliber's
*  speed, lays its impacts where it lands, pierces as the server's bullets do, and is drawn as a
*  pellet sprite while in slow motion (with its trail when cl_wavedetail is above 0).
***/
#pragma once

#include "pm_defs.h"

struct s_weapon_info;

// The fire core's realbullet test (FUN_100450c0, 0x10045193): SrvSett id 0 is not 0, or the
// local slow-motion scale is under 0.99.
bool TSBullets_RealBullet();

// FUN_10035c20: queue a round fired by entity `owner` from `src` along `dir`. Full (256): dropped.
// A plasma round (an energy caliber: TS_CALIBER_PLASMA or TS_CALIBER_REDCELL) is drawn from `visualStart` (the muzzle)
// when one is given, while it is simulated from `src`.
// H9: `target` (an entity index, 0 none) is the Smart Link lock a smart gun's round homes on (dlls/h9_smartlink_calc.h).
void TSBullets_Fire(int owner, const float* src, const float* dir, float damage, int caliber, int mode,
	const float* visualStart = nullptr, int target = 0);

// FUN_10034e60: step and draw every queued round. Called last in HUD_DrawTransparentTriangles.
void TSBullets_Update();

// FUN_10034eb0 / FUN_10034f60: drop every round.
void TSBullets_Reset();

// ev_ts.cpp: the impact, sound and decal of a trace that hit (client.dll FUN_10044bf0 +
// FUN_10001180). The caller has the PM states pushed.
// `caliber` is the caliber of the round that hit: a plasma bolt leaves a scorch and a glow of its colour, not a bullet hole.
void EV_TSBulletHit(int idx, const float* src, const float* end, pmtrace_t& tr, int mode, int caliber = 0);

// The plasma of the energy weapons (ts_bullets.cpp), in a style for each: 0 the laser rifle's green, 1 the MG42's red.
// A shot from `from` to where it lands, `to`: a bolt that runs along it and a trail that fades; a faint light where it
// was fired from; a flash and light where it landed. The style comes with the shot's caliber (TSPlasma_StyleOf).
int TSPlasma_StyleOf(int caliber);           // 0 for plasma cells, 1 for red energy and mining cells, -1 for any other caliber
const char* TSPlasma_MuzzleSprite(int style); // the muzzle flash sprite
const char* TSPlasma_HitSound(int style);     // the landing sound, a format with %d for 1 to 3
void TSPlasma_Bolt(const float* from, const float* to, int style);
void TSPlasma_MuzzleLight(int shooter, const float* pos, int style);
void TSPlasma_Impact(const float* pos, int style);

// H9: the smart guns' bent shots (dlls/h9_smartlink.cpp; the rule in dlls/h9_smartlink_calc.h).
void TSSmart_Init();                                                // CHud::Init: hooks the message TSSmart
void TSSmart_Curve(const float* start, const float* dir, const float* hit); // the curved tracer of a bent shot, seen by everyone
void TSSmart_NoteOwnBend(); // the local player's fire core bent a shot of his own: the server's TSSmart for it is not drawn again
// a lock's middle and box (relative) as this client has it; false when it is not in view this frame, has no model or is a player
bool TSSmart_TargetMiddle(int entindex, float* middle, float* mins, float* maxs);
