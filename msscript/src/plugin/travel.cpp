// msscript: the ways from one adventure map to the next. A player walks into an exit, the players agree, everybody's character
// is saved, the map changes, and whoever came along stands at the entrance that belongs to the exit, as they were.
//
// The map's entities have the names and keys Master Sword's maps have. They are read from the BSP's entity text:
//   msarea_transition    the exit: a brush volume, or a point with a box of radius (64) to each side and height (96) upwards
//     targetname         its own name. The entrances that belong to it have the same name in message
//     destname           the name of the place it leads to, as players read it
//     destmap            the map it leads to. Empty: back to the map and the entrance the players came from
//     desttrans          the name of the entrance there
//     master             it is shut until: "strike", the strike is complete; the name of a strike entity, that one is done;
//                        any other name, it is fired on the strike's name bus. A fire of the exit's own name opens it too
//   ms_player_spawn      a spot of an entrance: message is the entrance's name, angles the way a player looks. With several
//                        of one name each player gets a free one
//
// One player alone: the trip begins as they enter, and leaving the exit before the notice is over calls it off. Several: the
// players in play vote (travelrules.h). Bots, and whoever is loading or has no character yet, neither vote nor count.
// The notice over, the characters are saved and Apollo RP's plugins (ARP_H9Travel.sma) are asked to write what they have; the
// map changes once that is written. Nobody's character is moved by this file: each is loaded on the next map as after any change.
//
// On the next map the travellers are brought into play without pressing Fire and stand at the entrance, with the health, the
// armour and the shield they had. While that map runs the entrance is where they come back until they reach a checkpoint
// (death.cpp). Anybody else, and everybody on a later day, starts where the map starts.
//
// An exit shows as a purple light in the size of its box: upright columns of H9's beam sprite, a light on the floor, and a hum.
// One that is shut has the columns only, dim, still moving.
//
//   msscript_travel 1            0: no exit does anything, and none shows
//   msscript_travel_vote 20      seconds to vote
//   msscript_travel_share 60     percent of the votes that have to be yes
//   msscript_travel_wait 30      seconds before an exit asks again after a no
//   msscript_travel_notice 5     seconds between the yes and the change of the map
//   msscript_travel_glow 1       0: exits do not show
//
//   ms_travel yes|no             a player's answer (console); /yes and /no in chat while a vote runs
//   msscript_exits               server: the exits, the vote and the travellers. With msscript_probe_bots, for tests:
//                                msscript_exits vote <player> yes|no; msscript_exits open <name>
#include <time.h>
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/character.h"
#include "../character/shield.h"
#include "eventlog.h"
#include "h9vgui.h"
#include "travelrules.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
bool ReadBSP(const char *pszMap, char **ppText, int *pLen, byte **ppFile); // spawngate.cpp
const char *Quoted(const char *p, const char *End, char *Out, int Size);	// spawngate.cpp
bool MSProbe_Bots();														// monprobe.cpp
bool MSStrike_Named(const char *pszName, bool *pDone);						// strike.cpp
bool MSDeath_HasCheckpoint(int idx);										// death.cpp

#define TRAVEL_EXITS 16
#define TRAVEL_SPOTS 64
#define TRAVEL_ID "ms.travel"
#define TRAVEL_STAND 0.5f	 // seconds in an exit before it counts
#define TRAVEL_SAY 4.0f		 // seconds between two lines about an exit that cannot be used
#define TRAVEL_WRITE 30.0f	 // the longest wait for Apollo RP's plugins: central characters go one after the other
#define TRAVEL_CHANGE 15.0f	 // the map should have changed by then
#define TRAVEL_RESTORE 300	 // seconds after the change in which a traveller still gets the health they had
#define TRAVEL_WAKE 2.0f	 // seconds between two "respawn" commands to a traveller
#define TRAVEL_BEAT 0.125f	 // the light moves
#define TRAVEL_COLOUR 0xB43CFF // 180 60 255
#define TRAVEL_FRAMES 12

static const char *s_Sprite = "sprites/h9_beam.spr", *s_Hum = "h9/beam/hold.wav";

static cvar_t s_CvOn = {"msscript_travel", "1", FCVAR_SERVER};
static cvar_t s_CvVote = {"msscript_travel_vote", "20", 0};
static cvar_t s_CvShare = {"msscript_travel_share", "60", 0};
static cvar_t s_CvWait = {"msscript_travel_wait", "30", 0};
static cvar_t s_CvNotice = {"msscript_travel_notice", "5", 0};
static cvar_t s_CvGlow = {"msscript_travel_glow", "1", 0};
static cvar_t *s_pOn, *s_pVote, *s_pShare, *s_pWait, *s_pNotice, *s_pGlow;

struct exit_t
{
	char Name[32], Title[48], Map[32], Entrance[32], Master[48];
	float Mins[3], Maxs[3];
	bool Opened;	// fired
	bool There;		// the map it leads to exists
	float AskAt;	// not asked again before then
	edict_t *pSignal; // the game's entity, whose fires are counted in iuser4 (reTS's CMSSignal)
	int Seen;
	edict_t *pLight[MSTRAVEL_COLUMNS];
	void *pLightPrivate[MSTRAVEL_COLUMNS];
	int Lit;		// 0 no light, 1 shut, 2 open
	float NextShine, NextHum;
};
static exit_t s_Exits[TRAVEL_EXITS];
static int s_nExits;

struct spot_t
{
	char Entrance[32];
	Vector Origin, Angles;
};
static spot_t s_Spots[TRAVEL_SPOTS];
static int s_nSpots;

struct rider_t
{
	char Id[64];
	bool Alive;	 // as the map changed; the rest is what they had then
	bool Placed; // they have stood at the entrance
	float Health, Armor, Shield;
};
// The trip, over the change of the map: the plugin stays loaded
static struct
{
	bool Going; // the change of the map was ordered
	char Map[32], Entrance[32], FromMap[32], FromExit[32];
	time_t At;
	int Count;
	rider_t Riders[MAXPLAYERS + 1];
} s_Trip;

