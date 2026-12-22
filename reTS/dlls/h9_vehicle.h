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
// missile's turn towards it (false: lost, fly on straight; near: go off); what one does to what it was after (st_aa_damage)
class EHANDLE;
CBaseEntity* H9VehSeekOf(CBaseEntity* pPlayer);
bool H9VehSeek(EHANDLE& target, const Vector& at, Vector& vel, float dt, bool& near_);
float H9VehSeekDamage();
bool H9VehShellGib(); // h9_veh_shell_gib: whom a shell or a rocket strikes and kills bursts (H9Gore_Burst)
const char* H9Vehicle_KillName(const char* classname); // the kill feed's name for a vehicle's inflictor, NULL for anything else
void H9Vehicle_CmdStart(const edict_t* player, const struct usercmd_s* cmd); // CmdStart: a player's command as it starts (a driver's steps his vehicle)
