// msscript: the characters of a central server (character.h): ARP_H9Central's server commands, which tell a player's slots, hand over the character that
// was claimed, and ask for its adventure part at a save. Only the server's console and its plugins can give them. <player> is the slot in the server, <slot>
// counts from 1.
//
//   msscript_central 0|1                                      the server's characters are central: none of its own is loaded or offered. 0 again at each map's start
//   msscript_central_player <player> <slots> "<account>"      this player's are; the slots told before are forgotten
//   msscript_central_slot <player> <slot> <level> <gender> "<name>" "<title>" "<map>" "<in play on>" "<worn>" "<held>" ["<look>"]
//                                                             look: the player model it wore (character.h, the part's "look " line), "" or left out when not known
//   msscript_central_show <player>                            that was all: the character window opens
//   msscript_central_load <player> <slot> <token> <gender> <gold> "<name>" [<base>]
//                                                             base: the base look the database keeps (0 or 1, classes.h MSClass_PlainModel); left
//                                                             out, the part's own (none: 0)
//                                                             the character claimed, its part in msscript/central/p<player>.in; the answer is in
//                                                             msscript_central_got: 1 loaded, 2 new to the adventure, 0 could not be read, -1 nothing done
//   msscript_central_save <player>                            its part to msscript/central/p<player>.txt. One who has just left had it written as they left
//   msscript_central_note <player> "<text>"                   a line in the character window
//   msscript_central_out <player>                             the character in play is saved and let go (arp_h9_central_leave): out of the world with it.
//                                                             msscript_central_got: 1 the one chosen meanwhile has been asked for, 0 the slots are to be told
//   msscript_central_end <player>                             the player's characters are the server's own again
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/character.h"
#include "../character/classes.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
void MSCharWin_CentralShow(CBasePlayer *pPlayer);
void MSCharWin_CentralLoaded(CBasePlayer *pPlayer, bool New);
bool MSCharWin_CentralOut(CBasePlayer *pPlayer);
void MSCharWin_CentralNote(CBasePlayer *pPlayer, const char *pszText);

static cvar_t s_CentralCvar = {"msscript_central", "0"};
static cvar_t s_GotCvar = {"msscript_central_got", "0"};
static cvar_t *s_pCentral;

static CBasePlayer *Player()
{
	int idx = atoi(CMD_ARGV(1));
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS || !MSHost_Adventure() || !MSChar_SlotsOn())
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
}
static void Copy(char *pszOut, int Size, const char *pszIn)
{
	_snprintf(pszOut, Size - 1, "%s", pszIn ? pszIn : "");
	pszOut[Size - 1] = 0;
}

