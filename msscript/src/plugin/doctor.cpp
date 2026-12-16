// msscript: field doctors on adventure maps. The map entity info_ms_doctor (ts_fgd.fgd) is an NPC that stands at its origin. A player who
// uses it (the use key, looking at it from within DOC_REACH) has the implant install mode opened by MSImplant_Doctor (implants.cpp);
// it closes by itself when the player walks away, or when the player uses the doctor again.
//
//   targetname   optional
//   angles       the way the doctor faces (the yaw)
//   model        a player model under models/, as "player/ins_medic/ins_medic.mdl" (the default); one the game lacks is left out, the default is used
//   title        the name shown when he is looked at (default Field doctor)
//   fee          credits the install mode costs each time it is opened (default 0: free). Charged from the character's gold
//
// Where the entities are read from: the map's BSP, and the file maps/<map>_doctors.txt in the entity lump's own text form (a map that
// was compiled before the doctors, adv_mars, gets them this way, with no new BSP). Each doctor is a monster of scripts/h9/doctor.script:
// the plugin puts him back if he is gone, nothing hurts him and monsters leave him alone (race beloved).
//
// SPICE. On a server with Apollo RP's addiction to Spice (ARP_H9Mining, arp_h9_spice_addiction 1; docs\ARP_MINING.txt, 6) a field doctor also cures it:
// an addicted player who ducks and presses use before him pays arp_h9_spice_cure_price (25000) from his wallet and is cured, and his hint says so. The plugin
// is asked with its server command arp_h9_spice_cure <entindex> [ask], whose answer is the cvar arp_h9_spice_cure_got (SpiceAsk); the money is the plugin's
// to take (ARP's wallet, which the gear link makes the character's gold), so nothing of m_Gold is touched here.
//
// The server's console: msscript_doctors lists them.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "../character/implants.h"
#undef vector
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <string>
#include <vector>

bool ReadBSP(const char *pszMap, char **ppText, int *pLen, byte **ppFile);	  // spawngate.cpp
const char *Quoted(const char *p, const char *End, char *Out, int Size);	  // spawngate.cpp
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp
CBaseEntity *MSHost_Entity(int idx);
extern DLL_GLOBAL bool g_fInPrecache;
void MSImplant_Doctor(CBasePlayer *pPlayer, bool On);						  // implants.cpp
bool MSImplant_Layout(CBasePlayer *pPlayer, int Cells[], int &Cap, int &Use); // implants.cpp: true while a doctor's mode is open

#define DOC_SCRIPT "h9/doctor"
#define DOC_MODEL "player/ins_medic/ins_medic.mdl" // the script's own, a TS player model that ships with H9
#define DOC_TITLE "Field doctor"
#define DOC_MAX 16
#define DOC_REACH 112.0f // as the use key reaches (chests.cpp)
#define DOC_MID 36.0f	 // a player model's origin over its feet
#define DOC_FLOOR 96.0f	 // how far above and below its spot the floor is looked for
#define DOC_EVERY 2.0f	 // seconds between looks whether the doctors stand
#define DOC_HINT_EVERY 0.4f

struct doctor_t
{
	Vector Origin;
	float Yaw;
	std::string Model, Title, Name;
	int Fee;
	EHANDLE Body;
};
static std::vector<doctor_t> s_Docs;
static bool s_UseWasDown[MAXPLAYERS + 1];
static int s_Hinted[MAXPLAYERS + 1];
static float s_NextLook, s_NextHint;
static bool s_Registered;

static bool FileThere(const char *pszPath)
{
	int Size = 0;
	byte *pFile = g_engfuncs.pfnLoadFileForMe((char *)pszPath, &Size);
	if (!pFile)
		return false;
	g_engfuncs.pfnFreeFile(pFile);
	return true;
}

