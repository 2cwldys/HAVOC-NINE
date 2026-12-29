// msscript: the language-test harness. A small fake engine (edicts, strings, files, messages, time) under the
// interpreter, with one player and one scripted monster, so the language tests run with no game:
//   msharness <script> [--time <seconds>] [--dir <scripts folder>]...
// <script> is spawned as a monster (as Classic's "trial spawn <script>"). Every text a script sends a player
// is printed as one line. Scripts are looked up in the --dir folders in order, as msscript/scripts/ is.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include <math.h>
#include <utility>
#include <stdio.h>
#include <stdlib.h>
#include <map>
#include <string>
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/classes.h"
#include "../character/shield.h" // the players' shield: --class, and --watch prints it
#include "../character/character.h" // --persisttest: the character's file and a central character's part
#include <direct.h>
#include "../plugin/selftest.h"	 // --selftest: the hit's numbers and the hit log's sentences (plugin/hitmath.h, hitline.h)
#include "shielding.h" // combat shielding: --shielding
CBaseEntity *MSHost_Entity(int idx);

void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);
void MSGlobalItemInit();
int MSHost_SpritesMade();
void MSFx_SetMessages(int Shake, int Fade, int TSFade);
void MSFx_Status();
extern int gmsgTextMsg;
static Vector V(const float *p) { return Vector(p[0], p[1], p[2]); }
static void AngleVectors(const Vector &a, float *f, float *r, float *u)
{
	float ay = a.y * (M_PI / 180), ap = a.x * (M_PI / 180), ar = a.z * (M_PI / 180);
	float sy = sin(ay), cy = cos(ay), sp = sin(ap), cp = cos(ap), sr = sin(ar), cr = cos(ar);
	if (f) { f[0] = cp * cy; f[1] = cp * sy; f[2] = -sp; }
	if (r) { r[0] = -sr * sp * cy + cr * sy; r[1] = -sr * sp * sy - cr * cy; r[2] = -sr * cp; }
	if (u) { u[0] = cr * sp * cy + sr * sy; u[1] = cr * sp * sy - sr * cy; u[2] = cr * cp; }
}

#define MAX_EDICTS 256
static edict_t s_Edicts[MAX_EDICTS];
static globalvars_t s_Globals;
static msstringlist s_Dirs;
static msstring s_GameDir; // --talk: where the files of a game's msscript folder are that are no scripts (stories.txt, stories/)
static bool s_Verbose;
int MSTalkTest_Run(CBasePlayer *pPlayer, const char *pszFile); // talktest.cpp

// Its own formatting: UTIL_VarArgs is the interpreter's buffer, often the very text being sent
static const char *Fmt(const char *fmt, ...)
{
	static char buf[1024];
	va_list a;
	va_start(a, fmt);
	vsnprintf(buf, sizeof(buf), fmt, a);
	va_end(a);
	return buf;
}

//
// Every engine function the harness does not provide stops the run, naming its slot in enginefuncs_t
//
template <int N> static int Unprovided()
{
	printf("HARNESS engine function %d is not provided\n", N);
	exit(3);
	return 0;
}
template <int... N> static void FillTraps(std::integer_sequence<int, N...>)
{
	void *traps[] = {(void *)&Unprovided<N>...};
	memcpy(&g_engfuncs, traps, sizeof(traps));
}

// Strings: an offset from gpGlobals->pStringBase, as the engine gives them; the base is an empty
// string, so that string 0 (a classname or netname never set) reads "" and not a NULL pointer
static const char s_StringBase[] = "";
static int AllocString(const char *s) { return (int)(_strdup(s) - s_StringBase); }
static const char *SzFromIndex(int i) { return s_StringBase + i; }

static void AlertMessage(ALERT_TYPE type, char *fmt, ...)
{
	va_list a;
	va_start(a, fmt);
	if (s_Verbose || type == at_error)
		vprintf(fmt, a);
	va_end(a);
}
static void ServerPrint(const char *s) { printf("%s", s); }
static float Time() { return gpGlobals->time; }

static int IndexOfEdict(const edict_t *e) { return e ? (int)(e - s_Edicts) : 0; }
static edict_t *PEntityOfEntIndex(int i) { return (i >= 0 && i < MAX_EDICTS) ? &s_Edicts[i] : NULL; }
static edict_t *PEntityOfEntOffset(int o) { return PEntityOfEntIndex(o); }
static int EntOffsetOfPEntity(const edict_t *e) { return IndexOfEdict(e); }
static entvars_t *GetVarsOfEnt(edict_t *e) { return &e->v; }
static edict_t *FindEntityByVars(entvars_t *pev) { return pev->pContainingEntity; }
static edict_t *CreateEntity()
{
	for (int i = gpGlobals->maxClients + 1; i < MAX_EDICTS; i++)
		if (s_Edicts[i].free)
		{
			edict_t *e = &s_Edicts[i];
			memset(&e->v, 0, sizeof(e->v));
			e->free = false;
			e->v.pContainingEntity = e;
			return e;
		}
	return NULL;
}
edict_t *MSHost_GameEntity() { return CreateEntity(); } // the harness has no game: any edict
// The plugin's names for Classic items (plugin/itemmodels.cpp) are not in the harness: the scripts' own names
bool MSItemModels_Text(const char *, const char **, const char **) { return false; }
const char *MSItemModels_Element(const char *) { return NULL; }
// The plugin's banners (plugin/statsheet.cpp) and its cloak (plugin/cloaksight.cpp) are not in the harness: no banner is shown, nobody is cloaked
bool MSNote_Banner(edict_t *, const char *, const char *, int, float, int) { return false; }
bool MSHost_Cloaked(entvars_t *) { return false; }
// Apollo RP's menu of the use key on an NPC (plugin/guards.cpp) is not in the harness: the use key is the NPC's own
bool MSCtx_NpcUsed(CMSMonster *, CBaseEntity *) { return false; }
// --shielding <points>: the player's combat shielding (0: none, but blows with a radius find him), counted here as the game's library counts it (reTS dlls/h9_shielding.cpp)
static float s_Shielding;
static bool s_ShieldingTest;
static float ShieldingPoints(edict_t *pPlayer) { return s_Shielding; }
static float ShieldingAbsorb(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (s_Shielding <= 0)
		return flDamage;
	float Before = s_Shielding, Taken = min(s_Shielding, flDamage);
	s_Shielding -= Taken;
	printf("HARNESS player's shielding takes %.1f of %.1f: %.1f -> %.1f%s\n", Taken, flDamage, Before, s_Shielding, s_Shielding <= 0 ? " (broken)" : "");
	return flDamage - Taken < 1 ? 0 : flDamage - Taken;
}
// The harness's player takes a monster's damage on its health, and says so
int MSHost_PlayerTakeDamage(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (pPlayer->v.health <= 0 || flDamage <= 0)
		return 0;
	flDamage = MSShielding_Take(pPlayer, pevInflictor, pevAttacker, flDamage, bitsDamageType); // combat shielding comes before all else
	if (flDamage <= 0)
		return 1;
	if (msshield_t *pShield = MSShield_Of((CBasePlayer *)MSHost_Entity(IndexOfEdict(pPlayer)))) // the shield first (shield.h)
	{
		float Before = pShield->Points, Blow = flDamage;
		flDamage = MSShield_Absorb((CBasePlayer *)MSHost_Entity(IndexOfEdict(pPlayer)), flDamage);
		printf("HARNESS player's shield takes %.1f of %.1f: %.0f -> %.0f%s\n", Blow - flDamage, Blow, Before, pShield->Points, pShield->Broken ? " (broken)" : "");
		if (flDamage <= 0)
			return 1;
	}
	pPlayer->v.health -= flDamage;
	if (pPlayer->v.health <= 0)
		pPlayer->v.deadflag = DEAD_DEAD;
	printf("HARNESS player hit for %.1f by %s: hp %.0f%s\n", flDamage, pevAttacker && pevAttacker->netname ? STRING(pevAttacker->netname) : "?",
		pPlayer->v.health, pPlayer->v.health <= 0 ? " (dead)" : "");
	return 1;
}
static void RemoveEntity(edict_t *e) { e->free = true; }
static edict_t *FindEntityByString(edict_t *start, const char *field, const char *value)
{
	for (int i = start ? IndexOfEdict(start) + 1 : 0; i < MAX_EDICTS; i++)
	{
		edict_t *e = &s_Edicts[i];
		if (e->free)
			continue;
		string_t s = !strcmp(field, "classname") ? e->v.classname : !strcmp(field, "targetname") ? e->v.targetname : !strcmp(field, "target") ? e->v.target : 0;
		if (s && !strcmp(STRING(s), value))
			return e;
	}
	return NULL;
}

