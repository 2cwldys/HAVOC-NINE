// msscript: the methods of the stand-ins in compat/msworld.h: a TS player as the scripts see one, and what is left
// of Classic's CBaseEntity. Monsters are Classic's own (src/monsters/).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "studio.h"
#include "Script.h"
#include "Races.h"
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp

Vector g_vecAttackDir;

// What Classic's CBaseEntity does in cbase.cpp and subs.cpp beyond entity_classic.cpp: decals, saving.
int CBaseEntity::DamageDecal(int bitsDamageType) { return -1; }
void CBaseEntity::UpdateOnRemove(void) {}
int CBaseEntity::Save(CSave &save) { return 0; }
int CBaseEntity::Restore(CRestore &restore) { return 0; }

//
// CBasePlayer: a TS player, as the scripts see one
//
CBasePlayer::CBasePlayer()
{
	memset(&pbs, 0, sizeof(pbs));
	m_StatusFlags = 0;
	m_CharacterNum = 0;
	m_Gender = GENDER_MALE;
	m_cEnterMap[0] = m_NextMap[0] = m_OldTransition[0] = m_NextTransition[0] = 0;
	m_SpawnTransition = NULL;
	m_szAnimTorso[0] = m_szAnimLegs[0] = 0;
	m_pAnimHandler = NULL;
	m_ChosenArrow = NULL;
	m_GearLinked = m_GearFresh = false;
	m_GoldShared = 0;
	memset(&m_ScoreInfoCache, 0, sizeof(m_ScoreInfoCache));
	m_TimeTillSuicide = m_fNextSuicideTime = m_GaitFramerateGauge = 0;
}
int CBasePlayer::TakeDamage(entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	return MSHost_PlayerTakeDamage(edict(), pevInflictor, pevAttacker, flDamage, bitsDamageType);
}
// A blow at a player is over, landed or not (the plugin's knockaway.cpp sets it)
void (*g_pfnMSPlayerStruck)(CBasePlayer *pPlayer, CBaseEntity *pAttacker, damage_t &Damage) = NULL;
void CBasePlayer::Attacked(CBaseEntity *pAttacker, damage_t &Damage)
{
	if (g_pfnMSPlayerStruck)
		g_pfnMSPlayerStruck(this, pAttacker, Damage);
}
msstring CBasePlayer::AuthID()
{
	const char *pszID = GETPLAYERAUTHID(edict());
	return pszID ? pszID : "";
}

// Classic's HUD messages go to its own HUD; a TS player reads them in H9's event log when the game draws it (the plugin's
// eventlog.cpp sets g_pfnMSEventLine, which answers false for a game that does not), else as chat (events) or on the screen
// (HUD boxes). The kind is Classic's hudevent_e, which the log colours by
bool (*g_pfnMSEventLine)(edict_t *pEdict, int Kind, const char *pszText) = NULL;

// A damage type as the player reads it in the damage lines ("pierce damage", "shock damage"): Classic's elements by the start of
// the type's name (as Classic's DoDamage matches them, "fire_effect" is fire), three of them in the setting's words; "" for a type
// with no word (generic, or one Classic never named). The scripts and the code keep Classic's names; only the lines use these.
// "ballistic" is no type of Classic's: the lines' callers pass it for a gun's pierce (MSGunWord), as the guns' tooltips name it
const char *MSDamageWord(const char *pszType)
{
	static const char *const Words[][2] = {{"fire", "thermal"}, {"cold", "cryo"}, {"lightning", "shock"}, {"poison", "poison"}, {"acid", "acid"},
		{"slash", "slash"}, {"blunt", "blunt"}, {"pierce", "pierce"}, {"ballistic", "ballistic"}, {"magic", "magic"}, {"holy", "holy"},
		{"dark", "dark"}, {"apostle", "apostle"}, {"earth", "earth"}};
	if (!pszType)
		return "";
	for (int i = 0; i < (int)(sizeof(Words) / sizeof(Words[0])); i++)
		if (!strnicmp(pszType, Words[i][0], strlen(Words[i][0])))
			return Words[i][1];
	return "";
}
// The type a damage line names for a hit: "ballistic" for a gun's pierce (Gun: a TS gun's round, or the rounds of a monster
// whose script says NPC_GUN_PIERCE 1, the robot grunt's and the mech's guns), else the type itself (a bite's, a claw's or a
// knife's pierce stays pierce). Only the lines' word changes: the damage keeps Classic's type
const char *MSGunWord(const char *pszType, bool Gun)
{
	return (Gun && pszType && !stricmp(pszType, "pierce")) ? "ballistic" : pszType;
}
void CBasePlayer::SendEventMsg(msstring_ref Text) { SendEventMsg(HUDEVENT_NORMAL, Text); }
void CBasePlayer::SendEventMsg(hudevent_e HudEvent, msstring_ref Text)
{
	if (g_pfnMSEventLine && g_pfnMSEventLine(edict(), HudEvent, Text))
		return;
	ClientPrint(pev, HUD_PRINTTALK, Text);
}
void CBasePlayer::SendEventMsg(COLOR &color, msstring_ref Text) { SendEventMsg(HUDEVENT_NORMAL, Text); }
void CBasePlayer::SendHUDMsg(msstring_ref Title, msstring_ref Text)
{
	// a title in the log's colour of note, the text under it
	if (g_pfnMSEventLine && g_pfnMSEventLine(edict(), HUDEVENT_BLUE, Title))
	{
		g_pfnMSEventLine(edict(), HUDEVENT_NORMAL, Text);
		return;
	}
	if (!MSNote_Banner(edict(), "ms.hud", UTIL_VarArgs("%s\n%s", Title, Text), 0xFFDC96, 4.0f, 300))
		ClientPrint(pev, HUD_PRINTCENTER, UTIL_VarArgs("%s\n%s", Title, Text));
}
void CBasePlayer::SendInfoMsg(char *msg, ...)
{
	va_list argptr;
	static char string[1024];
	va_start(argptr, msg);
	vsnprintf(string, sizeof(string), msg, argptr);
	va_end(argptr);
	SendEventMsg(string);
}
void SendHUDMsgAll(msstring_ref Title, msstring_ref Text)
{
	for (int p = 0; p < gpGlobals->maxClients; p++)
		if (MSInstance(INDEXENT(p + 1)))
			((CBasePlayer *)MSInstance(INDEXENT(p + 1)))->SendHUDMsg(Title, Text);
}