static void Cmd_Player()
{
	CBasePlayer *pPlayer = Player();
	mscharcentral_t *pCentral = pPlayer ? MSChar_CentralBegin(pPlayer) : NULL;
	CVAR_SET_FLOAT("msscript_central_got", pCentral ? 1 : -1);
	if (!pCentral)
		return;
	pCentral->Count = max(1, min(atoi(CMD_ARGV(2)), MSCHAR_SLOTS_MAX));
	Copy(pCentral->Account, sizeof(pCentral->Account), CMD_ARGV(3));
	for (int s = 0; s < MSCHAR_SLOTS_MAX; s++)
	{
		pCentral->Slot[s].Exists = pCentral->Slot[s].Readable = false;
		pCentral->Where[s][0] = 0;
	}
}
static void Cmd_Slot()
{
	CBasePlayer *pPlayer = Player();
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	int s = atoi(CMD_ARGV(2)) - 1;
	if (!pCentral || s < 0 || s >= MSCHAR_SLOTS_MAX)
		return;
	mscharslot_t &Info = pCentral->Slot[s];
	Info.Exists = Info.Readable = true;
	Info.Level = atoi(CMD_ARGV(3));
	Info.Gender = atoi(CMD_ARGV(4)) == 1 ? GENDER_FEMALE : GENDER_MALE;
	Info.Base = 0; // the list has no base look: a character with no kept look shows its gender's first
	Info.Class = MSCLASS_NONE;
	Info.Name = CMD_ARGV(5);
	Info.Title = CMD_ARGV(6);
	Info.Map = CMD_ARGV(7);
	Copy(pCentral->Where[s], sizeof(pCentral->Where[s]), CMD_ARGV(8));
	Info.Worn = CMD_ARGV(9);
	Info.Wielded.clearitems();
	Info.Hand = "";
	char szHeld[160];
	Copy(szHeld, sizeof(szHeld), CMD_ARGV(10));
	for (char *p = strtok(szHeld, ","); p; p = strtok(NULL, ","))
		if (*p == '@')
			Info.Hand = p + 1;
		else
			Info.Wielded.add(msstring(p));
	Info.Look = CMD_ARGC() > 11 ? CMD_ARGV(11) : ""; // the character screen takes only a model's name (looks.h)
}
static void Cmd_Show()
{
	CBasePlayer *pPlayer = Player();
	if (MSChar_Central(pPlayer))
		MSCharWin_CentralShow(pPlayer);
}
static void Cmd_Load()
{
	CBasePlayer *pPlayer = Player();
	int Slot = atoi(CMD_ARGV(2)) - 1;
	if (!MSChar_Central(pPlayer) || Slot < 0 || Slot >= MSCHAR_SLOTS_MAX)
	{
		CVAR_SET_FLOAT("msscript_central_got", -1);
		return;
	}
	char szToken[40], szName[32]; // the arguments do not outlive another command
	Copy(szToken, sizeof(szToken), CMD_ARGV(3));
	Copy(szName, sizeof(szName), CMD_ARGV(6));
	int Base = CMD_ARGC() > 7 && CMD_ARGV(7)[0] ? atoi(CMD_ARGV(7)) : -1;
	int Got = MSChar_CentralLoad(pPlayer, Slot, szToken, szName, atoi(CMD_ARGV(4)), atoi(CMD_ARGV(5)), Base == 0 || Base == 1 ? Base : -1);
	CVAR_SET_FLOAT("msscript_central_got", (float)Got);
	MSCharWin_CentralLoaded(pPlayer, Got != 1);
}
static void Cmd_Save()
{
	CBasePlayer *pPlayer = Player();
	if (MSChar_Central(pPlayer))
		MSHost_CharacterSave(pPlayer);
}
static void Cmd_Note()
{
	CBasePlayer *pPlayer = Player();
	if (pPlayer)
		MSCharWin_CentralNote(pPlayer, CMD_ARGV(2));
}
static void Cmd_Out()
{
	CBasePlayer *pPlayer = Player();
	CVAR_SET_FLOAT("msscript_central_got", MSChar_Central(pPlayer) && MSCharWin_CentralOut(pPlayer) ? 1.0f : 0.0f);
}
static void Cmd_End()
{
	CBasePlayer *pPlayer = Player();
	if (pPlayer)
		MSChar_CentralEnd(pPlayer);
}

void MSCentralChars_Attach()
{
	CVAR_REGISTER(&s_CentralCvar);
	CVAR_REGISTER(&s_GotCvar);
	s_pCentral = CVAR_GET_POINTER(s_CentralCvar.name);
	REG_SVR_COMMAND("msscript_central_player", Cmd_Player);
	REG_SVR_COMMAND("msscript_central_slot", Cmd_Slot);
	REG_SVR_COMMAND("msscript_central_show", Cmd_Show);
	REG_SVR_COMMAND("msscript_central_load", Cmd_Load);
	REG_SVR_COMMAND("msscript_central_save", Cmd_Save);
	REG_SVR_COMMAND("msscript_central_note", Cmd_Note);
	REG_SVR_COMMAND("msscript_central_out", Cmd_Out);
	REG_SVR_COMMAND("msscript_central_end", Cmd_End);
}
void MSCentralChars_MapStart() // ARP_H9Central says so again as it starts, on a map that has it
{
	CVAR_SET_FLOAT("msscript_central", 0);
	g_MSCharCentral = false;
}
void MSCentralChars_Think() { g_MSCharCentral = s_pCentral && s_pCentral->value != 0; }