static int s_Models, s_Sounds;
static int PrecacheModel(char *s)
{
	if (s_Verbose)
		printf("HARNESS precache %s\n", s);
	return ++s_Models;
}
static int PrecacheSound(char *s)
{
	if (s_Verbose)
		printf("HARNESS precache %s\n", s);
	return ++s_Sounds;
}
static int ModelIndex(const char *m) { return 1; }
static int ModelFrames(int i) { return 20; } // what xflare1.spr has
static void SetModel(edict_t *e, const char *m)
{
	e->v.model = AllocString(m);
	e->v.modelindex = 1;
}
// An entity's box in the world, as the engine's SV_LinkEdict gives it
static void Link(edict_t *e)
{
	e->v.absmin = e->v.origin + e->v.mins - Vector(1, 1, 1);
	e->v.absmax = e->v.origin + e->v.maxs + Vector(1, 1, 1);
}
static void SetSize(edict_t *e, const float *mins, const float *maxs)
{
	e->v.mins = V(mins);
	e->v.maxs = V(maxs);
	e->v.size = e->v.maxs - e->v.mins;
	Link(e);
}
static void SetOrigin(edict_t *e, const float *o)
{
	e->v.origin = V(o);
	Link(e);
}
// --models <folder>: a monster's .mdl read from there, so that it has its sequences and the animation events
// its attacks come from; without the folder, no model data (as before)
static msstringlist s_ModelDirs;
static void *GetModelPtr(edict_t *e)
{
	static std::map<std::string, void *> s_Loaded;
	if (!e || !e->v.model || !STRING(e->v.model)[0])
		return NULL;
	std::string Name = STRING(e->v.model);
	auto it = s_Loaded.find(Name);
	if (it != s_Loaded.end())
		return it->second;
	void *pData = NULL;
	for (int d = 0; d < s_ModelDirs.size() && !pData; d++)
	{
		std::string Path = std::string(s_ModelDirs[d].c_str()) + "/" + Name;
		if (FILE *f = fopen(Path.c_str(), "rb"))
		{
			fseek(f, 0, SEEK_END);
			long Size = ftell(f);
			fseek(f, 0, SEEK_SET);
			pData = malloc(Size);
			if (fread(pData, 1, Size, f) != (size_t)Size)
				free(pData), pData = NULL;
			fclose(f);
		}
	}
	if (s_Verbose || !pData)
		printf("HARNESS model %s %s\n", Name.c_str(), pData ? "loaded" : "not found");
	return s_Loaded[Name] = pData;
}
// --sounds: each sound as a client gets it, how far it carries (1000 units over its attenuation; "map": attenuation 0) and how
// far from the player it is
static bool s_TellSounds;
static void Heard(edict_t *e, int ch, const char *s, float vol, float att, int fl, int pitch, edict_t *pTo)
{
	if (!s_TellSounds || !e)
		return;
	Vector Middle = e->v.origin + (e->v.mins + e->v.maxs) * 0.5f;
	printf("HARNESS heard %.1f %s #%d channel %d volume %.2f reach %s at %.0f to %s%s\n", gpGlobals->time - 1.0f, s, IndexOfEdict(e), ch, vol,
		att > 0 ? Fmt("%.0f", 1000.0f / att) : "map", (Middle - s_Edicts[1].v.origin - s_Edicts[1].v.view_ofs).Length(), pTo ? "him" : "all",
		(fl & (1 << 5)) ? " stop" : (fl & (1 << 6)) ? " volume" : (fl & (1 << 10)) ? " once" : "");
}
static void EmitSound(edict_t *e, int ch, const char *s, float vol, float att, int fl, int pitch)
{
	printf("HARNESS sound %s\n", s);
	Heard(e, ch, s, vol, att, fl, pitch, NULL);
}
// One player's own sound (host/sounds.cpp ToListeners): always told, as it is what a client would hear
static void BuildSoundMsg(edict_t *e, int ch, const char *s, float vol, float att, int fl, int pitch, int, int, const float *, edict_t *pTo)
{
	printf("HARNESS sound %s\n", s);
	Heard(e, ch, s, vol, att, fl, pitch, pTo);
}
static void EmitAmbientSound(edict_t *e, float *pos, const char *s, float vol, float att, int fl, int pitch) { EmitSound(e, 0, s, vol, att, fl, pitch); }
// A line stops at the first solid entity's box in its way (origin + mins..maxs), unless told to ignore monsters:
// enough for a monster's swing to land on the player
static float s_WallAt; // --wall <units>: an endless wall that far ahead of where the player starts
static bool s_Still;   // --still: monsters stay where they are
static void TraceLine(const float *v1, const float *v2, int fNoMonsters, edict_t *skip, TraceResult *tr)
{
	memset(tr, 0, sizeof(*tr));
	tr->flFraction = 1.0f;
	tr->vecEndPos = V(v2);
	tr->fInOpen = 1;
	Vector Start = V(v1), Delta = V(v2) - Start;
	if (s_WallAt && (Start.x < s_WallAt) != (Start.x + Delta.x < s_WallAt))
	{
		tr->flFraction = (s_WallAt - Start.x) / Delta.x;
		tr->vecEndPos = Start + Delta * tr->flFraction;
		tr->pHit = &s_Edicts[0];
	}
	if (fNoMonsters & 1) // ignore_monsters, with or without ignore_glass (0x100)
		return;
	for (int i = 1; i < MAX_EDICTS; i++)
	{
		edict_t *e = &s_Edicts[i];
		if (e->free || e == skip || e->v.solid == SOLID_NOT || e->v.solid == SOLID_TRIGGER || (skip && e->v.owner == skip) || (e->v.maxs - e->v.mins).Length() == 0)
			continue;
		Vector Min = e->v.origin + e->v.mins, Max = e->v.origin + e->v.maxs;
		float tIn = 0, tOut = 1;
		bool Miss = false;
		for (int a = 0; a < 3 && !Miss; a++)
		{
			if (fabs(Delta[a]) < 1e-6f)
				Miss = Start[a] < Min[a] || Start[a] > Max[a];
			else
			{
				float t1 = (Min[a] - Start[a]) / Delta[a], t2 = (Max[a] - Start[a]) / Delta[a];
				if (t1 > t2)
					std::swap(t1, t2);
				tIn = t1 > tIn ? t1 : tIn;
				tOut = t2 < tOut ? t2 : tOut;
				Miss = tIn > tOut;
			}
		}
		if (!Miss && tIn < tr->flFraction)
		{
			tr->flFraction = tIn;
			tr->vecEndPos = Start + Delta * tIn;
			tr->pHit = e;
			tr->iHitgroup = 0;
		}
	}
}
static int PointContents(const float *v) { return CONTENTS_EMPTY; }
// The world is an empty plane at height 0: a hull moves freely, entities are found by distance alone
static void TraceHull(const float *v1, const float *v2, int fNoMonsters, int hull, edict_t *skip, TraceResult *tr) { TraceLine(v1, v2, fNoMonsters, skip, tr); }
static edict_t *FindEntityInSphere(edict_t *start, const float *org, float rad)
{
	for (int i = start ? IndexOfEdict(start) + 1 : 1; i < MAX_EDICTS; i++)
	{
		edict_t *e = &s_Edicts[i];
		if (!e->free && (e->v.origin - V(org)).Length() <= rad)
			return e;
	}
	return NULL;
}
static int DropToFloor(edict_t *e) { e->v.origin.z = 0; e->v.flags |= FL_ONGROUND; return 1; }
static int WalkMove(edict_t *e, float yaw, float dist, int mode)
{
	if (s_Still)
		return 1;
	float r = yaw * (M_PI / 180);
	e->v.origin = e->v.origin + Vector(cos(r) * dist, sin(r) * dist, 0);
	return 1;
}
static int DecalIndex(const char *name) { return 1; }
static int TraceMonsterHull(edict_t *e, const float *v1, const float *v2, int fNoMonsters, edict_t *skip, TraceResult *tr) { TraceLine(v1, v2, fNoMonsters, skip, tr); return 0; }
static void TraceToss(edict_t *e, edict_t *ignore, TraceResult *tr) { TraceLine(e->v.origin, e->v.origin, 0, ignore, tr); }
static const char *TraceTexture(edict_t *e, const float *v1, const float *v2) { return NULL; }
static float VecToYaw(const float *v) { return (v[0] == 0 && v[1] == 0) ? 0 : float(atan2(v[1], v[0]) * 180 / M_PI); }
static void MoveToOrigin(edict_t *e, const float *goal, float dist, int type)
{
	if (s_Still)
		return;
	Vector d = V(goal) - e->v.origin;
	d.z = 0;
	if (d.Length() > dist)
		d = d.Normalize() * dist;
	e->v.origin = e->v.origin + d;
}
static void ChangeYaw(edict_t *e) { e->v.angles.y = e->v.ideal_yaw; }
static void VecToAngles(const float *v, float *out)
{
	out[0] = (v[0] == 0 && v[1] == 0) ? (v[2] > 0 ? 90.f : 270.f) : float(atan2(v[2], sqrt(v[0] * v[0] + v[1] * v[1])) * 180 / M_PI);
	out[1] = VecToYaw(v);
	out[2] = 0;
}
static int GetEntityIllum(edict_t *e) { return 128; }
static void ServerCommand(char *s) { printf("HARNESS servercmd %s", s); }
static void GetBonePosition(const edict_t *e, int bone, float *o, float *a) { V(e->v.origin).CopyToArray(o); }
static void GetAttachment(const edict_t *e, int at, float *o, float *a) { V(e->v.origin).CopyToArray(o); }
static void MakeVectors(const float *a) { AngleVectors(V(a), gpGlobals->v_forward, gpGlobals->v_right, gpGlobals->v_up); }
static void AngleVectorsE(const float *a, float *f, float *r, float *u) { AngleVectors(V(a), f, r, u); }
static long RandomLong(long lo, long hi) { return lo + (hi > lo ? rand() % (hi - lo + 1) : 0); }
static float RandomFloat(float lo, float hi) { return lo + (hi - lo) * (rand() / (float)RAND_MAX); }
static void GetGameDir(char *out) { strcpy(out, "."); }
static const char *GetPlayerAuthId(edict_t *e) { return "HARNESS_PLAYER"; }
static int IsDedicated() { return 1; }
static int NumberOfEntities()
{
	int n = 0;
	for (int i = 0; i < MAX_EDICTS; i++)
		n += !s_Edicts[i].free;
	return n;
}
static const char *GetInfoKeyBuffer(edict_t *e) { return ""; }
static const char *InfoKeyValue(const char *buf, const char *key) { return ""; }

