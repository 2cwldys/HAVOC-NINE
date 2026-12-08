// msscript: the server-side effects (host/effects.cpp) and what the client scripts run on the server
// (host/clientscripts.cpp) share: the effect entities (sprites, models, beams) under one budget, the temp entity
// budget, the players' screen fades.
#pragma once

enum fxkind_e
{
	FXK_SPRITE, // cleffect tempent sprite
	FXK_MODEL,	// cleffect tempent model
	FXK_BEAM,	// effect beam (one that the clients draw as an entity: a lasting or updatable beam)
};

// An effect entity: an edict of the interpreter's own, kept, moved and removed in effects.cpp
struct fxent_t
{
	bool Used;
	bool Busy;			// its setup event runs: never the one removed to make room
	int Kind;			// fxkind_e
	bool Ghost;			// made by a client script's game_prerender (a projectile's ghost trail)
	const void *Owner;	// the script that made it (only compared, never read)
	EHANDLE Ent;
	CBaseEntity *pBeam; // a beam's object in the interpreter's table (its id for "effect beam update"), else NULL
	float Made;
	float DieTime;		// 0: lives until removed
	float Gravity;		// a part of sv_gravity, applied here
	int Frames;			// a sprite's frames, looped at its framerate
	int DieWith;		// "death_delay die_with_ent <index>": goes with that entity (0: none)
	float FadeStart, FadeTime, FadeFrom; // "fadeout": renderamt from FadeFrom to 0
};

// A new effect entity for Owner, room made by the budget (oldest first); NULL if refused
fxent_t *MSFx_Spawn(const void *Owner, int Kind, bool Ghost, const char *Model, const Vector &Origin);
void MSFx_Remove(fxent_t &Fx);
int MSFx_InUse();
// A precached model's or sprite's number, 0 if the engine does not have it (said once)
int MSFx_ModelIndex(const char *pszName);
// A temp entity message may go out (the budget per second); counted by its TE_ type
bool MSFx_TEAllowed(int TEType);
// A screen tint for one player, from a client script's game.cleffect.screenfade.* (Classic's client view.cpp)
void MSFx_Tint(int PlayerIndex, const Vector &Color, float Alpha, float Duration, float AlphaLimit);
// Every frame (from MSHost_ClientScriptsThink), and at the map's end
void MSFx_Think();
void MSFx_MapEnd();
// The messages' numbers, from the host: ScreenShake, ScreenFade, TSFade (TS's own fade, the one its client draws)
void MSFx_SetMessages(int Shake, int Fade, int TSFade);
// What the effects did, for msscript_status and the harness
void MSFx_Status();
// The throttled rate of client scripts' game_prerender and of the effects' slower upkeep (beams' bounds)
#define FX_RENDER_INTERVAL 0.1f