enum
{
	PH_NONE,
	PH_VOTE,
	PH_NOTICE,
	PH_WRITE,
	PH_CHANGE,
};
static int s_Phase, s_Exit, s_Starter;
static bool s_Alone; // one player decided: it ends when they leave the exit
static float s_Until, s_Beat, s_NextAsk;
static char s_StarterName[32];

struct travelstate_t
{
	void *pBound; // the stand-in this state is for
	bool Away;	  // they have been outside every exit since they came: an entrance inside an exit does not send them back
	bool WasAlive;
	float InSince, NextSay, NextWake;
	float RestoreAt; // when they get the health they had (after the classes have set a new life's)
	int Vote;	  // 0 none, 1 yes, 2 no
	bool Window;
};
static travelstate_t s_State[MAXPLAYERS + 1];
static int s_MsgGo;
static bool s_HaveSprite, s_HaveHum, s_Found;
static float s_NextLight;

static bool On() { return s_pOn && s_pOn->value != 0 && MSHost_Adventure(); }

static void Copy(char *pDest, const char *pszSrc, int Size)
{
	_snprintf(pDest, Size - 1, "%s", pszSrc ? pszSrc : "");
	pDest[Size - 1] = 0;
}
// Text from a map or a player that goes into a print: no format, no quote
static void Clean(char *psz)
{
	for (; *psz; psz++)
		if (*psz == '%' || *psz == '"' || *psz == '\\' || (unsigned char)*psz < 32)
			*psz = ' ';
}
// A map's name goes into a server command: letters, digits, _ and - only, without .bsp
static void CleanMap(char *psz)
{
	int n = strlen(psz);
	if (n > 4 && !stricmp(psz + n - 4, ".bsp"))
		psz[n - 4] = 0;
	for (char *p = psz; *p; p++)
		if (!isalnum((unsigned char)*p) && *p != '_' && *p != '-')
		{
			psz[0] = 0;
			return;
		}
}
// "adv_signal_test" is Signal test
static void MapTitle(const char *pszMap, char *Out, int Size)
{
	static const char *s_Front[] = {"h9_tsrp_", "adv_", "h9_"};
	for (int i = 0; i < 3; i++)
		if (!strnicmp(pszMap, s_Front[i], strlen(s_Front[i])))
		{
			pszMap += strlen(s_Front[i]);
			break;
		}
	Copy(Out, pszMap, Size);
	for (char *p = Out; *p; p++)
		if (*p == '_')
			*p = ' ';
	Out[0] = toupper((unsigned char)Out[0]);
}

// A player in play: a human with a character (a test's bots with msscript_probe_bots)
static CBasePlayer *InPlay(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (!pEnt || !pEnt->IsPlayer())
		return NULL;
	CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED || (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && !MSProbe_Bots()))
		return NULL;
	return pPlayer;
}
static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}
static int Players()
{
	int n = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
		n += InPlay(idx) ? 1 : 0;
	return n;
}

static bool IsOpen(const exit_t &E)
{
	bool Done = false;
	return !E.Master[0] || E.Opened || (MSStrike_Named(E.Master, &Done) && Done);
}

static void Say(int Kind, const char *pszText, bool Urgent = false)
{
	char Text[192]; // often UTIL_VarArgs's own buffer
	Copy(Text, pszText, sizeof(Text));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
		if (CBasePlayer *pPlayer = InPlay(idx))
			MSEventLog_Notice(pPlayer->edict(), Kind, Text, Urgent);
	ALERT(at_console, "msscript: travel: %s\n", Text);
}

//
// Where an exit leads. A trip to another server or into a friend's game belongs here: a third answer, decided before the vote,
// with a departure of its own where PH_WRITE ends
//
enum
{
	TO_NOWHERE, // there is no such map here
	TO_MAP,
};
static int Where(const exit_t &E) { return E.There ? TO_MAP : TO_NOWHERE; }

