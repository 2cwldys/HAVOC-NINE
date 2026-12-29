// msscript: what the interpreter asks of its host (the Metamod plugin, or the test harness).
//
// Classic sends client scripts and client sounds to its own client library through its own network messages.
// TS clients do not know those messages (an unknown one disconnects them), so these calls go to the host
// instead: the plugin runs client scripts on the server and turns what they draw into standard TE_ messages;
// the harness logs them.
#pragma once
class CScript;
struct scriptsendcmd_t;

// clientevent new|update|remove <target> ...: a client script made, called or removed
void MSHost_SendClientScript(CScript &From, scriptsendcmd_t &SendCmd);
// An event called on every player's client-side player script (Classic's const.localplayer.scriptID)
void MSHost_ClientEventPlayers(const char *EventName, msstringlist *Parameters);
// A sound played on every client at a point
void MSHost_PlaySoundAll(const char *Sample, const Vector &Origin, int Channel, float Volume, float Attn, int Pitch);

// The sounds of scripts, on an entity (host/sounds.cpp): one by playsound and its kin, the end of a channel's, all of a monster's
// as it dies, all of an entity's as it is freed
class CBaseEntity;
void MSHost_ScriptSound(CBaseEntity *pEntity, const char *pszEvent, bool Loop, int Channel, const char *pszSample, float Volume, float Attn, float Pitch);
void MSHost_ScriptSoundStop(CBaseEntity *pEntity, int Channel);
bool MSHost_MissingSpeech(const char *pszSample); // a recorded line whose file the game does not have: not precached, not played
void MSHost_MonsterDiedSounds(CBaseEntity *pEntity);
void MSHost_EdictFreedSounds(edict_t *pEdict);
void MSHost_SoundsMapEnd();
void MSHost_SoundsThink(); // each frame: who hears the monsters' loops

// Classic's MessageBox calls: console text (see host.cpp)
void MSHost_Popup(const char *Text, const char *Title);
#ifdef MessageBox
#undef MessageBox
#endif
#define MessageBox(hWnd, Text, Title, Type) MSHost_Popup(Text, Title)
void MSHost_RegisterCvars();
void MSHost_BindWorld(); // before MSGlobals::NewMap

// A client script run on the server (host/clientscripts.cpp): what the client would read and draw
bool MSHost_GetCl(msstringlist &Params, msstring &Return); // $getcl(<entity index>,<property>)
void MSHost_ClEffect(CScript &From, msstringlist &Params);  // cleffect ...
void MSHost_ClientScriptsThink();							// every frame: their timed events
void MSHost_ClientScriptsEnd();								// map end: all removed
class CBasePlayer;
CBasePlayer *MSHost_PlayerJoined(edict_t *pEdict); // a TS player's stand-in, with the player script
void MSHost_PlayerLeft(edict_t *pEdict);
void MSHost_PrecachePlayer(); // at map start
void MSHost_PrecacheCombat(); // at map start: blood sprites and decals (host/weapons_classic.cpp)

// The map's life (host/world.cpp), as Classic's CWorld::Precache, StartFrame and the map's end
void MSHost_MapStart(const char *pszMapName); // while the engine takes precaches
bool MSHost_MapStarted();
// What the map plays, decided at its start (world.cpp): the adventure's systems (the character and its saves, the
// sheet, monsters) run on adventure, roleplay and survival maps; on any other the script engine runs for the rest
// (the H9 player script, the level-up) and the adventure stays out of the way
enum msmode_e
{
	MSMODE_OFF,
	MSMODE_ADVENTURE,
	MSMODE_RP,
	MSMODE_SURVIVAL,
};
msmode_e MSHost_Mode();
const char *MSHost_ModeName();
inline bool MSHost_Adventure() { return MSHost_Mode() != MSMODE_OFF; }
bool MSHost_Lurkers(); // mutants turn up on this map now and then (world.cpp, src/plugin/lurkers.cpp)
bool MSHost_Strategy(); // a map of HAVOC 9's Strategy mode: h9_st_, or its mapconfig sets st_enabled 2 (world.cpp)
bool MSHost_OutOfPlay(entvars_t *pev); // a player nobody can see or hurt: spectating, eliminated, in noclip, or choosing a character
bool MSHost_Cloaked(entvars_t *pev); // a player under a cloak's look whom nothing of msscript's may target (cloaksight.cpp, msscript_cloak_unseen)
bool MSHost_RoleplayMapName(const char *pszMap); // Apollo RP's own test (ARP_Core.sma, H9_RoleplayMap)
void MSHost_Frame(); // every frame, before the entities think
void MSHost_MapEnd();
class CMSMonster;
CMSMonster *MSHost_SpawnMonster(msstring_ref ScriptName, const Vector &Origin, const Vector &Angles);
void MSHost_EntityFreed(edict_t *pEdict); // the engine frees an edict: the interpreter's object goes
// Each host's own: an edict for one of the interpreter's entities that the game's weapons can hit
edict_t *MSHost_GameEntity();
// Each host's own: damage the scripts do to a player, given to the game (the plugin: TS's CBasePlayer::TakeDamage)
int MSHost_PlayerTakeDamage(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);
int MSHost_PlayerHurt(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType); // TS's rules alone
#ifndef MSHOST_MAX_ENTS
#define MSHOST_MAX_ENTS 4096 // the edicts the interpreter keeps objects for
#endif
// The id a player's character files are kept by (src/character/character.cpp): H9's per-server client id, else
// Classic's (the auth id; LAN_<name> where the engine gives no real one)
class CBasePlayer;
msstring MSHost_CharacterID(CBasePlayer *pPlayer);
void MSHost_CharacterLoad(CBasePlayer *pPlayer); // as a player joins, before their scripts: made, or read from its file
void MSHost_CharacterSave(CBasePlayer *pPlayer); // to its file (not bots)
void MSHost_CharactersThink();					 // every frame: the periodic saves
CBaseEntity *MSHost_Entity(int idx);
