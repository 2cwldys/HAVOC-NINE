// msscript: what implants.cpp (the implant core) calls in the effects' own files, and what it offers them (design/implants.md,
// section 8). IM1's header: an effect's file defines the functions of the first part; implants_stubs.cpp has a weak stand-in
// for each, which the linker drops as soon as a file defines the real one (lld-link), so no file has to be edited when an
// effect arrives.
#pragma once

class CBasePlayer;
struct msitemkind_t;

//
// The effects (their own files define these)
//
// An active's use, by its IMPLANT_EFFECT, after the core has checked everything it keeps (alive, the map, capacity, the overload's
// lock, the cooldown). True: it started; the core then adds the load (implants.h MSImplant_Load) and starts the cooldown and the
// meter's running time (MSImplant_Duration). False: refused, with the sentence for the event log in Why (nothing is spent)
bool MSSandevistan_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why); // "sandevistan": sandevistan.cpp (IM3)
bool MSScanner_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why);	   // "scanner": implants_basic.cpp (IM5)

// A passive installed implant (IMPLANT_ACTIVE 0), whatever its IMPLANT_EFFECT ("plating"...): Event says what happened
enum
{
	MSIMP_PASSIVE_ON,	// it is in place for this player now: installed, or found installed (a character loaded, a map started)
	MSIMP_PASSIVE_OFF,	// it is no longer: removed, the character left, the player left, the map ends
	MSIMP_PASSIVE_TICK, // four times a second while it is in place (alive or not: the effect looks)
};
void MSImplant_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event); // implants_basic.cpp (IM5)
// The nervous system's triggers, called by MSImplant_Passive for IMPLANT_EFFECT kerenzikov and reflextuner (sandevistan.cpp, IN3)
bool MSKerenzikov_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event);
// A passive's part of the move speed (the plating's "a little slower"): multiplied into it with every other installed
// passive's. 1: none
float MSImplant_PassiveSpeed(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll); // implants_basic.cpp (IM5)
// The arms slot's Smart Link (IMPLANT_EFFECT smartlink, smartlink.cpp, SW3): true when the passive is it. MSImplant_Passive asks it first
bool MSSmartLink_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event);

//
// What implants.cpp offers
//
// MSImp FX (op 3) to the user alone, a client that reads MSImp only (_msimp 1): Effect MSIMP_FX_*, On 1 or 0, Rate the percent the
// others run at, Seconds how long it lasts
enum
{
	MSIMP_FX_SANDEVISTAN = 1,
	MSIMP_FX_KERENZIKOV = 2, // Kerenzikov and the reflex tuner: the same look, amber
};
void MSImplant_SendFx(CBasePlayer *pPlayer, int Effect, bool On, int Rate, float Seconds);
// An active's running effect ended before its time (cancelled, its user died): its meter stops showing it running
void MSImplant_EffectEnded(CBasePlayer *pPlayer, const char *pszEffect);
// A passive's trigger adds neural load (true: it overloaded) and waits while the actives are locked (implants.cpp)
bool MSImplant_AddLoad(CBasePlayer *pPlayer, float Amount);
bool MSImplant_Locked(CBasePlayer *pPlayer);
// The installed implant of a slot (implants.h MSIMP_SLOT_*): its cell, -1 for none
int MSImplant_Installed(CBasePlayer *pPlayer, int Slot);
// Whether the player is stunned by an overload now (an effect may stop on it)
bool MSImplant_Stunned(CBasePlayer *pPlayer);