//
// Reading the map
//
static void ReadMap(const char *pszMap)
{
	char *pText;
	int Len;
	byte *pFile;
	if (!ReadBSP(pszMap, &pText, &Len, &pFile))
		return;
	const int *pHeader = (const int *)pFile; // the models' lump, the 15th: 64 bytes a model, mins and maxs first
	int ModelOfs = pHeader[1 + 14 * 2], ModelLen = pHeader[2 + 14 * 2];
	const char *p = pText, *End = pText + Len;
	while (p < End)
	{
		while (p < End && *p != '{')
			p++;
		if (p >= End)
			break;
		p++;
		char Class[32] = "", Key[64], Value[128], Message[32] = "";
		exit_t E;
		memset(&E, 0, sizeof(E));
		Vector Origin(0, 0, 0), Angles(0, 0, 0);
		float Radius = 64, Height = 96;
		int Model = 0;
		while (p < End)
		{
			const char *q = Quoted(p, End, Key, sizeof(Key));
			if (!q)
			{
				while (p < End && *p != '}')
					p++;
				p++;
				break;
			}
			q = Quoted(q, End, Value, sizeof(Value));
			if (!q)
				break;
			p = q;
			if (!stricmp(Key, "classname"))
				Copy(Class, Value, sizeof(Class));
			else if (!stricmp(Key, "origin"))
				sscanf(Value, "%f %f %f", &Origin.x, &Origin.y, &Origin.z);
			else if (!stricmp(Key, "angles"))
				sscanf(Value, "%f %f %f", &Angles.x, &Angles.y, &Angles.z);
			else if (!stricmp(Key, "angle"))
				Angles.y = (float)atof(Value);
			else if (!stricmp(Key, "model") && Value[0] == '*')
				Model = atoi(Value + 1);
			else if (!stricmp(Key, "radius") && atof(Value) >= 8)
				Radius = (float)atof(Value);
			else if (!stricmp(Key, "height") && atof(Value) >= 8)
				Height = (float)atof(Value);
			else if (!stricmp(Key, "message"))
				Copy(Message, Value, sizeof(Message));
			else if (!stricmp(Key, "targetname"))
				Copy(E.Name, Value, sizeof(E.Name));
			else if (!stricmp(Key, "destname"))
				Copy(E.Title, Value, sizeof(E.Title));
			else if (!stricmp(Key, "destmap"))
				Copy(E.Map, Value, sizeof(E.Map));
			else if (!stricmp(Key, "desttrans"))
				Copy(E.Entrance, Value, sizeof(E.Entrance));
			else if (!stricmp(Key, "master"))
				Copy(E.Master, Value, sizeof(E.Master));
		}
		if (!stricmp(Class, "ms_player_spawn") && Message[0] && s_nSpots < TRAVEL_SPOTS)
		{
			spot_t &S = s_Spots[s_nSpots++];
			Copy(S.Entrance, Message, sizeof(S.Entrance));
			S.Origin = Origin;
			S.Angles = Vector(0, Angles.y, 0);
		}
		if (stricmp(Class, "msarea_transition") || s_nExits >= TRAVEL_EXITS)
			continue;
		if (Model > 0 && ModelOfs > 0 && (Model + 1) * 64 <= ModelLen)
		{
			const float *f = (const float *)(pFile + ModelOfs + Model * 64);
			for (int i = 0; i < 3; i++)
				E.Mins[i] = f[i] + Origin[i], E.Maxs[i] = f[3 + i] + Origin[i];
		}
		else
			for (int i = 0; i < 3; i++)
				E.Mins[i] = Origin[i] - (i < 2 ? Radius : 0), E.Maxs[i] = Origin[i] + (i < 2 ? Radius : Height);
		bool Back = !E.Map[0];
		if (Back && s_Trip.FromMap[0])
		{
			Copy(E.Map, s_Trip.FromMap, sizeof(E.Map));
			Copy(E.Entrance, s_Trip.FromExit, sizeof(E.Entrance));
		}
		CleanMap(E.Map);
		Clean(E.Title);
		if (!E.Title[0])
			MapTitle(E.Map, E.Title, sizeof(E.Title));
		E.There = E.Map[0] && IS_MAP_VALID(E.Map);
		ALERT(at_console, "msscript: exit %s leads to %s, entrance %s%s%s%s\n", E.Name[0] ? E.Name : "-", E.Map[0] ? E.Map : "-", E.Entrance[0] ? E.Entrance : "-",
			  E.There ? "" : " (that map is not here)", E.Master[0] ? ", shut until " : "", E.Master);
		s_Exits[s_nExits++] = E;
	}
	g_engfuncs.pfnFreeFile(pFile);
}

// The world spawns (after the mode is decided, while the engine takes precaches)
void MSTravel_MapStart()
{
	const char *pszMap = STRING(gpGlobals->mapname);
	s_nExits = s_nSpots = 0;
	memset(s_Exits, 0, sizeof(s_Exits));
	memset(s_State, 0, sizeof(s_State));
	s_Phase = PH_NONE;
	s_Found = false;
	s_NextLight = 0;
	s_HaveSprite = s_HaveHum = false;
	s_MsgGo = 0;
	if (!s_Trip.Going || stricmp(s_Trip.Map, pszMap))
		memset(&s_Trip, 0, sizeof(s_Trip)); // a map that no exit led to
	s_Trip.Going = false;
	if (!MSHost_Adventure())
		return;
	ReadMap(pszMap);
	if (!s_nExits)
		return;
	int Size = 0;
	if (byte *p = g_engfuncs.pfnLoadFileForMe((char *)s_Sprite, &Size))
	{
		g_engfuncs.pfnFreeFile(p);
		s_HaveSprite = true;
		PRECACHE_MODEL((char *)s_Sprite);
	}
	if (byte *p = g_engfuncs.pfnLoadFileForMe("sound/h9/beam/hold.wav", &Size))
	{
		g_engfuncs.pfnFreeFile(p);
		s_HaveHum = true;
		PRECACHE_SOUND((char *)s_Hum);
	}
}

//
// The light
//
static Vector Middle(const exit_t &E) { return Vector((E.Mins[0] + E.Maxs[0]) / 2, (E.Mins[1] + E.Maxs[1]) / 2, E.Mins[2] + 40); }

static void Hum(exit_t &E, int Flags)
{
	if (s_HaveHum)
		EMIT_AMBIENT_SOUND(INDEXENT(0), Middle(E), (char *)s_Hum, 0.22f, ATTN_STATIC, Flags, 70);
}

static void LightOff(exit_t &E)
{
	for (int i = 0; i < MSTRAVEL_COLUMNS; i++)
	{
		edict_t *pEdict = E.pLight[i];
		if (pEdict && !pEdict->free && pEdict->pvPrivateData == E.pLightPrivate[i])
			pEdict->v.flags |= FL_KILLME;
		E.pLight[i] = NULL;
	}
	if (E.Lit == 2)
		Hum(E, SND_STOP);
	E.Lit = 0;
}

static void LightOn(exit_t &E)
{
	mstravellight_t L;
	MSTravel_Light(E.Mins, E.Maxs, L);
	for (int i = 0; i < L.Count; i++)
	{
		edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
		if (FNullEnt(pEdict))
			break;
		pEdict->v.classname = ALLOC_STRING("msscript_exitlight");
		SET_MODEL(pEdict, s_Sprite);
		pEdict->v.solid = SOLID_NOT;
		pEdict->v.movetype = MOVETYPE_NONE;
		pEdict->v.takedamage = DAMAGE_NO;
		pEdict->v.rendermode = kRenderTransAdd;
		pEdict->v.rendercolor = Vector((TRAVEL_COLOUR >> 16) & 255, (TRAVEL_COLOUR >> 8) & 255, TRAVEL_COLOUR & 255);
		pEdict->v.scale = L.Scale;
		SET_SIZE(pEdict, Vector(-16, -16, -16), Vector(16, 16, 16));
		SET_ORIGIN(pEdict, Vector(L.At[i][0], L.At[i][1], L.At[i][2]));
		E.pLight[i] = pEdict;
		E.pLightPrivate[i] = pEdict->pvPrivateData;
	}
}