// Cvars: the ones the interpreter registers; any other reads as zero or empty
static mslist<cvar_t *> s_Cvars;
static cvar_t *CVarGetPointer(const char *n)
{
	for (int i = 0; i < s_Cvars.size(); i++)
		if (!stricmp(s_Cvars[i]->name, n))
			return s_Cvars[i];
	return NULL;
}
static void CVarRegister(cvar_t *c)
{
	c->value = atof(c->string);
	s_Cvars.add(c);
}
static float CVarGetFloat(const char *n) { cvar_t *c = CVarGetPointer(n); return c ? c->value : 0; }
static const char *CVarGetString(const char *n) { cvar_t *c = CVarGetPointer(n); return c ? c->string : ""; }
static void CVarSetFloat(const char *n, float v) { cvar_t *c = CVarGetPointer(n); if (c) { c->value = v; c->string = _strdup(Fmt("%g", v)); } }
static void CVarSetString(const char *n, const char *v) { cvar_t *c = CVarGetPointer(n); if (c) { c->string = _strdup(v); c->value = atof(v); } }

// Files: msscript/scripts/<name> from the --dir folders, sound/<name> from the --wavs folders (how long a sound is, whether it loops)
static msstringlist s_WavDirs;
static byte *LoadFileForMe(char *path, int *len)
{
	bool wav = !strncmp(path, "sound/", 6);
	const char *prefix = wav ? "sound/" : "msscript/scripts/";
	msstringlist &dirs = wav ? s_WavDirs : s_Dirs;
	bool other = strncmp(path, prefix, strlen(prefix)) != 0;
	if (other && (!s_GameDir.len() || strncmp(path, "msscript/", 9)))
		return NULL;
	for (int d = 0; d < (other ? 1 : dirs.size()); d++)
	{
		msstring full = other ? s_GameDir + "/" + (path + 9) : dirs[d] + "/" + (path + strlen(prefix));
		FILE *f = fopen(full.c_str(), "rb");
		if (!f)
			continue;
		fseek(f, 0, SEEK_END);
		int n = ftell(f);
		fseek(f, 0, SEEK_SET);
		byte *data = (byte *)malloc(n + 1);
		fread(data, 1, n, f);
		data[n] = 0;
		fclose(f);
		if (len)
			*len = n;
		if (s_Verbose && !wav)
			printf("HARNESS script %s\n", path + strlen(prefix)); // what a package must carry (tools/package.mjs)
		return data;
	}
	return NULL;
}
static void FreeFile(void *p) { free(p); }

// Messages: a TextMsg is printed as a player would read it; a temp entity as its values ("HARNESS te ...")
static int s_MsgType, s_MsgDest;
static int s_MsgArg;
static msstring s_MsgText, s_MsgValues;
static void MessageBegin(int dest, int type, const float *origin, edict_t *ed)
{
	s_MsgType = type;
	s_MsgArg = 0;
	s_MsgText = "";
	s_MsgValues = "";
}
static void WriteByte(int b)
{
	if (s_MsgArg++ == 0)
		s_MsgDest = b;
	s_MsgValues += Fmt(" %i", b);
}
static void WriteString(const char *s)
{
	if (s_MsgType == gmsgTextMsg && s_MsgArg++ == 1)
		s_MsgText = s;
	s_MsgValues += Fmt(" \"%s\"", s);
}
static void WriteNumber(int n) { s_MsgArg++; s_MsgValues += Fmt(" %i", n); }
static void WriteCoord(float f) { s_MsgArg++; s_MsgValues += Fmt(" %.0f", f); }
// The user messages the effects send (host/effects.cpp), by the numbers the harness gives them
#define HARNESS_MSG_SHAKE 78
#define HARNESS_MSG_FADE 79
#define HARNESS_MSG_TSFADE 80
static void MessageEnd()
{
	if (s_MsgType == SVC_TEMPENTITY)
		printf("HARNESS te%s\n", s_MsgValues.c_str());
	if (s_MsgType == HARNESS_MSG_SHAKE || s_MsgType == HARNESS_MSG_FADE || s_MsgType == HARNESS_MSG_TSFADE)
		printf("HARNESS %.1fs msg %s%s\n", gpGlobals->time - 1.0f, s_MsgType == HARNESS_MSG_SHAKE ? "ScreenShake" : s_MsgType == HARNESS_MSG_FADE ? "ScreenFade" : "TSFade", s_MsgValues.c_str());
	if (s_MsgType != gmsgTextMsg)
		return;
	msstring t = s_MsgText;
	while (t.len() && (t[t.len() - 1] == '\n' || t[t.len() - 1] == '\r'))
		t = t.substr(0, t.len() - 1);
	printf("%s\n", t.c_str());
}

