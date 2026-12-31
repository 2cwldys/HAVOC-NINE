// msscript: gunfire that monsters hear. Classic's players are heard when they attack: a blow puts a "combat" sound where it
// lands (giattack.cpp's DoDamage, 128 units and 90 more for each point of damage), which a monster hears within the
// sound's volume times its hearingsensitivity, and its script answers in game_heardsound (CMSMonster::ListenForSound).
// TS's guns put no such sound anywhere: the host tells MSHear_FireEvent of each of TS's fire events (the plugin hooks the
// engine's PlaybackEvent: src/plugin/gunfire.cpp), and a shot is heard twice, as Classic's blows are: at the shooter, as
// loud as a gun (a silenced one less), and where its bullet lands, so that a monster near the impact hears it too.
// Both last a second, as long as a monster's ear waits between two listens (ListenForSound), so no shot goes unheard.
#include "MSDLLHeaders.h"
#include "Script.h"
#include "msworld.h"
#include "soundent.h"
#include "logfile.h"

void *MSHost_Private(edict_t *pent);

#define MSHEAR_GUNSHOT 1024	 // at the shooter: Classic's loudest blows' reach (128 + 90 a point of damage, at about 10 damage)
#define MSHEAR_SILENCED 256	 // a silenced gun
#define MSHEAR_IMPACT 384	 // where the bullet lands: a blow of 3 points of damage
#define MSHEAR_DURATION 1.0f // seconds; a monster listens once a second

// TS's fire events: events/fire.sc (a gun's shot; its iparam2 is the gun's attachments, bit 0 the silencer) and
// events/firelinked.sc (akimbo guns, both barrels), by the index the engine gave them at the map's precache
static unsigned short s_Fire, s_FireLinked;
void MSHear_EventPrecached(const char *pszName, unsigned short Index)
{
	if (!pszName)
		return;
	if (!stricmp(pszName, "events/fire.sc"))
		s_Fire = Index;
	else if (!stricmp(pszName, "events/firelinked.sc"))
		s_FireLinked = Index;
	else
		return;
	ALERT(at_console, "msscript: gunfire heard through %s (event %d)\n", pszName, (int)Index);
}

void (*g_pfnMSShot)(CBaseEntity *pShooter, const Vector &Src, const Vector &End); // plugin/heavies.cpp: rounds that pass a monster which dodges them

// A shot by a player (or anything with a view): heard at the shooter, and where the bullet lands
void MSHear_Gunshot(CBaseEntity *pShooter, bool Silenced)
{
	if (!pShooter || !pShooter->pev)
		return;
	entvars_t *pev = pShooter->pev;
	Vector Src = pev->origin + pev->view_ofs;
	UTIL_MakeVectors(pev->v_angle + pev->punchangle);
	TraceResult tr;
	UTIL_TraceLine(Src, Src + gpGlobals->v_forward * 8192, dont_ignore_monsters, pShooter->edict(), &tr);
	if (g_pfnMSShot)
		g_pfnMSShot(pShooter, Src, tr.vecEndPos);
	int Loud = Silenced ? MSHEAR_SILENCED : MSHEAR_GUNSHOT;
	CSoundEnt::InsertSound(pShooter, "combat", pev->origin, Loud, MSHEAR_DURATION, 0);
	CSoundEnt::InsertSound(pShooter, "combat", tr.vecEndPos, MSHEAR_IMPACT, MSHEAR_DURATION, 0);
	ALERT(at_console, "msscript: %s fires%s: heard %d units around, the bullet lands at (%.0f %.0f %.0f), %.0f units off\n", pShooter->DisplayName(),
		  Silenced ? " silenced" : "", Loud, tr.vecEndPos.x, tr.vecEndPos.y, tr.vecEndPos.z, (tr.vecEndPos - Src).Length());
}

// One of the engine's client events, as the game plays it (PlaybackEvent): a player's shot is heard
void MSHear_FireEvent(edict_t *pInvoker, unsigned short EventIndex, int iparam2)
{
	if (!EventIndex || (EventIndex != s_Fire && EventIndex != s_FireLinked) || !pInvoker)
		return;
	int idx = ENTINDEX(pInvoker);
	if (idx < 1 || idx > gpGlobals->maxClients)
		return;
	CBaseEntity *pShooter = (CBaseEntity *)MSHost_Private(pInvoker);
	if (pShooter && pShooter->IsPlayer() && pShooter->IsAlive())
		MSHear_Gunshot(pShooter, EventIndex == s_Fire && (iparam2 & 1));
}