static void LightThink()
{
	if (gpGlobals->time < s_NextLight)
		return;
	float Now = gpGlobals->time;
	s_NextLight = Now + TRAVEL_BEAT;
	bool Show = On() && s_pGlow->value != 0 && s_HaveSprite;
	for (int e = 0; e < s_nExits; e++)
	{
		exit_t &E = s_Exits[e];
		int Want = !Show ? 0 : IsOpen(E) && E.There ? 2 : 1;
		if (Want != E.Lit)
		{
			if (!Want)
				LightOff(E);
			else if (!E.Lit)
				LightOn(E);
			else if (Want == 1)
				Hum(E, SND_STOP);
			E.Lit = Want;
			E.NextShine = E.NextHum = 0;
		}
		if (!Want)
			continue;
		// the field moves at all times: an open exit bright, a shut one dim (no light on the floor, no hum)
		for (int i = 0; i < MSTRAVEL_COLUMNS; i++)
			if (E.pLight[i] && !E.pLight[i]->free)
			{
				E.pLight[i]->v.frame = (float)(((int)(Now / TRAVEL_BEAT) + i * 5) % TRAVEL_FRAMES);
				E.pLight[i]->v.renderamt = Want == 2 ? 125 + 35 * sin(Now * 1.3f + i * 1.7f) : 45 + 15 * sin(Now * 1.3f + i * 1.7f);
			}
		if (Want != 2)
			continue;
		if (Now >= E.NextShine)
		{
			E.NextShine = Now + 1.0f;
			Vector At = Middle(E);
			float Long = max(E.Maxs[0] - E.Mins[0], E.Maxs[1] - E.Mins[1]);
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, At);
			WRITE_BYTE(TE_DLIGHT);
			WRITE_COORD(At.x);
			WRITE_COORD(At.y);
			WRITE_COORD(At.z);
			WRITE_BYTE((int)(max(14.0f, min(12 + Long / 16, 28.0f)) + 2 * sin(Now * 1.3f))); // tens of units
			WRITE_BYTE((TRAVEL_COLOUR >> 16) & 255);
			WRITE_BYTE((TRAVEL_COLOUR >> 8) & 255);
			WRITE_BYTE(TRAVEL_COLOUR & 255);
			WRITE_BYTE(12); // tenths of a second: a little over the second until the next
			WRITE_BYTE(0);
			MESSAGE_END();
		}
		if (Now >= E.NextHum)
		{
			E.NextHum = Now + 5.0f;
			Hum(E, SND_CHANGE_VOL); // a game that plays it already goes on with it, one that has joined since starts it
		}
	}
}

//
// The vote's window
//
enum
{
	C_TITLE = 1,
	C_SUB,
	C_YES,
	C_NO,
	C_COUNT,
	C_BAR,
};
static void CountText(char *Out, int Size, int &Yes, int &No)
{
	Yes = No = 0;
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
		if (InPlay(idx))
			Yes += s_State[idx].Vote == 1, No += s_State[idx].Vote == 2;
	_snprintf(Out, Size - 1, "Yes %d, No %d, of %d. %d seconds", Yes, No, Players(), max(0, (int)ceil(s_Until - gpGlobals->time)));
	Out[Size - 1] = 0;
}

static void WindowShut(int idx)
{
	if (!s_State[idx].Window)
		return;
	s_State[idx].Window = false;
	CBasePlayer *pPlayer = InPlay(idx);
	if (!pPlayer || !MSSheet_Supported(pPlayer->edict()))
		return;
	MSVgui_Begin(pPlayer->edict(), H9V_OP_CLOSE, TRAVEL_ID);
	MESSAGE_END();
}

static void WindowOpen(int idx, CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	s_State[idx].Window = true;
	char Title[96], Sub[96], Count[64];
	int Yes, No;
	_snprintf(Title, sizeof(Title) - 1, "Travel to %s?", s_Exits[s_Exit].Title);
	_snprintf(Sub, sizeof(Sub) - 1, "%s is at the exit. Everybody comes along.", s_StarterName);
	Title[sizeof(Title) - 1] = Sub[sizeof(Sub) - 1] = 0;
	CountText(Count, sizeof(Count), Yes, No);
	if (!MSSheet_Supported(pEdict))
	{
		char Line[128];
		_snprintf(Line, sizeof(Line) - 1, "%s Say /yes or /no", Title);
		Line[sizeof(Line) - 1] = 0;
		MSEventLog_Notice(pEdict, MSLOG_BLUE, Line, true);
		return;
	}
	MSVgui_Begin(pEdict, H9V_OP_PANEL, TRAVEL_ID);
	WRITE_BYTE(2); // passive, and kept over a death, as the character window
	WRITE_BYTE(H9V_L);
	WRITE_SHORT(0);
	WRITE_SHORT(0);
	WRITE_SHORT(288);
	WRITE_SHORT(94);
	WRITE_STRING("#panel");
	WRITE_BYTE(0);
	MESSAGE_END();
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_TITLE, H9V_LABEL, 0, 0, 258, 14, H9V_FONT_TITLE, 0, 0, Title, false, 0);
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_SUB, H9V_LABEL, 0, 16, 258, 11, H9V_FONT_DETAIL, 0, 0, Sub, false, 0);
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_YES, H9V_BUTTON, 0, 31, 258, 11, H9V_FONT_TEXT, 0, 1, "1. Yes", false, 0);
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_NO, H9V_BUTTON, 0, 43, 258, 11, H9V_FONT_TEXT, 0, 2, "2. No", false, 0);
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_COUNT, H9V_LABEL, 0, 58, 258, 10, H9V_FONT_DETAIL, 0, 0, Count, false, 0);
	MSVgui_Ctrl(pEdict, TRAVEL_ID, C_BAR, H9V_PROGRESS, 0, 70, 258, 6, H9V_FONT_TEXT, 0, 0, "", false, 0);
	MSVgui_Begin(pEdict, H9V_OP_COMMIT, TRAVEL_ID);
	MESSAGE_END();
}