static void ReadText(const char *pText, int Len, const char *pszWhere)
{
	const char *p = pText, *End = pText + Len;
	while (p < End)
	{
		while (p < End && *p != '{')
			p++;
		if (p >= End)
			break;
		p++;
		char Class[64] = "", Name[64] = "", Model[128] = "", Title[48] = "";
		Vector Origin(0, 0, 0), Angles(0, 0, 0);
		int Fee = 0;
		while (p < End)
		{
			while (p < End && *p != '"' && *p != '}')
				p++;
			if (p >= End || *p == '}')
				break;
			char Key[64], Value[256];
			const char *q = Quoted(p, End, Key, sizeof(Key));
			if (!q)
				break;
			q = Quoted(q, End, Value, sizeof(Value));
			if (!q)
				break;
			p = q;
			if (!stricmp(Key, "classname"))
				_snprintf(Class, sizeof(Class), "%s", Value);
			else if (!stricmp(Key, "targetname"))
				_snprintf(Name, sizeof(Name), "%s", Value);
			else if (!stricmp(Key, "model"))
				_snprintf(Model, sizeof(Model), "%s", Value);
			else if (!stricmp(Key, "title"))
				_snprintf(Title, sizeof(Title), "%s", Value);
			else if (!stricmp(Key, "fee"))
				Fee = max(0, min(100000, atoi(Value)));
			else if (!stricmp(Key, "origin"))
				sscanf(Value, "%f %f %f", &Origin.x, &Origin.y, &Origin.z);
			else if (!stricmp(Key, "angles"))
				sscanf(Value, "%f %f %f", &Angles.x, &Angles.y, &Angles.z);
		}
		if (stricmp(Class, "info_ms_doctor"))
			continue;
		if ((int)s_Docs.size() >= DOC_MAX)
		{
			ALERT(at_console, "msscript: more than %d info_ms_doctor in %s; the rest are left out\n", DOC_MAX, pszWhere);
			continue;
		}
		doctor_t D;
		D.Origin = Origin;
		D.Yaw = Angles.y;
		D.Name = Name;
		D.Title = Title[0] ? Title : DOC_TITLE;
		D.Fee = Fee;
		D.Model = DOC_MODEL;
		if (Model[0])
		{
			if (!strnicmp(Model, "models/", 7))
				memmove(Model, Model + 7, strlen(Model + 7) + 1);
			if (FileThere(UTIL_VarArgs("models/%s", Model)))
				D.Model = Model;
			else
				ALERT(at_console, "msscript: info_ms_doctor at %.0f %.0f %.0f has model %s, which the game lacks; %s is used\n", Origin.x, Origin.y, Origin.z, Model, DOC_MODEL);
		}
		s_Docs.push_back(D);
		ALERT(at_console, "msscript: doctor \"%s\" at %.0f %.0f %.0f, yaw %.0f, fee %d, model %s (%s)\n", D.Title.c_str(), Origin.x, Origin.y, Origin.z, D.Yaw, D.Fee, D.Model.c_str(), pszWhere);
	}
}

static void Cmd_Doctors()
{
	SERVER_PRINT(UTIL_VarArgs("field doctors: %d\n", (int)s_Docs.size()));
	for (size_t i = 0; i < s_Docs.size(); i++)
	{
		CBaseEntity *pBody = s_Docs[i].Body;
		char Where[32] = "not standing";
		if (pBody)
			_snprintf(Where, sizeof(Where), "entity %d", pBody->entindex());
		SERVER_PRINT(UTIL_VarArgs("  %s at %.0f %.0f %.0f, fee %d, %s, %s\n", s_Docs[i].Title.c_str(), s_Docs[i].Origin.x, s_Docs[i].Origin.y, s_Docs[i].Origin.z, s_Docs[i].Fee,
								  s_Docs[i].Model.c_str(), Where));
	}
}