static void SetupEngine()
{
	FillTraps(std::make_integer_sequence<int, sizeof(enginefuncs_t) / sizeof(void *)>());
	enginefuncs_t &e = g_engfuncs;
	e.pfnPrecacheModel = PrecacheModel;
	e.pfnPrecacheSound = PrecacheSound;
	e.pfnSetModel = SetModel;
	e.pfnModelIndex = ModelIndex;
	e.pfnModelFrames = ModelFrames;
	e.pfnSetSize = SetSize;
	e.pfnSetOrigin = SetOrigin;
	e.pfnFindEntityByString = FindEntityByString;
	e.pfnMakeVectors = MakeVectors;
	e.pfnAngleVectors = AngleVectorsE;
	e.pfnCreateEntity = CreateEntity;
	e.pfnRemoveEntity = RemoveEntity;
	e.pfnEmitSound = (decltype(e.pfnEmitSound))EmitSound;
	e.pfnEmitAmbientSound = (decltype(e.pfnEmitAmbientSound))EmitAmbientSound;
	e.pfnBuildSoundMsg = (decltype(e.pfnBuildSoundMsg))BuildSoundMsg;
	e.pfnTraceLine = TraceLine;
	e.pfnPointContents = PointContents;
	e.pfnTraceHull = TraceHull;
	e.pfnFindEntityInSphere = FindEntityInSphere;
	e.pfnDropToFloor = DropToFloor;
	e.pfnWalkMove = WalkMove;
	e.pfnDecalIndex = DecalIndex;
	e.pfnTraceMonsterHull = TraceMonsterHull;
	e.pfnTraceToss = TraceToss;
	e.pfnTraceTexture = TraceTexture;
	e.pfnVecToYaw = VecToYaw;
	e.pfnMoveToOrigin = MoveToOrigin;
	e.pfnChangeYaw = ChangeYaw;
	e.pfnVecToAngles = VecToAngles;
	e.pfnGetEntityIllum = GetEntityIllum;
	e.pfnServerCommand = ServerCommand;
	e.pfnGetBonePosition = GetBonePosition;
	e.pfnGetAttachment = GetAttachment;
	e.pfnServerPrint = ServerPrint;
	e.pfnAlertMessage = AlertMessage;
	e.pfnTime = Time;
	e.pfnIndexOfEdict = IndexOfEdict;
	e.pfnPEntityOfEntIndex = PEntityOfEntIndex;
	e.pfnPEntityOfEntOffset = PEntityOfEntOffset;
	e.pfnEntOffsetOfPEntity = EntOffsetOfPEntity;
	e.pfnGetVarsOfEnt = GetVarsOfEnt;
	e.pfnFindEntityByVars = FindEntityByVars;
	e.pfnGetModelPtr = GetModelPtr;
	e.pfnAllocString = AllocString;
	e.pfnSzFromIndex = SzFromIndex;
	e.pfnRandomLong = (decltype(e.pfnRandomLong))RandomLong;
	e.pfnRandomFloat = RandomFloat;
	e.pfnGetGameDir = GetGameDir;
	e.pfnGetPlayerAuthId = GetPlayerAuthId;
	e.pfnGetInfoKeyBuffer = (decltype(e.pfnGetInfoKeyBuffer))GetInfoKeyBuffer;
	e.pfnInfoKeyValue = (decltype(e.pfnInfoKeyValue))InfoKeyValue;
	e.pfnCVarGetFloat = CVarGetFloat;
	e.pfnCVarGetString = CVarGetString;
	e.pfnIsDedicatedServer = IsDedicated; // a dedicated server: characters by the auth id
	e.pfnNumberOfEntities = NumberOfEntities;
	e.pfnCVarSetFloat = CVarSetFloat;
	e.pfnCVarSetString = CVarSetString;
	e.pfnCVarRegister = CVarRegister;
	e.pfnCVarGetPointer = CVarGetPointer;
	e.pfnLoadFileForMe = LoadFileForMe;
	e.pfnFreeFile = FreeFile;
	e.pfnMessageBegin = MessageBegin;
	e.pfnMessageEnd = MessageEnd;
	e.pfnWriteByte = WriteByte;
	e.pfnWriteChar = WriteByte;
	e.pfnWriteShort = WriteNumber;
	e.pfnWriteLong = WriteNumber;
	e.pfnWriteAngle = WriteCoord;
	e.pfnWriteCoord = WriteCoord;
	e.pfnWriteString = WriteString;
	e.pfnWriteEntity = WriteNumber;

	gpGlobals = &s_Globals;
	s_Globals.pStringBase = s_StringBase;
	gpGlobals->maxClients = 1;
	gpGlobals->maxEntities = MAX_EDICTS;
	gpGlobals->time = 1.0f;
	gpGlobals->mapname = AllocString("harness");
	gmsgTextMsg = 77;
	MSFx_SetMessages(HARNESS_MSG_SHAKE, HARNESS_MSG_FADE, HARNESS_MSG_TSFADE);
	for (int i = 0; i < MAX_EDICTS; i++)
	{
		s_Edicts[i].free = true;
		s_Edicts[i].v.pContainingEntity = &s_Edicts[i];
	}
	s_Edicts[0].free = false; // the world
}

// A crash prints where it happened, as addresses in the exe for llvm-symbolizer (llvm-symbolizer --obj=build/msharness.exe 0x400000+offset)
static LONG WINAPI OnCrash(EXCEPTION_POINTERS *p)
{
	size_t base = (size_t)GetModuleHandleA(NULL);
	printf("HARNESS crash 0x%08lx at exe+0x%x\n", p->ExceptionRecord->ExceptionCode, (unsigned)((size_t)p->ExceptionRecord->ExceptionAddress - base));
	DWORD *ebp = (DWORD *)p->ContextRecord->Ebp;
	for (int i = 0; i < 24 && ebp && !IsBadReadPtr(ebp, 8); i++, ebp = (DWORD *)ebp[0])
		printf("HARNESS frame exe+0x%x\n",(unsigned)(ebp[1] - base));
	exit(4);
	return EXCEPTION_EXECUTE_HANDLER;
}

// A run that has not ended after this many seconds of the wall clock is stuck: where the main thread is goes out as
// a crash does (frames for llvm-symbolizer). Written past the C library: the thread stopped here may hold stdout's lock
static HANDLE s_MainThread;
static void WatchdogSay(const char *pszFormat, unsigned Address)
{
	char Line[64];
	DWORD Written;
	wsprintfA(Line, pszFormat, Address);
	WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), Line, lstrlenA(Line), &Written, NULL);
}
static DWORD WINAPI Watchdog(void *pSeconds)
{
	float &Seconds = *(float *)pSeconds; // --time raises it once the arguments are read
	for (float Run = 0; Run < Seconds; Run += 1)
		Sleep(1000);
	SuspendThread(s_MainThread);
	CONTEXT ctx = {};
	ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
	GetThreadContext(s_MainThread, &ctx);
	size_t base = (size_t)GetModuleHandleA(NULL);
	WatchdogSay("\nHARNESS stuck at exe+0x%x\n", (unsigned)(ctx.Eip - base));
	DWORD *ebp = (DWORD *)ctx.Ebp;
	for (int i = 0; i < 24 && ebp && !IsBadReadPtr(ebp, 8); i++, ebp = (DWORD *)ebp[0])
		WatchdogSay("HARNESS frame exe+0x%x\n", (unsigned)(ebp[1] - base));
	TerminateProcess(GetCurrentProcess(), 5);
	return 0;
}

// What the player carries: each cell that holds something, as the window would show it
static void PrintInventory(CBasePlayer *pPlayer, const char *pszWhen)
{
	printf("HARNESS inventory %s:", pszWhen);
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count)
		{
			const msitemkind_t *pKind = MSItem_Kind(pPlayer->m_Inventory[i].Kind);
		{
			msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
			printf(" [%d] %s x%d (%s, stack %d", i, pPlayer->m_Inventory[i].Kind.c_str(), pPlayer->m_Inventory[i].Count, k ? (const char *)k->Name : "?", k ? k->Stack : 0);
			if (k && k->Type == MSITEM_WEAPON)
			{
				printf(", weapon: %s %s %.0f", k->Skill.c_str(), k->DamageType.c_str(), k->Damage);
				if (k->LevelReq > 0) // BASE_LEVEL_REQ, which the description tells (inventory.cpp)
					printf(", level %d \"%s\"", k->LevelReq, k->Desc.c_str());
			}
			else if (k && k->Type == MSITEM_ARMOR)
				printf(", armour %.0f%%", k->Protection);
			else if (k && k->Type == MSITEM_DRINK)
				printf(", drink: %s %.1f", k->DrinkType.c_str(), k->DrinkAmount);
			if (k)
				printf(", world %s body %d", k->WorldModel.c_str(), k->WorldBody);
			if (pPlayer->m_Inventory[i].Roll) // rolled gear (rolls.h): the roll, its tier and rating
				printf(", roll 0x%08x %s: %s", pPlayer->m_Inventory[i].Roll, MSRoll_Name(pKind, pPlayer->m_Inventory[i].Roll).c_str(), MSRoll_Desc(pKind, pPlayer->m_Inventory[i].Roll).c_str());
			printf(")%s%s", MSInv_SlotOf(pPlayer, i) >= 0 ? " WIELDED" : "", i == pPlayer->m_WornCell ? " WORN" : "");
		}
		}
	printf("\n");
}

// --takedmg: what each living monster's takedmg makes of each kind of damage (CMSMonster::TakeDmgFactor)
static void PrintTakeDmg()
{
	for (int i = 2; i < MAX_EDICTS; i++)
	{
		CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(&s_Edicts[i]);
		if (s_Edicts[i].free || !pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive())
			continue;
		static const char *const Types[] = {"pierce", "slash", "blunt", "lightning", "fire", "poison", "cold", "holy", "generic"};
		printf("HARNESS takedmg %s", pEnt->DisplayName());
		for (int t = 0; t < (int)(sizeof(Types) / sizeof(Types[0])); t++)
			printf(" %s %.2f", Types[t], ((CMSMonster *)pEnt)->TakeDmgFactor(Types[t]));
		printf("\n");
	}
}