static void WindowCount(int idx, CBasePlayer *pPlayer, const char *pszCount)
{
	edict_t *pEdict = pPlayer->edict();
	if (!s_State[idx].Window || !MSSheet_Supported(pEdict))
		return;
	MSVgui_Begin(pEdict, H9V_OP_SET, TRAVEL_ID);
	WRITE_BYTE(C_COUNT);
	WRITE_BYTE(H9V_SET_TEXT);
	WRITE_STRING(pszCount);
	MESSAGE_END();
	MSVgui_Begin(pEdict, H9V_OP_SET, TRAVEL_ID);
	WRITE_BYTE(C_BAR);
	WRITE_BYTE(H9V_SET_VALUE);
	WRITE_SHORT((int)(1000 * max(0.0f, min((s_Until - gpGlobals->time) / max(1.0f, s_pVote->value), 1.0f))));
	MESSAGE_END();
}

static void Answer(int idx, int Vote)
{
	CBasePlayer *pPlayer = InPlay(idx);
	if (s_Phase != PH_VOTE || !pPlayer || s_State[idx].Vote == Vote)
		return;
	s_State[idx].Vote = Vote;
	WindowShut(idx);
	ALERT(at_console, "msscript: travel: %s votes %s\n", STRING(pPlayer->pev->netname), Vote == 1 ? "yes" : "no");
	s_Beat = 0; // counted at once
}

// A player's command. True when it was ours (the caller supercedes it)
bool MSTravel_Command(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	const char *pszCmd = CMD_ARGV(0);
	if (idx < 1 || idx > MAXPLAYERS || !pszCmd)
		return false;
	if (!stricmp(pszCmd, "h9vgui"))
	{
		if (stricmp(CMD_ARGV(1), TRAVEL_ID))
			return false;
		int Ctl = atoi(CMD_ARGV(2));
		if (!Ctl)
			s_State[idx].Window = false; // ESC: the game has shut it already, and that is no answer
		else if (Ctl == C_YES || Ctl == C_NO)
			Answer(idx, Ctl == C_YES ? 1 : 2);
		return true;
	}
	if (!stricmp(pszCmd, "ms_travel"))
	{
		if (s_Phase != PH_VOTE)
			CLIENT_PRINTF(pEdict, print_console, "There is no vote now\n");
		else if (!stricmp(CMD_ARGV(1), "yes") || !stricmp(CMD_ARGV(1), "no"))
			Answer(idx, !stricmp(CMD_ARGV(1), "yes") ? 1 : 2);
		else
			CLIENT_PRINTF(pEdict, print_console, "ms_travel yes|no\n");
		return true;
	}
	if (s_Phase == PH_VOTE && (!stricmp(pszCmd, "say") || !stricmp(pszCmd, "say_team")) && (!stricmp(CMD_ARGV(1), "/yes") || !stricmp(CMD_ARGV(1), "/no")))
	{
		Answer(idx, !stricmp(CMD_ARGV(1), "/yes") ? 1 : 2);
		return true;
	}
	return false;
}

//
// The trip
//
// Apollo RP's side (ARP_H9Travel.sma): 1 all is written, 0 not yet, 2 it cannot be, -1 it is not on this server
static int Ask(const char *pszWhat)
{
	if (!CVAR_GET_POINTER("arp_h9_travel_got"))
		return -1;
	CVAR_SET_STRING("arp_h9_travel_got", "-1");
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_travel %s\n", pszWhat));
	SERVER_EXECUTE();
	return (int)CVAR_GET_FLOAT("arp_h9_travel_got");
}

static void Bars(const char *pszText, int Permille)
{
	char Text[128];
	Copy(Text, pszText, sizeof(Text));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = InPlay(idx);
		if (pPlayer && !MSVgui_NoticeBar(pPlayer->edict(), TRAVEL_ID, Text, Permille, 1.6f, 300, TRAVEL_COLOUR))
			CLIENT_PRINTF(pPlayer->edict(), print_center, UTIL_VarArgs("%s\n", Text));
	}
}

static void Stop(const char *pszWhy, bool Tell)
{
	char Why[128]; // often UTIL_VarArgs's own buffer, written again below
	Copy(Why, pszWhy, sizeof(Why));
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
	{
		WindowShut(idx);
		s_State[idx].Vote = 0;
	}
	if (s_Phase >= PH_WRITE)
		Ask("off");
	if (s_Phase != PH_NONE)
		s_Exits[s_Exit].AskAt = gpGlobals->time + (s_Alone ? 2.0f : max(0.0f, s_pWait->value));
	s_Phase = PH_NONE;
	s_Trip.Going = false;
	if (Tell)
		Say(MSLOG_BLUE, Why, true);
}

static void Notice()
{
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
		WindowShut(idx);
	s_Phase = PH_NOTICE;
	s_Until = gpGlobals->time + max(0.0f, s_pNotice->value);
	s_Beat = 0;
	// H9: a game that draws the countdown's bar (PH_NOTICE) gets this in its console only
	char Text[128];
	Copy(Text, UTIL_VarArgs("Traveling to %s", s_Exits[s_Exit].Title), sizeof(Text));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
		if (CBasePlayer *pPlayer = InPlay(idx))
		{
			if (s_Until > gpGlobals->time && MSNote_Quiet(pPlayer->edict()))
				CLIENT_PRINTF(pPlayer->edict(), print_console, UTIL_VarArgs("%s\n", Text));
			else
				MSEventLog_Notice(pPlayer->edict(), MSLOG_BLUE, Text);
		}
	ALERT(at_console, "msscript: travel: %s\n", Text);
}