// While the engine takes precaches (the mode is decided): read the map's doctors, precache the script and their models
void MSDoctor_MapStart()
{
	s_Docs.clear();
	memset(s_UseWasDown, 0, sizeof(s_UseWasDown));
	memset(s_Hinted, 0, sizeof(s_Hinted));
	s_NextLook = s_NextHint = 0;
	if (!s_Registered)
	{
		s_Registered = true;
		REG_SVR_COMMAND("msscript_doctors", Cmd_Doctors);
	}
	if (!MSHost_Adventure())
		return;
	const char *pszMap = STRING(gpGlobals->mapname);
	char *pText;
	int Len;
	byte *pFile;
	if (ReadBSP(pszMap, &pText, &Len, &pFile))
	{
		ReadText(pText, Len, "the BSP");
		g_engfuncs.pfnFreeFile(pFile);
	}
	int Size = 0;
	byte *pSide = g_engfuncs.pfnLoadFileForMe((char *)UTIL_VarArgs("maps/%s_doctors.txt", pszMap), &Size);
	if (pSide)
	{
		ReadText((const char *)pSide, Size, UTIL_VarArgs("maps/%s_doctors.txt", pszMap));
		g_engfuncs.pfnFreeFile(pSide);
	}
	if (s_Docs.empty())
		return;
	g_fInPrecache = true;
	MSHost_SpawnMonster(DOC_SCRIPT, g_vecZero, g_vecZero);
	g_fInPrecache = false;
	for (size_t i = 0; i < s_Docs.size(); i++)
		PRECACHE_MODEL((char *)STRING(ALLOC_STRING(UTIL_VarArgs("models/%s", s_Docs[i].Model.c_str()))));
}

void MSDoctor_MapEnd()
{
	s_Docs.clear();
}

// The floor under a spot, found from up to DOC_FLOOR above it to as far below (quests.cpp's OnFloor)
static Vector OnFloor(const Vector &At)
{
	Vector Start = At;
	for (float Lift = 8; Lift <= DOC_FLOOR && POINT_CONTENTS(Start) == CONTENTS_SOLID; Lift += 8)
		Start = At + Vector(0, 0, Lift);
	TraceResult Up, Down;
	TRACE_LINE(Start + Vector(0, 0, 1), At + Vector(0, 0, DOC_FLOOR), ignore_monsters, NULL, &Up);
	Vector From = Up.vecEndPos - Vector(0, 0, 1);
	TRACE_LINE(From, At - Vector(0, 0, DOC_FLOOR), ignore_monsters, NULL, &Down);
	if (Down.fStartSolid || Down.fAllSolid || Down.flFraction >= 1.0f)
		return At;
	return Down.vecEndPos;
}

static bool Fits(const Vector &Feet)
{
	TraceResult tr;
	Vector Mid = Feet + Vector(0, 0, DOC_MID + 1);
	UTIL_TraceHull(Mid, Mid + Vector(0, 0, 1), ignore_monsters, human_hull, NULL, &tr);
	return !tr.fStartSolid && !tr.fAllSolid;
}

// Where his feet go: the floor under the spot, or when the map's spot is in a wall or a prop, the nearest of a ring round it that fits
static Vector Place(const Vector &At)
{
	Vector Feet = OnFloor(At);
	if (Fits(Feet))
		return Feet;
	for (float R = 24; R <= 96; R += 24)
		for (int a = 0; a < 360; a += 45)
		{
			Vector Try = OnFloor(At + Vector(cos(a * M_PI / 180) * R, sin(a * M_PI / 180) * R, 0));
			if (Fits(Try))
				return Try;
		}
	return Feet;
}

static bool Standing(doctor_t &D)
{
	CBaseEntity *pEnt = D.Body;
	return pEnt && pEnt->IsMSMonster() && pEnt->IsAlive() && !FBitSet(pEnt->pev->flags, FL_KILLME);
}

