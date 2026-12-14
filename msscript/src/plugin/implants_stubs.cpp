// msscript: weak stand-ins for the implant effects (implants_fx.h), so the plugin links before the effects' own files exist.
// Each is __attribute__((weak)): when another file defines the same function (sandevistan.cpp, implants_basic.cpp), lld-link
// takes that one and drops this, so this file needs no edit when an effect arrives (checked with lld-link 2026-12-13: a weak and
// a strong definition link to the strong one, a weak one alone links to itself). Visual Studio's link.exe, build.mjs's fallback
// when LLVM has no lld-link.exe, may not drop them: then delete the stand-in here that a real effect replaces.
#include "inc_weapondefs.h"
#include "Global.h"
#include "../character/inventory.h"
#include "implants_fx.h"

__attribute__((weak)) bool MSSandevistan_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why)
{
	Why = "This implant is not working yet.";
	return false;
}
__attribute__((weak)) bool MSScanner_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why)
{
	Why = "This implant is not working yet.";
	return false;
}
__attribute__((weak)) void MSImplant_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event) {}
__attribute__((weak)) float MSImplant_PassiveSpeed(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll) { return 1.0f; }