static void Begin(int e, int idx, CBasePlayer *pPlayer)
{
	s_Exit = e;
	s_Starter = idx;
	Copy(s_StarterName, pPlayer->m_DisplayName.len() ? pPlayer->m_DisplayName.c_str() : STRING(pPlayer->pev->netname), sizeof(s_StarterName));
	Clean(s_StarterName);
	s_Alone = Players() < 2;
	if (s_Alone)
	{
		Notice();
		return;
	}
	s_Phase = PH_VOTE;
	s_Until = gpGlobals->time + max(5.0f, s_pVote->value);
	s_Beat = 0;
	for (int i = 1; i <= MAXPLAYERS; i++)
		s_State[i].Vote = 0;
	s_State[idx].Vote = 1; // whoever walks in wants to go
	ALERT(at_console, "msscript: travel: %s asks for %s, %d players\n", s_StarterName, s_Exits[e].Map, Players());
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
		if (CBasePlayer *pOther = InPlay(i))
			if (i != idx)
				WindowOpen(i, pOther);
}

// Every character as it is now, and who travels
static void SaveAll()
{
	const exit_t &E = s_Exits[s_Exit];
	s_Trip.Count = 0;
	Copy(s_Trip.Map, E.Map, sizeof(s_Trip.Map));
	Copy(s_Trip.Entrance, E.Entrance, sizeof(s_Trip.Entrance));
	Copy(s_Trip.FromMap, STRING(gpGlobals->mapname), sizeof(s_Trip.FromMap));
	Copy(s_Trip.FromExit, E.Name, sizeof(s_Trip.FromExit));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = InPlay(idx);
		if (!pPlayer)
			continue;
		Copy(pPlayer->m_OldTransition, E.Name, sizeof(pPlayer->m_OldTransition));
		Copy(pPlayer->m_NextMap, E.Map, sizeof(pPlayer->m_NextMap));
		Copy(pPlayer->m_NextTransition, E.Entrance, sizeof(pPlayer->m_NextTransition));
		MSHost_CharacterSave(pPlayer);
		msstring Id = MSHost_CharacterID(pPlayer);
		if (!Id.len())
			continue;
		rider_t &R = s_Trip.Riders[s_Trip.Count++];
		memset(&R, 0, sizeof(R));
		Copy(R.Id, Id.c_str(), sizeof(R.Id));
		R.Alive = Alive(pPlayer);
		R.Health = pPlayer->pev->health;
		R.Armor = pPlayer->pev->armorvalue;
		msshield_t *pShield = MSShield_Of(pPlayer);
		R.Shield = pShield ? pShield->Points : -1;
	}
}

static void Change()
{
	SaveAll(); // what happened while the books were written
	s_Phase = PH_CHANGE;
	s_Until = gpGlobals->time + TRAVEL_CHANGE;
	s_Trip.Going = true;
	s_Trip.At = time(NULL);
	ALERT(at_console, "msscript: travel: %d travellers from %s (%s) to %s (%s)\n", s_Trip.Count, s_Trip.FromMap, s_Trip.FromExit, s_Trip.Map, s_Trip.Entrance);
	SERVER_COMMAND(UTIL_VarArgs("changelevel %s\n", s_Trip.Map));
}

static void TripThink()
{
	const exit_t &E = s_Exits[s_Exit];
	float Now = gpGlobals->time, Left = s_Until - Now;
	if (s_Phase == PH_NONE)
		return;
	if (s_Phase != PH_CHANGE && (!On() || !Players()))
	{
		Stop("", false);
		return;
	}
	switch (s_Phase)
	{
	case PH_VOTE:
	{
		if (Now < s_Beat && Left > 0)
			return;
		s_Beat = Now + 1.0f;
		char Count[64];
		int Yes, No;
		CountText(Count, sizeof(Count), Yes, No);
		for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
			if (CBasePlayer *pPlayer = InPlay(idx))
				WindowCount(idx, pPlayer, Count);
		int Got = MSTravel_Vote(Players(), Yes, No, s_pShare->value, Left <= 0);
		if (Got == MSTRAVEL_GO)
			Notice();
		else if (Got == MSTRAVEL_STAY)
			Stop(UTIL_VarArgs("You stay: %d yes, %d no", Yes, No), true);
		return;
	}
	case PH_NOTICE:
	{
		CBasePlayer *pStarter = InPlay(s_Starter);
		if (s_Alone && (!pStarter || !Alive(pStarter) || !MSTravel_Inside(E.Mins, E.Maxs, pStarter->pev->origin, 16)))
		{
			Stop("You stay", true);
			return;
		}
		if (Left > 0)
		{
			if (Now >= s_Beat)
			{
				s_Beat = Now + 1.0f;
				Bars(UTIL_VarArgs("Traveling to %s in %d", E.Title, (int)ceil(Left)), (int)(1000 * Left / max(1.0f, s_pNotice->value)));
			}
			return;
		}
		SaveAll();
		int Got = Ask(UTIL_VarArgs("go %s", E.Map));
		s_Phase = PH_WRITE;
		s_Until = Now + TRAVEL_WRITE;
		s_NextAsk = Now + 0.25f;
		if (Got == 2)
			Stop("You cannot travel now", true);
		else if (Got < 0 || Got == 1)
			Change();
		return;
	}
	case PH_WRITE:
		if (Now < s_NextAsk)
			return;
		s_NextAsk = Now + 0.25f;
		switch (Ask("ask"))
		{
		case 0:
			if (Now >= s_Beat)
			{
				s_Beat = Now + 1.0f;
				Bars("Saving the characters", 0);
			}
			if (Left <= 0)
				Stop("You stay: the characters could not be saved. Try again in a moment", true);
			return;
		case 2:
			Stop("You cannot travel now", true);
			return;
		}
		Change();
		return;
	case PH_CHANGE:
		if (Left <= 0)
			Stop("The map could not be changed", true);
	}
}