// --hit: the player's weapon hits every living monster for 100, as the plugin's TS hit does (plugin/tsgame.cpp,
// Hook_TraceAttack): the kind of damage is the item's element for that hit (MSItem_HitType), else the TS bits' own,
// and CMSMonster::TraceAttack weighs it by the monster's takedmg. Spec: "<seconds> <item> <bullet|blast|slash|club>"
void ClearMultiDamage(void);
void ApplyMultiDamage(entvars_t *pevInflictor, entvars_t *pevAttacker);
extern Vector g_vecAttackDir;
static void HarnessHit(CBasePlayer *pPlayer, msstring &Spec)
{
	msstringlist Parts;
	TokenizeString(Spec, Parts, " ");
	if (Parts.size() < 3)
		return;
	msstring &How = Parts[2];
	int Bits = How == "bullet" ? DMG_BULLET : How == "blast" ? DMG_BLAST : How == "slash" ? DMG_SLASH : How == "club" ? DMG_CLUB : 0;
	const char *pszElement = MSItem_HitType(MSItem_Kind(Parts[1]), Bits);
	const char *pszType = pszElement ? pszElement : (Bits & DMG_BULLET) ? "pierce" : (Bits & DMG_SLASH) ? "slash" : (Bits & (DMG_CLUB | DMG_BLAST)) ? "blunt" : "generic";
	for (int i = 2; i < MAX_EDICTS; i++)
	{
		CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(&s_Edicts[i]);
		if (s_Edicts[i].free || !pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive())
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		damage_t Damage;
		Damage.pAttacker = Damage.pInflictor = pPlayer;
		Damage.vecEnd = pMonster->pev->origin;
		Damage.vecSrc = pPlayer->pev->origin;
		Damage.flOriginalDamage = Damage.flDamage = 100;
		Damage.iDamageType = Bits;
		Damage.sDamageType = pszType;
		Damage.AccuracyRoll = 100;
		Damage.flHitPercentage = 100;
		Damage.AttackHit = true;
		Damage.ExpStat = Damage.ExpProp = -1;
		Damage.outTraceResult.vecEndPos = pMonster->pev->origin;
		Damage.outTraceResult.pHit = pMonster->edict();
		g_vecAttackDir = (pMonster->pev->origin - pPlayer->pev->origin).Normalize();
		float HPBefore = pMonster->pev->health;
		ClearMultiDamage();
		float Dealt = pMonster->TraceAttack(Damage);
		ApplyMultiDamage(pPlayer->pev, pPlayer->pev);
		printf("HARNESS hit %s with %s (%s, %s) for 100: dealt %.0f, hp %.0f -> %.0f\n", pMonster->DisplayName(), Parts[1].c_str(), How.c_str(), pszType, Dealt, HPBefore,
			pMonster->pev->health);
	}
}

// --selftest: the plugin's hit numbers and hit log sentences, checked with no game (test/hitmath.mjs)
static int s_SelfPass, s_SelfFail;
static void SelfCheck(bool Ok, const char *pszWhat)
{
	printf("%s %s\n", Ok ? "PASS" : "FAIL", pszWhat);
	(Ok ? s_SelfPass : s_SelfFail)++;
}