static void Stand(doctor_t &D)
{
	if (CBaseEntity *pOld = D.Body)
		UTIL_Remove(pOld);
	D.Body = NULL;
	Vector Feet = Place(D.Origin);
	CMSMonster *pBody = MSHost_SpawnMonster(DOC_SCRIPT, Feet, Vector(0, D.Yaw, 0));
	if (!pBody)
	{
		ALERT(at_console, "msscript: the doctor has no script %s\n", DOC_SCRIPT);
		return;
	}
	if (stricmp(D.Model.c_str(), DOC_MODEL))
		SET_MODEL(pBody->edict(), UTIL_VarArgs("models/%s", D.Model.c_str()));
	UTIL_SetSize(pBody->pev, Vector(-16, -16, -DOC_MID), Vector(16, 16, DOC_MID)); // a player model's origin is in its middle
	UTIL_SetOrigin(pBody->pev, Feet + Vector(0, 0, DOC_MID));
	pBody->pev->angles = Vector(0, D.Yaw, 0);
	pBody->pev->takedamage = DAMAGE_NO;
	SetBits(pBody->pev->flags, FL_GODMODE);
	pBody->m_DisplayName = D.Title.c_str();
	pBody->m_IdleAnim = "standard_idle";
	D.Body = pBody;
	if (!D.Name.empty())
		pBody->pev->targetname = ALLOC_STRING(D.Name.c_str());
	ALERT(at_console, "msscript: doctor \"%s\" stands at %.0f %.0f %.0f\n", D.Title.c_str(), Feet.x, Feet.y, Feet.z);
}

static CBasePlayer *PlayerOf(int idx)
{
	CBaseEntity *pEnt = idx >= 1 && idx <= MAXPLAYERS && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	return pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
}
static bool Ready(CBasePlayer *pPlayer)
{
	return pPlayer && pPlayer->m_CharacterState == CHARSTATE_LOADED && pPlayer->pev->deadflag == DEAD_NO && pPlayer->pev->health > 0 && !pPlayer->pev->iuser1 &&
		   !FBitSet(pPlayer->pev->flags, FL_FAKECLIENT);
}

// chests.cpp: whether an entity is a field doctor's body. The use key on him is this file's (the install mode), so msscript's
// own way from the key to an NPC (MSChests_Use) leaves him alone and Apollo RP's menu does not come up on him
bool MSDoctor_Is(CBaseEntity *pEnt)
{
	for (size_t i = 0; pEnt && i < s_Docs.size(); i++)
		if ((CBaseEntity *)s_Docs[i].Body == pEnt)
			return true;
	return false;
}

// The doctor in front of the player, within reach: his index in s_Docs, or -1
static int Before(CBasePlayer *pPlayer)
{
	Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs;
	UTIL_MakeVectors(pPlayer->pev->v_angle);
	for (size_t i = 0; i < s_Docs.size(); i++)
	{
		CBaseEntity *pEnt = s_Docs[i].Body;
		if (!pEnt || !Standing(s_Docs[i]))
			continue;
		Vector To = pEnt->Center() - Eyes;
		float Dist = To.Length();
		if (Dist > DOC_REACH || (Dist > 1 && DotProduct(To / Dist, gpGlobals->v_forward) < 0.8f))
			continue;
		return (int)i;
	}
	return -1;
}

// ARP_H9Mining's arp_h9_spice_cure: with "ask", his addiction (0 none, 1 to 100); else the cure, paid from his wallet (1 cured, 0 nothing to cure, -1 he cannot
// pay). -2: no addiction on this server, or no Apollo RP
static int SpiceAsk(CBasePlayer *pPlayer, const char *pszHow)
{
	if (!CVAR_GET_POINTER("arp_h9_spice_cure_got"))
		return -2;
	CVAR_SET_STRING("arp_h9_spice_cure_got", "-2");
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_spice_cure %d %s\n", pPlayer->entindex(), pszHow));
	SERVER_EXECUTE();
	return (int)CVAR_GET_FLOAT("arp_h9_spice_cure_got");
}

static int CurePrice()
{
	return max(0, (int)CVAR_GET_FLOAT("arp_h9_spice_cure_price"));
}