// Who stands in an exit
static void ExitsThink()
{
	float Now = gpGlobals->time;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = InPlay(idx);
		travelstate_t &S = s_State[idx];
		if (!pPlayer || !Alive(pPlayer))
		{
			S.InSince = 0;
			continue;
		}
		int In = -1;
		for (int e = 0; e < s_nExits && In < 0; e++)
			if (MSTravel_Inside(s_Exits[e].Mins, s_Exits[e].Maxs, pPlayer->pev->origin, 0))
				In = e;
		if (In < 0)
		{
			S.InSince = 0;
			S.Away = true;
			continue;
		}
		if (!S.Away || s_Phase != PH_NONE)
			continue;
		if (!S.InSince)
			S.InSince = Now;
		if (Now - S.InSince < TRAVEL_STAND)
			continue;
		exit_t &E = s_Exits[In];
		const char *pszWhy = NULL;
		if (!IsOpen(E))
			pszWhy = !stricmp(E.Master, "strike") ? "This exit is shut until the strike is complete" : "This exit is shut";
		else if (Where(E) == TO_NOWHERE)
			pszWhy = UTIL_VarArgs("This way leads to %s, but this server does not have that map", E.Title[0] ? E.Title : "another map");
		else if (Now < E.AskAt)
			pszWhy = UTIL_VarArgs("This exit can be used again in %d seconds", (int)ceil(E.AskAt - Now));
		if (!pszWhy)
		{
			Begin(In, idx, pPlayer);
			return;
		}
		if (Now >= S.NextSay)
		{
			S.NextSay = Now + TRAVEL_SAY;
			char Why[160];
			Copy(Why, pszWhy, sizeof(Why));
			MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, Why, true);
			ALERT(at_console, "msscript: travel: %s at %s: %s\n", STRING(pPlayer->pev->netname), E.Name, Why);
		}
	}
}

//
// The arrival
//
static rider_t *RiderOf(CBasePlayer *pPlayer)
{
	if (!s_Trip.Count)
		return NULL;
	msstring Id = MSHost_CharacterID(pPlayer);
	for (int i = 0; i < s_Trip.Count && Id.len(); i++)
		if (!strcmp(s_Trip.Riders[i].Id, Id.c_str()))
			return &s_Trip.Riders[i];
	return NULL;
}

static bool Free(CBasePlayer *pPlayer, const Vector &At)
{
	TraceResult tr;
	TRACE_HULL(At, At, dont_ignore_monsters, human_hull, pPlayer->edict(), &tr);
	return !tr.fStartSolid && !tr.fAllSolid;
}

// On a free spot of the entrance, or beside one
static bool PlaceAt(CBasePlayer *pPlayer)
{
	int Mine[TRAVEL_SPOTS], n = 0;
	for (int i = 0; i < s_nSpots; i++)
		if (s_Trip.Entrance[0] && !stricmp(s_Spots[i].Entrance, s_Trip.Entrance))
			Mine[n++] = i;
	if (!n)
		return false;
	int First = RANDOM_LONG(0, n - 1);
	for (int Ring = 0; Ring < 9; Ring++)
		for (int k = 0; k < n; k++)
		{
			const spot_t &S = s_Spots[Mine[(First + k) % n]];
			Vector At = S.Origin;
			if (Ring)
			{
				float a = (Ring - 1) * 0.7853982f;
				At = At + Vector(cos(a) * 40, sin(a) * 40, 0);
				TraceResult tr;
				UTIL_TraceLine(S.Origin, At, ignore_monsters, pPlayer->edict(), &tr);
				if (tr.flFraction < 1.0f)
					continue;
			}
			if (!Free(pPlayer, At))
				continue;
			UTIL_SetOrigin(pPlayer->pev, At);
			pPlayer->pev->velocity = Vector(0, 0, 0);
			pPlayer->pev->angles = pPlayer->pev->v_angle = S.Angles;
			pPlayer->pev->fixangle = 1;
			return true;
		}
	return false;
}

static void ArriveThink()
{
	float Now = gpGlobals->time;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		travelstate_t &S = s_State[idx];
		if (S.pBound != (void *)pEnt)
		{
			memset(&S, 0, sizeof(S));
			S.pBound = pEnt;
		}
		CBasePlayer *pPlayer = InPlay(idx);
		if (!pPlayer)
			continue;
		bool Living = Alive(pPlayer), New = Living && !S.WasAlive;
		S.WasAlive = Living;
		rider_t *R = RiderOf(pPlayer);
		if (!R)
			continue;
		if (S.RestoreAt && Now >= S.RestoreAt)
		{
			S.RestoreAt = 0;
			if (Living)
			{
				pPlayer->pev->health = max(1.0f, min(R->Health, pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : R->Health));
				pPlayer->pev->armorvalue = R->Armor;
				msshield_t *pShield = MSShield_Of(pPlayer);
				if (pShield && R->Shield >= 0)
				{
					pShield->Points = min(R->Shield, pShield->Max);
					pShield->LastHealth = pPlayer->pev->health;
				}
			}
		}
		if (New && (!R->Placed || (MSHost_Mode() != MSMODE_RP && !MSDeath_HasCheckpoint(idx))))
		{
			bool First = !R->Placed, Put = PlaceAt(pPlayer);
			R->Placed = true;
			if (First)
			{
				S.Away = false;
				if (R->Alive && time(NULL) - s_Trip.At < TRAVEL_RESTORE)
					S.RestoreAt = Now + 0.3f;
				ALERT(at_console, "msscript: travel: %s has arrived %s %s\n", STRING(pPlayer->pev->netname), Put ? "at" : "where the map starts, there is no free entrance", s_Trip.Entrance);
			}
		}
		else if (!Living && !R->Placed && pPlayer->pev->iuser1 && Now >= S.NextWake)
		{
			// TS wants the "respawn" command from a player who has just joined; the plugin sends it for a traveller, and has the
			// game shut the welcome windows as for one who comes by ship (H9Go)
			S.NextWake = Now + TRAVEL_WAKE;
			if (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
				continue;
			if (!s_MsgGo)
				s_MsgGo = GET_USER_MSG_ID(PLID, "H9Go", NULL);
			if (s_MsgGo > 0)
			{
				MESSAGE_BEGIN(MSG_ONE, s_MsgGo, NULL, pPlayer->edict());
				WRITE_STRING("aboard");
				WRITE_STRING("");
				MESSAGE_END();
			}
			CLIENT_COMMAND(pPlayer->edict(), "respawn\n");
		}
	}
}

