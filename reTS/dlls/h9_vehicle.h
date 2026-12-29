// h9_vehicle.h -- Strategy's ground vehicles (h9_vehicle.cpp): what the rest of the game library calls. The arithmetic and the type table
// are h9_vehicle_calc.h (no engine).
#pragma once

void H9Vehicle_Init();                         // GameDLLInit: the server commands h9_veh_board, _leave, _repair, _remove, _deploy, _list
void H9Vehicle_Messages();                     // LinkUserMessages: H9Veh, H9VehHud, H9VehSt
void H9Vehicle_Precache();                     // PrecacheAllTSWeapons on a Strategy map (once a map): models, wrecks, sprites, sounds
void H9Vehicle_ServerActivate();               // ServerActivate: from here nothing more may be precached
void H9Vehicle_ServerDeactivate();             // ServerDeactivate
bool H9Vehicle_ClientCommand(edict_t* pEntity); // ClientCommand: h9_veh_seat N; true when it was that
class CBaseEntity;
class CBasePlayer;
CBaseEntity* H9Vehicle_AimedAt(CBasePlayer* pPlayer); // PlayerUse found nothing near: the vehicle he looks at, within its E menu's reach
// an anti-air missile (h9_veh_missile, a rocket launcher's rocket with a lock): the vehicle a player's launcher has a lock on now, NULL none; the
// missile's turn towards it, or towards the flares that drew it off (false: lost, fly on straight; near: go off, at no target when it was the
// flares); what one does to what it was after (st_aa_damage). One lock gives H9VehSeekOf's vehicle once: the next rockets fly straight.
class EHANDLE;
struct SeekFlare // the flares a missile went after
{
	Vector at;
	float since = 0; // 0: none
};
CBaseEntity* H9VehSeekOf(CBaseEntity* pPlayer);
bool H9VehSeek(EHANDLE& target, SeekFlare& flare, const Vector& at, Vector& vel, float dt, bool& near_);
float H9VehSeekDamage();
bool H9VehShellGib(); // h9_veh_shell_gib: whom a shell or a rocket strikes and kills bursts (H9Gore_Burst)
// The people in the seats a bullet can reach (h9_vehicle_calc.h ExposedOf). RiderTrace: a round's way from start to end, already traced into
// tr: when it strikes such a rider before what tr holds (his own vehicle's boxes do not count, they are coarse), tr becomes the hit on him.
// BlastShare: how much of a blast at `from`, traced to him in tr, he takes: 1 for anyone who rides nothing.
bool H9Veh_RiderTrace(const Vector& start, const Vector& end, const edict_t* pIgnore, TraceResult* tr);
float H9Veh_BlastShare(CBaseEntity* pEntity, const TraceResult& tr);
int H9Vehicle_SideModel(int side);              // the side's default player model as precached this map, 0 none
const char* H9Vehicle_SideModelName(int side);  // its file
void H9Veh_WreckClang(CBaseEntity* pEntity); // a blade or a blow on it: a vehicle's wreck sounds of metal (all else: nothing)
bool H9Veh_Rides(CBaseEntity* pEntity); // in a vehicle's seat
int H9Veh_Kind(CBaseEntity* pEntity);   // what a rocket struck: 0 no vehicle, 1 a vehicle, 2 a tank
void H9Veh_Spectate(CBasePlayer* pPlayer); // each of his commands: a spectator whose target sits in a vehicle is told which (H9VehSpec) and kept beside it
const char* H9Vehicle_KillName(const char* classname, const entvars_t* pevInflictor = NULL); // the kill feed's name for a vehicle's inflictor, NULL for anything else
bool H9Vehicle_CmdBehind(int index, float& over); // he looks from the camera behind, its line that far over his eye
void H9Vehicle_CmdStart(const edict_t* player, const struct usercmd_s* cmd); // CmdStart: a player's command as it starts (a driver's steps his vehicle)