// --persisttest: what a character has equipped comes back with it (docs: HAVOC 9's ARP_INVENTORY.txt, section 12): the weapons in their slots and the
// armour worn, through its own file, through a central character's part, and through a load before Apollo RP's items are there (MSInv_DropShared keeps
// what was equipped among them for gearshare.cpp's join). test/persist.mjs runs it in a folder of its own: the files go to ./msscript
static int s_PersistPass, s_PersistFail;
static void PersistCheck(bool Ok, const char *pszWhat)
{
	printf("%s %s\n", Ok ? "PASS" : "FAIL", pszWhat);
	(Ok ? s_PersistPass : s_PersistFail)++;
}
static int CellOfKind(CBasePlayer *pPlayer, const char *pszKind)
{
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0 && !stricmp(pPlayer->m_Inventory[i].Kind.c_str(), pszKind))
			return i;
	return -1;
}
static const char *KindAt(CBasePlayer *pPlayer, int Cell)
{
	return Cell >= 0 && Cell < pPlayer->m_Inventory.size() && pPlayer->m_Inventory[Cell].Count > 0 ? pPlayer->m_Inventory[Cell].Kind.c_str() : "";
}
// a rolled AK-47 in its slot, a katana in the melee slot, the leather vest worn, ammunition carried; all of it Apollo RP's (Shared), as with arp_h9_gear 1
static unsigned Kit(CBasePlayer *pPlayer)
{
	MSInv_New(pPlayer);
	const msitemkind_t *pAK = MSItem_Kind("gun_ak47");
	unsigned Roll = MSRoll_New(pAK, 100, MSTIER_FINE);
	int AK = MSInv_GiveRolled(pPlayer, "gun_ak47", Roll, 0x31); // wear 3, a silencer
	MSInv_Give(pPlayer, "blade_katana", 1);
	MSInv_Give(pPlayer, "armor_leather", 1);
	MSInv_Give(pPlayer, "ammo_special", 20);
	pPlayer->m_SlotCell[MSItem_Slot(pAK)] = AK;
	pPlayer->m_SlotCell[MSSLOT_MELEE] = CellOfKind(pPlayer, "blade_katana");
	pPlayer->m_WornCell = CellOfKind(pPlayer, "armor_leather");
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		pPlayer->m_Inventory[i].Shared = pPlayer->m_Inventory[i].Count;
	return Roll;
}
static void CheckKit(CBasePlayer *pPlayer, unsigned Roll, const char *pszWhen)
{
	char What[256];
	int Slot = MSItem_Slot(MSItem_Kind("gun_ak47"));
	int AK = pPlayer->m_SlotCell[Slot];
	_snprintf(What, sizeof(What), "%s: the AK-47 is in its slot (%s), with its roll and state", pszWhen, KindAt(pPlayer, AK));
	PersistCheck(!stricmp(KindAt(pPlayer, AK), "gun_ak47") && MSInv_Roll(pPlayer, AK) == Roll && MSInv_State(pPlayer, AK) == 0x31, What);
	_snprintf(What, sizeof(What), "%s: the katana is in the melee slot (%s)", pszWhen, KindAt(pPlayer, pPlayer->m_SlotCell[MSSLOT_MELEE]));
	PersistCheck(!stricmp(KindAt(pPlayer, pPlayer->m_SlotCell[MSSLOT_MELEE]), "blade_katana"), What);
	_snprintf(What, sizeof(What), "%s: the leather vest is worn (%s)", pszWhen, KindAt(pPlayer, pPlayer->m_WornCell));
	PersistCheck(!stricmp(KindAt(pPlayer, pPlayer->m_WornCell), "armor_leather"), What);
	int Ammo = CellOfKind(pPlayer, "ammo_special");
	_snprintf(What, sizeof(What), "%s: the ammunition is carried, not equipped", pszWhen);
	PersistCheck(Ammo >= 0 && !MSInv_Equipped(pPlayer, Ammo), What);
}
// The part CentralSave wrote (p<player>.txt) as ARP_H9Central hands it back (p<player>.in): the base64 lines after the six of the summary, to "end"
static bool CentralBack(int idx)
{
	char szTxt[64], szIn[64], Line[1200];
	_snprintf(szTxt, sizeof(szTxt), "./msscript/central/p%d.txt", idx);
	_snprintf(szIn, sizeof(szIn), "./msscript/central/p%d.in", idx);
	FILE *f = fopen(szTxt, "rt"), *o = f ? fopen(szIn, "wt") : NULL;
	if (!o)
	{
		if (f)
			fclose(f);
		return false;
	}
	int n = 0, Lines = 0;
	while (fgets(Line, sizeof(Line), f))
	{
		if (n++ < 6)
			continue;
		if (!strncmp(Line, "end", 3))
			break;
		fputs(Line, o);
		Lines++;
	}
	fclose(f);
	fclose(o);
	return Lines > 0;
}
static int PersistTest()
{
	CVarSetString("msscript_mode", "adventure");
	MSHost_MapStart("harness");
	edict_t *pEdict = &s_Edicts[1];
	pEdict->free = false;
	pEdict->v.flags = FL_CLIENT | FL_ONGROUND;
	pEdict->v.classname = AllocString("player");
	pEdict->v.netname = AllocString("Harness");
	pEdict->v.health = 100;
	CBasePlayer *pPlayer = MSHost_PlayerJoined(pEdict);
	PersistCheck(pPlayer && pPlayer->m_CharacterState == CHARSTATE_LOADED, "the player has a character of the server's own");
	if (!pPlayer)
		return 1;
	int idx = pPlayer->entindex();

	// what is equipped, as SaveThink (equip.cpp) compares it: by place, kind and roll
	unsigned Roll = Kit(pPlayer);
	CheckKit(pPlayer, Roll, "equipped");
	msstring Sig = MSInv_EquipSig(pPlayer);
	PersistCheck(Sig.contains("gun_ak47#") && Sig.contains("blade_katana#0") && Sig.contains(UTIL_VarArgs("%d=armor_leather#0", MSSLOTS)), "the signature names the three");
	int AK = pPlayer->m_SlotCell[MSItem_Slot(MSItem_Kind("gun_ak47"))];
	pPlayer->m_Inventory[AK].State = 0x51; // worn further: the same equipment
	PersistCheck(MSInv_EquipSig(pPlayer) == Sig.c_str(), "wear does not change the signature");
	pPlayer->m_Inventory[AK].State = 0x31;
	int Vest = pPlayer->m_WornCell;
	pPlayer->m_WornCell = -1;
	PersistCheck(!(MSInv_EquipSig(pPlayer) == Sig.c_str()), "the armour taken off changes it");
	pPlayer->m_WornCell = Vest;

	// its own file: saved, let go, loaded
	MSHost_CharacterSave(pPlayer);
	MSChar_Unload(pPlayer);
	PersistCheck(pPlayer->m_WornCell < 0 && pPlayer->m_SlotCell[MSSLOT_MELEE] < 0, "let go: nothing equipped");
	PersistCheck(MSChar_LoadSlot(pPlayer, 0), "the character's file is loaded again");
	CheckKit(pPlayer, Roll, "its own file");
	// moved about in the window and tidied: what is equipped follows its item
	msstring Why;
	MSInv_Move(pPlayer, pPlayer->m_WornCell, 20, Why);
	MSInv_Tidy(pPlayer);
	CheckKit(pPlayer, Roll, "moved and tidied");

	// a central character: its part written (CentralSave), handed back and loaded, with Apollo RP's items there (g_MSGearOn)
	mscharcentral_t *pCentral = MSChar_CentralBegin(pPlayer);
	PersistCheck(pCentral != NULL, "the player's characters are central");
	if (!pCentral)
		return 1;
	_mkdir("./msscript");
	_mkdir("./msscript/central");
	remove(UTIL_VarArgs("./msscript/central/p%d.in", idx));
	g_MSGearOn = true;
	PersistCheck(MSChar_CentralLoad(pPlayer, 0, "TOKEN1", "Harness", 0, 1000) == 2, "a central character new to the adventure");
	PersistCheck(MSClass_BaseOf(pPlayer) == 0, "a character with no base look has the first");
	MSClass_SetBase(pPlayer, 1);
	// what a bench makes is marked, and is otherwise the same roll
	{
		const msitemkind_t *pGun = MSItem_Kind("gun_ak47");
		unsigned Made = MSRoll_New(pGun, 100, MSTIER_FINE), Marked = MSRoll_AtBench(Made);
		PersistCheck(Made && !MSRoll_BenchMade(Made) && MSRoll_BenchMade(Marked) && !MSRoll_BenchMade(0) && !MSRoll_AtBench(0), "a bench's copy is marked, no other is");
		PersistCheck(MSRoll_Tier(Marked) == MSRoll_Tier(Made) && MSRoll_Rating(pGun, Marked) == MSRoll_Rating(pGun, Made) && MSRoll_AtBench(Marked) == Marked, "the mark changes nothing else of it");
		PersistCheck(strstr(MSRoll_Desc(pGun, Marked).c_str(), "Bench-made.") && !strstr(MSRoll_Desc(pGun, Made).c_str(), "Bench-made."), "its description says that it was made at a bench");
	}
	// Apollo RP's crafting benches (msscript_craft): the skill begins at nothing, grows, and is in the part with the rest
	CStat *pCraft = pPlayer->FindStat(SKILL_CRAFTING);
	PersistCheck(pCraft && pCraft->m_SubStats.size() == 1 && pCraft->m_SubStats[0].Value == 0, "Crafting is there and begins at 0");
	int Craft = 0;
	if (pCraft)
	{
		pPlayer->LearnSkill(SKILL_CRAFTING, STATPROP_SKILL, 2);
		PersistCheck(pCraft->m_SubStats[0].Value == 1, "the first thing made is level 1");
		for (int i = 0; i < 20; i++)
			pPlayer->LearnSkill(SKILL_CRAFTING, STATPROP_SKILL, 20);
		Craft = pCraft->m_SubStats[0].Value;
		printf("crafting: 402 experience is level %d\n", Craft);
	}
	PersistCheck(Craft > 5, "Crafting grows with what is made");
	Roll = Kit(pPlayer);
	MSHost_CharacterSave(pPlayer);
	PersistCheck(CentralBack(idx), "its part was written and handed back");
	PersistCheck(MSChar_CentralLoad(pPlayer, 0, "TOKEN2", "Harness", 0, 1000) == 1, "the central character is loaded again");
	CheckKit(pPlayer, Roll, "a central character");
	pCraft = pPlayer->FindStat(SKILL_CRAFTING);
	PersistCheck(pCraft && pCraft->m_SubStats[0].Value == Craft, "Crafting came back with the part");
	PersistCheck(MSClass_BaseOf(pPlayer) == 1, "the base look came back with the part");
	PersistCheck(!strcmp(MSClass_PlainModel(GENDER_MALE, 0), "proletarian_healthy") && !strcmp(MSClass_PlainModel(GENDER_MALE, 1), "proletarian") &&
					 !strcmp(MSClass_PlainModel(GENDER_FEMALE, 0), "prole_fem") && !strcmp(MSClass_PlainModel(GENDER_FEMALE, 1), "prole_bfem"),
				 "the plain models by gender and base look");

	// loaded where Apollo RP's items are not (yet) there: they leave the cells, and what was equipped among them is kept for their return
	MSHost_CharacterSave(pPlayer);
	PersistCheck(CentralBack(idx), "written again");
	g_MSGearOn = false;
	PersistCheck(MSChar_CentralLoad(pPlayer, 0, "TOKEN3", "Harness", 0, 1000) == 1, "loaded without Apollo RP's items");
	PersistCheck(pPlayer->m_WornCell < 0 && pPlayer->m_SlotCell[MSSLOT_MELEE] < 0 && CellOfKind(pPlayer, "gun_ak47") < 0, "their cells are empty and nothing is equipped");
	unsigned R, S;
	msstring Away = MSInv_Away(pPlayer, MSItem_Slot(MSItem_Kind("gun_ak47")), R, S);
	PersistCheck(Away == "gun_ak47" && R == Roll && S == 0x31, "the AK-47 is kept for its slot, its roll and state too");
	Away = MSInv_Away(pPlayer, MSSLOT_MELEE, R, S);
	PersistCheck(Away == "blade_katana" && R == 0, "the katana is kept for the melee slot");
	Away = MSInv_Away(pPlayer, MSSLOTS, R, S);
	PersistCheck(Away == "armor_leather", "the vest is kept as worn");
	PersistCheck(!MSInv_Away(pPlayer, MSSLOT_HEAVY, R, S).len(), "nothing is kept for an empty slot");
	PersistCheck(!MSInv_EquipSig(pPlayer).len(), "the signature is empty while they are away");
	// that is kept through a save and another load (a map without Apollo RP, then one with it)
	MSHost_CharacterSave(pPlayer);
	PersistCheck(CentralBack(idx), "written while they are away");
	PersistCheck(MSChar_CentralLoad(pPlayer, 0, "TOKEN4", "Harness", 0, 1000) == 1, "loaded again");
	PersistCheck(MSInv_Away(pPlayer, MSSLOTS, R, S) == "armor_leather" && MSInv_Away(pPlayer, MSSLOT_MELEE, R, S) == "blade_katana", "still kept after a save and a load");
	MSInv_AwayClear(pPlayer);
	PersistCheck(!MSInv_Away(pPlayer, MSSLOTS, R, S).len() && !MSInv_Away(pPlayer, MSSLOT_MELEE, R, S).len(), "cleared once they are equipped again");
	MSChar_CentralEnd(pPlayer);
	printf("%d of %d pass\n", s_PersistPass, s_PersistPass + s_PersistFail);
	return s_PersistFail ? 1 : 0;
}

static float s_SlowRate, s_PlayerHealth = 100;
static void SlowReader(edict_t *pPlayer, float &Others, float &Own) { Others = s_SlowRate; }