//
// What opens an exit
//
static void Open(exit_t &E, const char *pszWhy)
{
	if (!E.Master[0] || E.Opened)
		return;
	E.Opened = true;
	ALERT(at_console, "msscript: exit %s is open (%s)\n", E.Name, pszWhy);
}
// strike.cpp's name bus
void MSTravel_Signal(const char *pszName)
{
	for (int e = 0; e < s_nExits && pszName && pszName[0]; e++)
		if (!stricmp(s_Exits[e].Name, pszName) || (!stricmp(s_Exits[e].Master, pszName) && !MSStrike_Named(pszName, NULL)))
			Open(s_Exits[e], pszName);
}
// strike.cpp's reset of the whole strike
void MSTravel_StrikeReset()
{
	for (int e = 0; e < s_nExits; e++)
		s_Exits[e].Opened = false;
}
// The map's own entities fire an exit: reTS's CMSSignal counts it
static void FiresThink()
{
	if (!s_Found)
	{
		s_Found = true;
		edict_t *pEdict = NULL;
		while (!FNullEnt(pEdict = FIND_ENTITY_BY_STRING(pEdict, "classname", "msarea_transition")))
			for (int e = 0; e < s_nExits; e++)
				if (!s_Exits[e].pSignal && s_Exits[e].Name[0] && pEdict->v.targetname && !stricmp(STRING(pEdict->v.targetname), s_Exits[e].Name))
				{
					s_Exits[e].pSignal = pEdict;
					s_Exits[e].Seen = pEdict->v.iuser4;
					break;
				}
	}
	for (int e = 0; e < s_nExits; e++)
	{
		exit_t &E = s_Exits[e];
		if (!E.pSignal || E.pSignal->free || E.pSignal->v.iuser4 == E.Seen)
			continue;
		E.Seen = E.pSignal->v.iuser4;
		Open(E, "the map");
	}
}

// Every frame, after death.cpp's and strike.cpp's
void MSTravel_Think()
{
	if (!MSHost_Adventure() || (!s_nExits && !s_Trip.Count))
		return;
	ArriveThink();
	if (!s_nExits)
		return;
	FiresThink();
	if (On())
		ExitsThink();
	TripThink();
	LightThink();
}

void MSTravel_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_State[idx], 0, sizeof(travelstate_t));
}

static void Cmd_Exits()
{
	static const char *s_Phases[] = {"nothing", "vote", "notice", "writing", "changing"};
	if (CMD_ARGC() >= 3 && MSProbe_Bots())
	{
		int idx = atoi(CMD_ARGV(2));
		if (!stricmp(CMD_ARGV(1), "vote") && idx >= 1 && idx <= MAXPLAYERS)
			Answer(idx, !stricmp(CMD_ARGV(3), "yes") ? 1 : 2);
		else if (!stricmp(CMD_ARGV(1), "open"))
			for (int e = 0; e < s_nExits; e++)
				if (!stricmp(s_Exits[e].Name, CMD_ARGV(2)))
					Open(s_Exits[e], "msscript_exits");
	}
	int Yes, No;
	char Count[64];
	CountText(Count, sizeof(Count), Yes, No);
	SERVER_PRINT(UTIL_VarArgs("msscript: exits %d, spots %d, now %s, players %d, yes %d, no %d\n", s_nExits, s_nSpots, s_Phases[s_Phase], Players(), Yes, No));
	for (int e = 0; e < s_nExits; e++)
	{
		const exit_t &E = s_Exits[e];
		int Lights = 0;
		for (int i = 0; i < MSTRAVEL_COLUMNS; i++)
			Lights += E.pLight[i] && !E.pLight[i]->free ? 1 : 0;
		SERVER_PRINT(UTIL_VarArgs("msscript:   exit <%s> to <%s> entrance <%s> title <%s> open=%d there=%d lit=%d lights=%d signal=%d box %.0f %.0f %.0f to %.0f %.0f %.0f\n", E.Name, E.Map, E.Entrance, E.Title,
			IsOpen(E) ? 1 : 0, E.There ? 1 : 0, E.Lit, Lights, E.pSignal ? 1 : 0, E.Mins[0], E.Mins[1], E.Mins[2], E.Maxs[0], E.Maxs[1], E.Maxs[2]));
	}
	for (int i = 0; i < s_Trip.Count; i++)
		SERVER_PRINT(UTIL_VarArgs("msscript:   traveller <%s> from %s placed=%d health=%.0f shield=%.0f\n", s_Trip.Riders[i].Id, s_Trip.FromMap, s_Trip.Riders[i].Placed ? 1 : 0, s_Trip.Riders[i].Health, s_Trip.Riders[i].Shield));
}

void MSTravel_Register()
{
	static struct
	{
		cvar_t *pCvar, **ppOut;
	} s_All[] = {{&s_CvOn, &s_pOn}, {&s_CvVote, &s_pVote}, {&s_CvShare, &s_pShare}, {&s_CvWait, &s_pWait}, {&s_CvNotice, &s_pNotice}, {&s_CvGlow, &s_pGlow}};
	for (int i = 0; i < 6; i++)
	{
		CVAR_REGISTER(s_All[i].pCvar);
		*s_All[i].ppOut = CVAR_GET_POINTER(s_All[i].pCvar->name);
	}
	REG_SVR_COMMAND("msscript_exits", Cmd_Exits);
}