// Duck and use, for an addicted player: the cure. False when it is not that, and the use opens the implants as always
static bool Cure(CBasePlayer *pPlayer)
{
	if (!(pPlayer->pev->button & IN_DUCK) || SpiceAsk(pPlayer, "ask") <= 0)
		return false;
	edict_t *pEdict = pPlayer->edict();
	int Got = SpiceAsk(pPlayer, "");
	if (Got == 1)
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, "The doctor flushes the Spice out of your blood: the addiction is gone.");
	else if (Got == -1)
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, UTIL_VarArgs("The doctor wants %d credits to cure your addiction.", CurePrice()));
	ALERT(at_console, "msscript: %s asks a doctor to cure his addiction: %d\n", STRING(pPlayer->pev->netname), Got);
	return true;
}

static void Use(CBasePlayer *pPlayer, doctor_t &D)
{
	edict_t *pEdict = pPlayer->edict();
	if (Cure(pPlayer))
		return;
	int Cells[MSIMP_SLOTS], Cap = 0, Used = 0;
	if (MSImplant_Layout(pPlayer, Cells, Cap, Used)) // already open: using him again closes it
	{
		MSImplant_Doctor(pPlayer, false);
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, "The doctor is done with you.");
		return;
	}
	if (D.Fee > 0)
	{
		if ((int)pPlayer->m_Gold < D.Fee)
		{
			MSEventLog_Notice(pEdict, MSLOG_UNABLE, UTIL_VarArgs("The doctor wants %d credits.", D.Fee));
			return;
		}
		pPlayer->m_Gold = (int)pPlayer->m_Gold - D.Fee;
		MSHost_CharacterSave(pPlayer);
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, UTIL_VarArgs("You pay the doctor %d credits.", D.Fee));
	}
	MSImplant_Doctor(pPlayer, true);
	ALERT(at_console, "msscript: %s uses doctor \"%s\"\n", STRING(pPlayer->pev->netname), D.Title.c_str());
}

void MSDoctor_Think()
{
	if (s_Docs.empty())
		return;
	if (gpGlobals->time >= s_NextLook)
	{
		s_NextLook = gpGlobals->time + DOC_EVERY;
		for (size_t i = 0; i < s_Docs.size(); i++)
			if (!Standing(s_Docs[i]))
				Stand(s_Docs[i]);
	}
	bool Hint = gpGlobals->time >= s_NextHint;
	if (Hint)
		s_NextHint = gpGlobals->time + DOC_HINT_EVERY;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		bool Down = pEdict && !pEdict->free && (pEdict->v.button & IN_USE);
		bool Pressed = Down && !s_UseWasDown[idx];
		s_UseWasDown[idx] = Down;
		if (!Pressed && !Hint)
			continue;
		CBasePlayer *pPlayer = PlayerOf(idx);
		if (!Ready(pPlayer))
		{
			s_Hinted[idx] = 0;
			continue;
		}
		int Who = Before(pPlayer);
		if (Pressed && Who >= 0)
			Use(pPlayer, s_Docs[Who]);
		if (Hint)
		{
			CBaseEntity *pBody = Who >= 0 ? (CBaseEntity *)s_Docs[Who].Body : NULL;
			int Ent = pBody ? pBody->entindex() : 0;
			if (Ent && Ent != s_Hinted[idx])
			{
				char Text[256];
				_snprintf(Text, sizeof(Text), s_Docs[Who].Fee > 0 ? "%s\nPress use (default e) for implants, %d credits" : "%s\nPress use (default e) for implants",
						  s_Docs[Who].Title.c_str(), s_Docs[Who].Fee);
				Text[sizeof(Text) - 1] = 0;
				if (SpiceAsk(pPlayer, "ask") > 0)
				{
					size_t n = strlen(Text);
					_snprintf(Text + n, sizeof(Text) - n, "\nDuck and press use: cure your addiction, %d credits", CurePrice());
					Text[sizeof(Text) - 1] = 0;
				}
				const char *pszText = Text;
				if (!MSNote_Banner(pEdict, "ms.doctor", pszText, 0xE6E6E6, 2.5f, 620))
					CLIENT_PRINTF(pEdict, print_center, UTIL_VarArgs("%s\n(use key)\n", s_Docs[Who].Title.c_str()));
			}
			s_Hinted[idx] = Ent;
		}
	}
}