int main(int argc, char **argv)
{
	if (argc >= 2 && !strcmp(argv[1], "--selftest"))
	{
		MSSelfTest_Run(SelfCheck);
		printf("%d of %d pass\n", s_SelfPass, s_SelfPass + s_SelfFail);
		return s_SelfFail ? 1 : 0;
	}
	SetUnhandledExceptionFilter(OnCrash);
	static float s_WatchdogSeconds = 30;
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_MainThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	CreateThread(NULL, 0, Watchdog, &s_WatchdogSeconds, 0, NULL);
	const char *script = NULL, *playerScript = NULL, *playerEvent = NULL, *playerParam = NULL, *talk = NULL;
	float seconds = 15, playerEventAt = 0;
	float monsterAt = 96;	   // --at <units>: how far ahead of the player the monster stands
	float shotAt = -1;		   // --shot <seconds> [silenced]: the player fires a gun then (monsters/hearing.cpp), aimed by --aim <yaw>
	bool shotSilenced = false;
	const char *className = NULL;	   // --class <id>: the player's character is of this class (heavy, recon, engineer)
	float fallAt = -1, fallDamage = 0; // --fall <seconds> <damage>: damage the plugin does not hand over (a fall), straight to the health
	float shotYaw = 90;
	bool watch = false;
	bool tidy = false; // --tidy: the window's TIDY after the gives (rolled copies stay in cells of their own, equipped ones follow)
	mslist<msstring> gives; // --give <item> <count>: into the player's inventory once they join, then saved at the end
	bool takedmg = false;	// --takedmg: at the end, what each living monster's takedmg makes of each kind of damage
	mslist<msstring> hits;	// --hit <seconds> <item> <bullet|blast|slash|club>: the player's weapon hits every monster then
	mslist<msstring> cvars;	 // --cvar <name> <value>: set once the cvars are there
	mslist<msstring> events; // --event <seconds> <event>: called on the monster then, as its model's animation would
	mslist<msstring> moves;	 // --move <seconds> <units>: the player stands that far ahead from then on (behind his start: less than 0)
	bool persist = false;	// --persisttest: what is equipped comes back with the character (PersistTest)
	for (int i = 1; i < argc; i++)
	{
		if (!strcmp(argv[i], "--persisttest"))
		{
			persist = true;
			continue;
		}
		if (!strcmp(argv[i], "--takedmg"))
		{
			takedmg = true;
			continue;
		}
		if (!strcmp(argv[i], "--sounds"))
		{
			s_TellSounds = true;
			continue;
		}
		if (!strcmp(argv[i], "--still"))
		{
			s_Still = true;
			continue;
		}
		if (!strcmp(argv[i], "--wall") && i + 1 < argc)
		{
			s_WallAt = atof(argv[++i]);
			continue;
		}
		if (!strcmp(argv[i], "--cvar") && i + 2 < argc)
		{
			cvars.add(msstring(argv[i + 1]) + " " + argv[i + 2]);
			i += 2;
			continue;
		}
		if (!strcmp(argv[i], "--event") && i + 2 < argc)
		{
			events.add(msstring(argv[i + 1]) + " " + argv[i + 2]);
			i += 2;
			continue;
		}
		if (!strcmp(argv[i], "--move") && i + 2 < argc)
		{
			moves.add(msstring(argv[i + 1]) + " " + argv[i + 2]);
			i += 2;
			continue;
		}
		if (!strcmp(argv[i], "--hit") && i + 3 < argc)
		{
			hits.add(msstring(argv[i + 1]) + " " + argv[i + 2] + " " + argv[i + 3]);
			i += 3;
			continue;
		}
		if (!strcmp(argv[i], "--give-rolled") && i + 2 < argc) // a rolled copy of the tier (0..4), into its own cell
		{
			gives.add(msstring(argv[i + 1]) + " rolled" + argv[i + 2]);
			i += 2;
			continue;
		}
		if (!strcmp(argv[i], "--give") && i + 2 < argc)
		{
			gives.add(msstring(argv[i + 1]) + " " + argv[i + 2]);
			i += 2;
			continue;
		}
		if (!strcmp(argv[i], "--time") && i + 1 < argc)
		{
			seconds = atof(argv[++i]);
			s_WatchdogSeconds = max(30.0f, seconds * 4); // a long run told in full (-v) takes about as long as it plays
		}
		else if (!strcmp(argv[i], "--slow") && i + 1 < argc) // --slow <rate>: the player's slow motion runs, others at this rate
		{
			s_SlowRate = atof(argv[++i]);
			MSSlow_SetReader(SlowReader);
		}
		else if (!strcmp(argv[i], "--health") && i + 1 < argc) // --health <points>: the player's, to last through a long fight
			s_PlayerHealth = atof(argv[++i]);
		else if (!strcmp(argv[i], "--shielding") && i + 1 < argc) // --shielding <points>: the player has combat shielding on
		{
			s_Shielding = atof(argv[++i]);
			s_ShieldingTest = true;
			MSShielding_SetReader(ShieldingAbsorb, ShieldingPoints);
		}
		else if (!strcmp(argv[i], "--at") && i + 1 < argc)
			monsterAt = atof(argv[++i]);
		else if (!strcmp(argv[i], "--shot") && i + 1 < argc)
		{
			shotAt = atof(argv[++i]);
			if (i + 1 < argc && !strcmp(argv[i + 1], "silenced"))
				shotSilenced = true, i++;
		}
		else if (!strcmp(argv[i], "--aim") && i + 1 < argc)
			shotYaw = atof(argv[++i]);
		else if (!strcmp(argv[i], "--wavs") && i + 1 < argc)
			s_WavDirs.add(argv[++i]);
		else if (!strcmp(argv[i], "--dir") && i + 1 < argc)
			s_Dirs.add(argv[++i]);
		else if (!strcmp(argv[i], "--talk") && i + 2 < argc) // --talk <commands> <msscript folder>: a conversation (talktest.cpp)
		{
			talk = argv[++i];
			s_GameDir = argv[++i];
			s_Dirs.add(s_GameDir + "/scripts");
		}
		else if (!strcmp(argv[i], "--models") && i + 1 < argc)
			s_ModelDirs.add(argv[++i]);
		else if (!strcmp(argv[i], "--player-script") && i + 1 < argc)
			playerScript = argv[++i];
		else if (!strcmp(argv[i], "--player-event") && i + 2 < argc)
		{
			playerEventAt = atof(argv[++i]);
			playerEvent = argv[++i];
			if (i + 1 < argc && argv[i + 1][0] != '-')
				playerParam = argv[++i];
		}
		else if (!strcmp(argv[i], "--class") && i + 1 < argc)
			className = argv[++i];
		else if (!strcmp(argv[i], "--fall") && i + 2 < argc)
		{
			fallAt = atof(argv[++i]);
			fallDamage = atof(argv[++i]);
		}
		else if (!strcmp(argv[i], "--tidy"))
			tidy = true;
		else if (!strcmp(argv[i], "--watch"))
			watch = true;
		else if (!strcmp(argv[i], "-v"))
			s_Verbose = true;
		else
			script = argv[i];
	}
	if ((!script && !playerScript && !playerEvent && !gives.size() && !talk && !persist) || !s_Dirs.size())
	{
		printf("usage: msharness [<monster script>] --dir <scripts folder>... [--player-script <script>]\n"
			   "                 [--player-event <seconds> <event> [<param>]] [--time <seconds>] [--models <folder>] [--watch] [-v]\n"
			   "                 [--give <item script> <count>]... [--give-rolled <item script> <tier 0-4>]...\n"
			   "                 [--at <units>] [--shot <seconds> [silenced]] [--aim <yaw>]\n"
			   "                 [--class heavy|recon|engineer] [--fall <seconds> <damage>] [--shielding <points>]\n"
			   "                 [--sounds] [--wavs <sound folder>]... [--still] [--wall <units>] [--event <seconds> <event>]... [--move <seconds> <units>]... [--cvar <name> <value>]...\n"
			   "                 [--takedmg] [--hit <seconds> <item script> bullet|blast|slash|club]...\n"
			   "                 [--talk <commands> <msscript folder>]\n"
			   "       msharness --persisttest --dir <scripts folder>...   (in a folder of its own: it writes ./msscript)\n");
		return 2;
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	SetupEngine();

	// The game's start, as Classic's server: the global script (races and the rest), the map's, the monsters' precache
	MSHost_RegisterCvars();
	for (int c = 0; c < cvars.size(); c++)
		CVarSetString(cvars[c].thru_char(" "), cvars[c].findchar_str(" ") + 1);
	if (persist)
		return PersistTest();
	CVarSetString("msscript_mode", "adventure"); // the harness tests the adventure: characters, monsters
	MSHost_MapStart("harness");

	// One player, standing at the origin
	edict_t *pPlayerEdict = &s_Edicts[1];
	pPlayerEdict->free = false;
	pPlayerEdict->v.flags = FL_CLIENT | FL_ONGROUND; // standing: a screenshake reaches it
	pPlayerEdict->v.classname = AllocString("player");
	pPlayerEdict->v.netname = AllocString("Harness");
	pPlayerEdict->v.health = s_PlayerHealth;
	pPlayerEdict->v.takedamage = DAMAGE_AIM;
	pPlayerEdict->v.solid = SOLID_SLIDEBOX; // a standing player's box, which swings and shots can hit
	pPlayerEdict->v.mins = Vector(-16, -16, -36);
	pPlayerEdict->v.maxs = Vector(16, 16, 36);
	if (s_TellSounds)
		pPlayerEdict->pvPrivateData = pPlayerEdict; // the game's player object, which sounds.cpp asks a listener to have
	if (s_ShieldingTest)
		pPlayerEdict->v.model = AllocString("models/player.mdl"); // a blow with a radius passes over whoever has no model
	CBasePlayer *pPlayer = MSHost_PlayerJoined(pPlayerEdict);
	if (className)
	{
		MSClass_Set(pPlayer, MSClass_ById(className));
		printf("HARNESS class %s: %d, character state %d\n", className, MSClass_Of(pPlayer), (int)pPlayer->m_CharacterState);
	}

	for (int g = 0; g < gives.size(); g++)
	{
		msstring Item = gives[g].thru_char(" ");
		const char *pszCount = gives[g].findchar_str(" ");
		if (pszCount && !strncmp(pszCount, " rolled", 7))
		{
			int Tier = atoi(pszCount + 7);
			unsigned Roll = MSRoll_New(MSItem_Kind(Item), 100, Tier);
			int Cell = Roll ? MSInv_GiveRolled(pPlayer, Item, Roll) : -1;
			printf("HARNESS give rolled %s tier %d: roll 0x%08x in cell %d\n", Item.c_str(), Tier, Roll, Cell);
			continue;
		}
		int Count = atoi(gives[g].findchar_str(" "));
		printf("HARNESS give %s %d: %d fit\n", Item.c_str(), Count, MSInv_Give(pPlayer, Item, Count));
	}
	PrintInventory(pPlayer, "after join");
	if (tidy)
	{
		for (int i = 0; i < pPlayer->m_Inventory.size(); i++) // the first rolled weapon equipped, to see it followed
			if (pPlayer->m_Inventory[i].Roll && MSItem_Slot(MSItem_Kind(pPlayer->m_Inventory[i].Kind)) >= 0)
			{
				pPlayer->m_SlotCell[MSItem_Slot(MSItem_Kind(pPlayer->m_Inventory[i].Kind))] = i;
				break;
			}
		PrintInventory(pPlayer, "before tidy");
		MSInv_Tidy(pPlayer);
		PrintInventory(pPlayer, "after tidy");
	}

	if (talk)
		return MSTalkTest_Run(pPlayer, talk);

	if (playerScript && !pPlayer->Script_Add(playerScript, pPlayer))
		printf("HARNESS player script %s not found\n", playerScript);

	// The monster, 96 units ahead
	if (script)
	{
		if (!MSHost_SpawnMonster(script, Vector(monsterAt, 0, 0), g_vecZero))
			printf("HARNESS monster %s not made\n", script);
	}

	// Frames of a tenth of a second: what thinks, thinks
	int frame = 0;
	for (float end = gpGlobals->time + seconds; gpGlobals->time < end; gpGlobals->time += 0.1f, frame++)
	{
		gpGlobals->frametime = 0.1f;
		// --watch: each second, every monster as the engine would see it
		if (watch && !(frame % 10))
			for (int i = gpGlobals->maxClients + 1; i < MAX_EDICTS; i++)
			{
				CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(&s_Edicts[i]);
				if (s_Edicts[i].free || !pEnt || !pEnt->IsMSMonster())
					continue;
				entvars_t &v = s_Edicts[i].v;
				printf("HARNESS %.0fs #%d %s at (%.0f %.0f %.0f) yaw %.0f hp %.0f seq %d %s sees %d%s\n", gpGlobals->time - 1.0f, i, pEnt->DisplayName(),
					v.origin.x, v.origin.y, v.origin.z, v.angles.y, v.health, v.sequence, v.model ? STRING(v.model) : "(no model)",
					((CMSMonster *)pEnt)->m_EnemyListNum, v.deadflag ? " dead" : "");
			}
		for (int m = 0; m < moves.size(); m++)
			if (moves[m].len() && gpGlobals->time >= 1.0f + atof(moves[m]))
			{
				pPlayerEdict->v.origin.x = atof(moves[m].findchar_str(" ") + 1);
				moves[m] = "";
			}
		for (int m = 0; m < events.size(); m++)
			if (events[m].len() && gpGlobals->time >= 1.0f + atof(events[m]))
			{
				for (int i = gpGlobals->maxClients + 1; i < MAX_EDICTS; i++)
				{
					CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(&s_Edicts[i]);
					if (!s_Edicts[i].free && pEnt && pEnt->IsMSMonster())
						((CMSMonster *)pEnt)->CallScriptEvent(events[m].findchar_str(" ") + 1);
				}
				events[m] = "";
			}
		for (int i = 1; i < MAX_EDICTS; i++)
			if (!s_Edicts[i].free)
				Link(&s_Edicts[i]);
		MSHost_Frame();
		pPlayer->RunScriptEvents();
		if (playerEvent && gpGlobals->time >= 1.0f + playerEventAt)
		{
			msstringlist Params;
			if (playerParam)
				Params.add(playerParam);
			printf("HARNESS %.1fs player event %s\n", gpGlobals->time - 1.0f, playerEvent);
			pPlayer->CallScriptEvent(playerEvent, &Params);
			playerEvent = NULL;
		}
		if (shotAt >= 0 && gpGlobals->time >= 1.0f + shotAt)
		{
			void MSHear_Gunshot(CBaseEntity *pShooter, bool Silenced);
			printf("HARNESS %.1fs the player fires%s, aimed at yaw %.0f\n", gpGlobals->time - 1.0f, shotSilenced ? " silenced" : "", shotYaw);
			pPlayerEdict->v.v_angle = Vector(0, shotYaw, 0);
			pPlayerEdict->v.view_ofs = Vector(0, 0, 28);
			MSHear_Gunshot(pPlayer, shotSilenced);
			shotAt = -1;
		}
		MSHost_ClientScriptsThink();
		for (int h = 0; h < hits.size(); h++)
			if (hits[h].len() && gpGlobals->time >= 1.0f + atof(hits[h]))
			{
				if (takedmg && !h)
					PrintTakeDmg(); // the tables before the hits, which may kill
				HarnessHit(pPlayer, hits[h]);
				hits[h] = "";
			}
		if (fallAt >= 0 && gpGlobals->time >= 1.0f + fallAt)
		{
			pPlayerEdict->v.health -= fallDamage;
			printf("HARNESS %.1fs the player falls for %.0f: hp %.0f\n", gpGlobals->time - 1.0f, fallDamage, pPlayerEdict->v.health);
			fallAt = -1;
		}
		MSShield_Update(pPlayer); // the shield's frame (shield.h), as the plugin's StartFrame
		if (msshield_t *pShield = MSShield_Of(pPlayer))
		{
			if (pShield->Events & (MSSHIELD_EV_RECHARGE | MSSHIELD_EV_FULL))
				printf("HARNESS %.1fs player's shield %s: %.0f\n", gpGlobals->time - 1.0f, (pShield->Events & MSSHIELD_EV_FULL) ? "full" : "coming back", pShield->Points);
			pShield->Events = 0;
			if (watch && !(frame % 5))
				printf("HARNESS %.1fs player hp %.0f of %.0f, shield %.0f of %.0f%s%s\n", gpGlobals->time - 1.0f, pPlayerEdict->v.health, pPlayerEdict->v.max_health,
					pShield->Points, pShield->Max, pShield->Broken ? " broken" : "", pShield->Recharging ? " coming back" : "");
		}
		for (int i = 1; i < MAX_EDICTS; i++)
		{
			edict_t *e = &s_Edicts[i];
			CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(e);
			if (e->free || !pEnt)
				continue;
			if (FBitSet(e->v.flags, FL_KILLME))
			{
				MSHost_EntityFreed(e);
				e->free = true;
				continue;
			}
			// A thrown thing (a monster's projectile: monsters/projectile.cpp) flies as the engine's SV_Physics_Toss moves
			// it, in steps of a hundredth of a second (the game's frames; the harness's are a tenth): gravity, the move,
			// its think when due. The ground at height 0 is the world, which it touches
			const float frameTime = gpGlobals->time;
			for (int step = 0; step < 10 && e->v.movetype == MOVETYPE_TOSS && !e->free; step++, gpGlobals->time = frameTime)
			{
				const float dt = 0.01f;
				gpGlobals->time = frameTime - 0.1f + dt * (step + 1); // the hundredths of the tenth that just went
				e->v.velocity.z -= 800 * (e->v.gravity ? e->v.gravity : 1) * dt;
				e->v.origin = e->v.origin + e->v.velocity * dt;
				if (e->v.origin.z <= 0)
				{
					e->v.origin.z = 0;
					e->v.flags |= FL_ONGROUND;
					pEnt->Touch((CBaseEntity *)GET_PRIVATE(&s_Edicts[0]));
				}
				else if (e->v.nextthink > 0 && e->v.nextthink <= gpGlobals->time)
				{
					e->v.nextthink = 0;
					pEnt->Think();
				}
			}
			if (e->free)
				continue;
			if (e->v.nextthink > 0 && e->v.nextthink <= gpGlobals->time)
			{
				e->v.nextthink = 0;
				pEnt->Think();
			}
		}
	}
	int alive = 0;
	for (int i = 2; i < MAX_EDICTS; i++)
		alive += !s_Edicts[i].free && s_Edicts[i].v.classname && !strcmp(STRING(s_Edicts[i].v.classname), "msscript_sprite");
	printf("HARNESS end: %d sprites made, %d still there\n", MSHost_SpritesMade(), alive);
	if (takedmg)
		PrintTakeDmg();
	MSFx_Status(); // what the effects sent (host/effects.cpp)
	if (gives.size())
		MSHost_CharacterSave(pPlayer);
	return 0;
}
