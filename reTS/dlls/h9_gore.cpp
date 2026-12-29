/***
 *
 *	HAVOC 9: gore, the server's half.
 *
 *	A killing blow, or a hit on a body on the ground, may take off a head, an arm or a leg, of a player, a bot or one of the
 *	adventure's monsters. The rule is h9_gore_rule.h, the parts of a model h9_gore_parts.h; here are its inputs (who was hit where,
 *	how hard, with what, and what he took in the seconds before), its numbers (the cvars), and its answer:
 *	  what a body lacks   is kept here, by edict and serial number, and goes out in the body's entity state (H9Gore_Word), so
 *	                      whoever sees the body sees the same. It is never written into an entity.
 *	  what flies          one message, H9Gore (h9_gore_wire.h), to the clients that know it and can see it, inside a budget of bytes.
 *	The dead player's entity, his deadcorpse and a monster's body stay what they are: solid or not, searchable, as long as they last.
 *	Nobody alive loses anything. ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "monsters.h" // HITGROUP_*
#include "weapons.h"
#include "ts_gun.h"
#include "ts_weapons.h"
#include "ts_bullet.h" // glast_weaponid
#include "ts_player.h" // glast_closecombat, DMG_TSCLOSECOMBAT
#include "UserMessages.h"
#include "h9_farspot.h" // H9: places past 4096 units

#include "h9_gore.h"
#include "h9_instance.h" // H9Instance_Apart
#include "h9_gore_rule.h"
#include "h9_gore_wire.h"

#include <string.h>
#include <stdlib.h>
#include <vector>
#define H9UINFO_SERVER
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

using namespace h9gore;

static cvar_t h9_gore = {"h9_gore", "1", FCVAR_SERVER};               // 0: none of it
static cvar_t h9_gore_chance = {"h9_gore_chance", "1"};               // times every chance below
static cvar_t h9_gore_blade = {"h9_gore_blade", "40"};                // percent, at the damage it needs; more above it
static cvar_t h9_gore_blade_damage = {"h9_gore_blade_damage", "25"};
static cvar_t h9_gore_heavy = {"h9_gore_heavy", "30"};
static cvar_t h9_gore_heavy_damage = {"h9_gore_heavy_damage", "45"};
static cvar_t h9_gore_heavy_from = {"h9_gore_heavy_from", "60"};      // a gun whose bullet does this much is a heavy calibre
static cvar_t h9_gore_shotgun = {"h9_gore_shotgun", "35"};
static cvar_t h9_gore_shotgun_damage = {"h9_gore_shotgun_damage", "40"};
static cvar_t h9_gore_shotgun_range = {"h9_gore_shotgun_range", "300"}; // units: close up
static cvar_t h9_gore_blast = {"h9_gore_blast", "50"};
static cvar_t h9_gore_blast_damage = {"h9_gore_blast_damage", "50"};
static cvar_t h9_gore_blast_parts = {"h9_gore_blast_parts", "3"};     // at most, of one blast
static cvar_t h9_gore_other = {"h9_gore_other", "5"};                  // any bullet that kills, up to the damage below; more above it
static cvar_t h9_gore_other_damage = {"h9_gore_other_damage", "30"};
static cvar_t h9_gore_fall = {"h9_gore_fall", "25"};                  // a fall that kills takes a leg; both legs at twice the damage below
static cvar_t h9_gore_fall_damage = {"h9_gore_fall_damage", "100"};
static cvar_t h9_gore_head = {"h9_gore_head", "15"};                  // a head shot that kills bursts the head
static cvar_t h9_gore_head_damage = {"h9_gore_head_damage", "30"};
static cvar_t h9_gore_droid = {"h9_gore_droid", "2"};                  // times every chance for a droid
static cvar_t h9_gore_corpse = {"h9_gore_corpse", "50"};              // percent of the chance, on a body on the ground
static cvar_t h9_gore_corpse_most = {"h9_gore_corpse_most", "25"};    // percent, at most
static cvar_t h9_gore_corpse_parts = {"h9_gore_corpse_parts", "5"};   // at most, after the death
static cvar_t h9_gore_corpse_limb = {"h9_gore_corpse_limb", "100"};    // the damage after which a part of a body comes off for certain; 0: by chance only
static cvar_t h9_gore_corpse_pile = {"h9_gore_corpse_pile", "500"};    // the damage after which a body is a pile of gore; 0: never
static cvar_t h9_gore_corpse_fist = {"h9_gore_corpse_fist", "35"};     // percent of a punch's, kick's or pistol whip's damage that counts on a body; 0: none
static cvar_t h9_gore_drips = {"h9_gore_drips", "30"};                // a player with this much health or less drips; 0: nobody
static cvar_t h9_gore_log = {"h9_gore_log", "0"};                     // 1: every decision in the console
static cvar_t h9_ragdoll = {"h9_ragdoll", "1", FCVAR_SERVER};         // 0: no game on this server shows ragdolls (H9Gore_Frame)

static cvar_t* const s_cvars[] = {&h9_gore, &h9_gore_chance, &h9_gore_blade, &h9_gore_blade_damage, &h9_gore_heavy, &h9_gore_heavy_damage,
	&h9_gore_heavy_from, &h9_gore_shotgun, &h9_gore_shotgun_damage, &h9_gore_shotgun_range, &h9_gore_blast, &h9_gore_blast_damage, &h9_gore_blast_parts,
	&h9_gore_other, &h9_gore_other_damage, &h9_gore_head, &h9_gore_head_damage, &h9_gore_droid, &h9_gore_corpse, &h9_gore_corpse_most, &h9_gore_corpse_parts, &h9_gore_corpse_limb, &h9_gore_corpse_pile, &h9_gore_drips,
	&h9_gore_log, &h9_ragdoll, &h9_gore_corpse_fist, &h9_gore_fall, &h9_gore_fall_damage};

static int gmsgH9Gore;

static const int MAX_OTHERS = 256;        // creatures and bodies at a time, besides the players
static const float HIT_EVERY = 0.12f;     // seconds between two GOREMSG_HIT of one victim
static const int BYTES_FRAME = 160;       // a client's budget: in one frame
static const float BYTES_SECOND = 1200.0f; // and a second
static const float HITS_LEAVE = 400.0f;   // a hit on somebody alive is not sent when less than this is left for deaths

// Somebody who was hit, or a body
struct Victim
{
	int e, serial;
	bool dead;
	bool droid;
	State st;
	int offAsCorpse;
	Taken taken; // as a body
	float maxHealth, chance;
	float nextHit;
	float used;
	// the hits of the volley that is being added up (a player's)
	float pend[PART_N], pendTrunk, pendTime;
	// the last blow
	Blow blow;
	float blowTime, diedTime;
	unsigned int seed;
	bool cut; // and it took something off
	V3 at, dir;
	Wear wear;
	bool ragdoll; // a creature killed by a blow (the games start a ragdoll of it)
	bool floorOk; // the floor under the body, when it was where floorFor is
	float floorZ;
	V3 floorFor;
};

static Victim s_victims[MAX_PLAYERS + 1 + MAX_OTHERS]; // the players by slot, then the others
static std::vector<short> s_slotOf;                    // by edict; -1
static float s_budget[MAX_PLAYERS + 1], s_budgetTime[MAX_PLAYERS + 1];
static int s_frameBytes[MAX_PLAYERS + 1];
static float s_blastTime;
static Vector s_blastAt;
static float s_burstTime, s_burstInner, s_burstChance; // H9Gore_Burst, for the frame it was told in
static Vector s_burstAt;
static edict_t* s_burstOn;
static unsigned int s_seed;

static bool On() { return h9_gore.value != 0; }
static int IndexOf(const edict_t* ed) { return ENTINDEX(const_cast<edict_t*>(ed)); }
static V3 From(const Vector& v) { return Vec(v.x, v.y, v.z); }

static unsigned int NewSeed()
{
	s_seed = s_seed * 1103515245u + 12345u + (unsigned int)(gpGlobals->time * 1000.0f);
	return (s_seed >> 8) & 0xffff;
}

static Numbers Now()
{
	Numbers n;
	n.all = h9_gore_chance.value;
	n.chance[KIND_BLADE] = h9_gore_blade.value * 0.01f;
	n.need[KIND_BLADE] = h9_gore_blade_damage.value;
	n.chance[KIND_HEAVY] = h9_gore_heavy.value * 0.01f;
	n.need[KIND_HEAVY] = h9_gore_heavy_damage.value;
	n.chance[KIND_SHOTGUN] = h9_gore_shotgun.value * 0.01f;
	n.need[KIND_SHOTGUN] = h9_gore_shotgun_damage.value;
	n.chance[KIND_BLAST] = h9_gore_blast.value * 0.01f;
	n.need[KIND_BLAST] = h9_gore_blast_damage.value;
	n.chance[KIND_OTHER] = h9_gore_other.value * 0.01f;
	n.need[KIND_OTHER] = h9_gore_other_damage.value;
	n.chance[KIND_FALL] = h9_gore_fall.value * 0.01f;
	n.need[KIND_FALL] = h9_gore_fall_damage.value;
	n.headChance = h9_gore_head.value * 0.01f;
	n.headNeed = h9_gore_head_damage.value;
	n.droid = h9_gore_droid.value;
	n.blastParts = (int)h9_gore_blast_parts.value;
	n.corpse = h9_gore_corpse.value * 0.01f;
	n.corpseMost = h9_gore_corpse_most.value * 0.01f;
	n.corpseParts = (int)h9_gore_corpse_parts.value;
	n.limb = h9_gore_corpse_limb.value;
	n.pile = h9_gore_corpse_pile.value;
	n.fist = h9_gore_corpse_fist.value > 0 ? (h9_gore_corpse_fist.value < 100 ? h9_gore_corpse_fist.value * 0.01f : 1.0f) : 0.0f;
	return n;
}

void H9Gore_Init()
{
	for (cvar_t* c : s_cvars)
		CVAR_REGISTER(c);
}

// Every player's physics key h9rd says whether this server allows ragdolls (h9_ragdoll): his game reads it (cl_dll/h9_ragdoll.cpp).
// Set when it is not what it should be: a player new in the slot has none. Tried once for each player and answer: a physics string that
// is full keeps it out, and is not tried again every frame
void H9Gore_Frame()
{
	static int s_triedUser[MAX_PLAYERS + 1];
	static char s_triedWant[MAX_PLAYERS + 1];
	const char want = h9_ragdoll.value != 0 ? '1' : '0';
	const char wants[2] = {want, 0};
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_PLAYERS; i++)
	{
		edict_t* ent = INDEXENT(i);
		if (ent == nullptr || ent->free != 0 || ent->pvPrivateData == nullptr || (ent->v.flags & FL_CLIENT) == 0)
			continue;
		const int user = GETPLAYERUSERID(ent);
		if (s_triedUser[i] == user && s_triedWant[i] == want)
			continue;
		const char* has = g_engfuncs.pfnGetPhysicsKeyValue(ent, "h9rd");
		if (has == nullptr || has[0] != want || has[1] != 0)
			g_engfuncs.pfnSetPhysicsKeyValue(ent, "h9rd", wants);
		// and that it takes the command h9rp (where a game's ragdoll lies)
		const char* tells = g_engfuncs.pfnGetPhysicsKeyValue(ent, "h9rp");
		if (tells == nullptr || tells[0] != '1' || tells[1] != 0)
			g_engfuncs.pfnSetPhysicsKeyValue(ent, "h9rp", "1");
		s_triedUser[i] = user;
		s_triedWant[i] = want;
	}
}

void H9Gore_Messages()
{
	gmsgH9Gore = REG_USER_MSG("H9Gore", -1);
	extern int gmsgH9Corpse; // ts_deadcorpse.cpp
	gmsgH9Corpse = REG_USER_MSG("H9Corpse", -1);
}

static void Forget(Victim& v)
{
	memset(&v, 0, sizeof(v));
	v.pendTime = v.blowTime = v.diedTime = -1;
}

static void ForgetSkeletons();

void H9Gore_MapStart()
{
	// the ragdolls' blacklist (h9gore::NoRagdoll): the game folder's ragdoll_blacklist.txt, as every game reads it
	int length = 0;
	byte* text = LOAD_FILE_FOR_ME((char*)"ragdoll_blacklist.txt", &length);
	SetBlacklist((const char*)text, text != nullptr ? length : 0);
	if (text != nullptr)
		FREE_FILE(text);
	for (Victim& v : s_victims)
		Forget(v);
	s_slotOf.assign(gpGlobals->maxEntities + 1, -1);
	for (int i = 0; i <= MAX_PLAYERS; i++)
	{
		s_budget[i] = BYTES_SECOND;
		s_budgetTime[i] = 0;
		s_frameBytes[i] = 0;
	}
	s_blastTime = s_burstTime = -1;
	s_burstOn = nullptr;
	ForgetSkeletons();
}

// ---- who ----------------------------------------------------------------------------------------------------------------------------

static bool Holds(const Victim& v, const edict_t* ed)
{
	return v.e == IndexOf(ed) && v.serial == ed->serialnumber;
}

static Victim* Find(const edict_t* ed)
{
	const int e = IndexOf(ed);
	if (e >= 1 && e <= gpGlobals->maxClients && e <= MAX_PLAYERS)
		return &s_victims[e];
	if (e <= 0 || e >= (int)s_slotOf.size() || s_slotOf[e] < 0)
		return nullptr;
	Victim& v = s_victims[s_slotOf[e]];
	return Holds(v, ed) ? &v : nullptr;
}

// The victim's entry, a new one when it has none: the one not used for the longest time goes
static Victim* FindOrMake(const edict_t* ed)
{
	Victim* v = Find(ed);
	const int e = IndexOf(ed);
	if (v == nullptr)
	{
		if (e <= 0 || e >= (int)s_slotOf.size())
			return nullptr;
		int best = MAX_PLAYERS + 1;
		for (int i = MAX_PLAYERS + 1; i < MAX_PLAYERS + 1 + MAX_OTHERS; i++)
		{
			const Victim& o = s_victims[i];
			const edict_t* was = o.e > 0 ? INDEXENT(o.e) : nullptr;
			if (was == nullptr || was->free || !Holds(o, was))
			{
				best = i;
				break;
			}
			if (o.used < s_victims[best].used)
				best = i;
		}
		v = &s_victims[best];
		if (v->e > 0 && v->e < (int)s_slotOf.size() && s_slotOf[v->e] == best)
			s_slotOf[v->e] = -1;
		Forget(*v);
		s_slotOf[e] = (short)best;
	}
	if (v->e != e || v->serial != ed->serialnumber)
	{
		Forget(*v);
		v->e = e;
		v->serial = ed->serialnumber;
		v->maxHealth = 100;
		v->chance = 1;
	}
	v->used = gpGlobals->time;
	return v;
}

// A Machine: a mech has the match mode's mark (fuser4) or a mech's model, a droid a droid's. The model that is drawn is the userinfo's
static int PlayerMachine(CBasePlayer* pPlayer)
{
	if (pPlayer->pev->fuser4 != 0)
		return MACHINE_MECH;
	const int key = MachineOf(g_engfuncs.pfnInfoKeyValue(g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict()), "model"));
	const int model = FStringNull(pPlayer->pev->model) ? MACHINE_NOT : MachineOf(STRING(pPlayer->pev->model));
	return key > model ? key : model;
}

// Nothing is known of him: no part off, no blood, no pool
static void Nothing(Victim& v, const edict_t* ed)
{
	Forget(v);
	v.e = IndexOf(ed);
	v.serial = ed->serialnumber;
	v.used = gpGlobals->time;
}

// The stock violence cvars: no blood of that colour, or none of its pieces
static bool Allowed(const char* human, const char* alien, int blood)
{
	if (blood == BLOOD_RED)
		return CVAR_GET_FLOAT(human) != 0;
	if (blood == BLOOD_GREEN || blood == BLOOD_YELLOW)
		return CVAR_GET_FLOAT(alien) != 0;
	return true;
}

// ---- where --------------------------------------------------------------------------------------------------------------------------

struct Known
{
	const void* model;
	Skel skel;
	bool ok;
	bool rig; // of human shape: a pelvis, a neck, two arms and two legs with both their joints (the games' ragdolls need them)
};
static std::vector<Known*> s_known;

static void ForgetSkeletons()
{
	for (Known* k : s_known)
		delete k;
	s_known.clear();
}

static const Known* KnownOf(edict_t* ed);

static const Skel* SkeletonOf(edict_t* ed)
{
	const Known* k = KnownOf(ed);
	return k != nullptr && k->ok ? &k->skel : nullptr;
}

static const Known* KnownOf(edict_t* ed)
{
	const unsigned char* data = (const unsigned char*)GET_MODEL_PTR(ed);
	if (data == nullptr)
		return nullptr;
	for (const Known* k : s_known)
		if (k->model == data)
			return k;
	Known* k = new Known;
	k->model = data;
	int length;
	memcpy(&length, data + HDR_LENGTH, 4);
	k->ok = BuildSkel(data, length, k->skel);
	const Skel& s = k->skel;
	k->rig = k->ok && s.pelvis >= 0 && s.neck >= 0 && s.pelvis != s.neck && s.height > 1.0f;
	for (int p = PART_ARML; p < PART_N && k->rig; p++)
		k->rig = s.cut[p][LEVEL_NEAR] >= 0 && s.cut[p][LEVEL_FAR] >= 0;
	if (k->ok)
		DropBare(Bytes{data, length}, k->skel);
	k->ok = k->ok && k->skel.HasAny();
	s_known.push_back(k);
	return k;
}

// Where a creature's parts are now: the near joint, the far one and the end of each, and the trunk from the pelvis to the neck
struct Places
{
	int e;
	float time;
	const Skel* skel;
	bool has[PART_N];
	V3 near1[PART_N], far1[PART_N], end[PART_N];
	V3 neck, pelvis;
	float scale;
};

static V3 BoneAt(edict_t* ed, int bone)
{
	Vector at, angles;
	GET_BONE_POSITION(ed, bone, at, angles);
	return From(at);
}

// The frame the players see. The client runs a sequence on from animtime at framerate; the server's bones follow pev->frame, which
// moves only when the entity thinks. A dead msscript monster thinks once early in its fall, so without this its body would still
// stand in the server's eyes while it lies on the floor in the players'
static float SeenFrame(edict_t* ed)
{
	const unsigned char* data = (const unsigned char*)GET_MODEL_PTR(ed);
	if (data == nullptr || ed->v.framerate == 0 || ed->v.animtime <= 0 || gpGlobals->time <= ed->v.animtime)
		return ed->v.frame;
	int length;
	memcpy(&length, data + HDR_LENGTH, 4);
	const Bytes d{data, length};
	if (!d.Has(0, HDR_SIZE) || ed->v.sequence < 0 || ed->v.sequence >= d.I32(HDR_NUMSEQ))
		return ed->v.frame;
	const int seq = d.I32(HDR_SEQS) + ed->v.sequence * SEQ_SIZE;
	if (!d.Has(seq, SEQ_SIZE))
		return ed->v.frame;
	const int frames = d.I32(seq + SEQ_NUMFRAMES);
	if (frames <= 1)
		return ed->v.frame;
	float f = ed->v.frame * (frames - 1) / 256.0f + (gpGlobals->time - ed->v.animtime) * ed->v.framerate * d.F32(seq + SEQ_FPS);
	if ((d.I32(seq + SEQ_FLAGS) & 1) != 0) // STUDIO_LOOPING
	{
		f -= (int)(f / (frames - 1)) * (frames - 1);
		if (f < 0)
			f += frames - 1;
	}
	else
		f = f < 0 ? 0 : (f > frames - 1.001f ? frames - 1.001f : f);
	return f * 256.0f / (frames - 1);
}

static const Places* PlacesOf(edict_t* ed)
{
	static Places s_last[4];
	static int s_turn;
	const int e = IndexOf(ed);
	for (const Places& p : s_last)
		if (p.e == e && p.time == gpGlobals->time && p.skel != nullptr)
			return &p;
	const Skel* s = SkeletonOf(ed);
	if (s == nullptr)
		return nullptr;
	const float frame = ed->v.frame;
	ed->v.frame = SeenFrame(ed);
	Places& p = s_last[s_turn++ & 3];
	p.e = e;
	p.time = gpGlobals->time;
	p.skel = s;
	p.scale = ed->v.scale > 0 ? ed->v.scale : 1.0f;
	p.neck = s->neck >= 0 ? BoneAt(ed, s->neck) : From(ed->v.origin);
	p.pelvis = s->pelvis >= 0 ? BoneAt(ed, s->pelvis) : From(ed->v.origin);
	for (int k = 0; k < PART_N; k++)
	{
		p.has[k] = s->Has(k);
		if (!p.has[k])
			continue;
		p.near1[k] = BoneAt(ed, s->cut[k][LEVEL_NEAR]);
		if (s->cut[k][LEVEL_FAR] >= 0)
		{
			p.far1[k] = BoneAt(ed, s->cut[k][LEVEL_FAR]);
			const V3 lower = Sub(p.far1[k], p.near1[k]);
			int child = -1;
			for (int b = s->cut[k][LEVEL_FAR] + 1; b < s->numbones && child < 0; b++)
				if (s->parent[b] == s->cut[k][LEVEL_FAR])
					child = b;
			p.end[k] = child >= 0 ? BoneAt(ed, child) : Add(p.far1[k], lower);
		}
		else // a head: on from the neck
		{
			const V3 up = Unit(Sub(p.near1[k], k == PART_HEAD ? p.pelvis : p.neck));
			p.far1[k] = Add(p.near1[k], Mul(up, 0.05f * s->height * p.scale));
			p.end[k] = Add(p.near1[k], Mul(up, 0.11f * s->height * p.scale));
		}
	}
	ed->v.frame = frame;
	return &p;
}

static float ToSegment(V3 p, V3 a, V3 b)
{
	const V3 ab = Sub(b, a);
	const float len = Dot(ab, ab);
	float t = len > 1e-6f ? Dot(Sub(p, a), ab) / len : 0;
	t = t < 0 ? 0 : (t > 1 ? 1 : t);
	return Len(Sub(p, Add(a, Mul(ab, t))));
}

// The part nearest to a point, -1 the trunk
static int PartAt(const Places& pl, V3 at)
{
	int best = -1;
	float dist = ToSegment(at, pl.pelvis, pl.neck) * 0.75f; // the trunk is thicker
	for (int k = 0; k < PART_N; k++)
	{
		if (!pl.has[k])
			continue;
		const float a = ToSegment(at, pl.near1[k], pl.far1[k]), b = ToSegment(at, pl.far1[k], pl.end[k]), d = a < b ? a : b;
		if (d < dist)
		{
			dist = d;
			best = k;
		}
	}
	return best;
}

static int PartOfHitgroup(int hitgroup)
{
	switch (hitgroup)
	{
	case HITGROUP_HEAD: return PART_HEAD;
	case HITGROUP_LEFTARM: return PART_ARML;
	case HITGROUP_RIGHTARM: return PART_ARMR;
	case HITGROUP_LEFTLEG: return PART_LEGL;
	case HITGROUP_RIGHTLEG: return PART_LEGR;
	}
	return -1;
}

static void Joint(Blow& b, const Places* pl, int part, V3 at)
{
	if (part <= PART_HEAD || pl == nullptr || !pl->has[part])
		return;
	b.joint[part] = (unsigned char)(Len(Sub(at, pl->far1[part])) < Len(Sub(at, pl->near1[part])) || ToSegment(at, pl->far1[part], pl->end[part]) < ToSegment(at, pl->near1[part], pl->far1[part])
											? LEVEL_FAR
											: LEVEL_NEAR);
}

// ---- with what ----------------------------------------------------------------------------------------------------------------------

static int WeaponOf(entvars_t* pevAttacker)
{
	if (glast_weaponid != -1)
		return glast_weaponid;
	CBaseEntity* pEnt = pevAttacker != nullptr ? CBaseEntity::Instance(pevAttacker) : nullptr;
	if (pEnt == nullptr || !pEnt->IsPlayer())
		return -1;
	CBasePlayerItem* pItem = static_cast<CBasePlayer*>(pEnt)->m_pActiveItem;
	return pItem != nullptr && pItem->m_iId == TSGUN_WEAPON_ID ? static_cast<CTSGun*>(pItem)->m_weaponType : -1;
}

static int KindOf(entvars_t* pevInflictor, entvars_t* pevAttacker, const Vector& vecVictim, int bits, bool& shot)
{
	shot = false;
	if ((bits & DMG_FALL) != 0)
		return KIND_FALL;
	if ((bits & (DMG_BLAST | DMG_MORTAR)) != 0)
		return KIND_BLAST;
	if ((bits & DMG_TSCLOSECOMBAT) != 0 || glast_closecombat)
		return KIND_OTHER;
	if ((bits & DMG_SLASH) != 0)
		return KIND_BLADE;
	const int weapon = WeaponOf(pevAttacker);
	const s_weapon_info* info = weapon > TSW_MELEE ? get_weapon_info((tsweapon_t)weapon) : nullptr;
	if ((bits & DMG_BULLET) != 0)
	{
		shot = true;
		if (info == nullptr || info->iCaliber == 0)
			return KIND_OTHER;
		if (info->iPellets > 1)
			return (pevAttacker->origin - vecVictim).Length() <= h9_gore_shotgun_range.value ? KIND_SHOTGUN : KIND_OTHER;
		return info->flDamage >= h9_gore_heavy_from.value ? KIND_HEAVY : KIND_OTHER;
	}
	if ((bits & DMG_CLUB) != 0)
	{
		// a thrown blade strikes by itself; the katana's cut is a club's in TS
		if (pevInflictor != nullptr && pevInflictor != pevAttacker && !FStringNull(pevInflictor->model) && strstr(STRING(pevInflictor->model), "kni") != nullptr)
			return KIND_BLADE;
		if (pevInflictor != nullptr && pevInflictor != pevAttacker && !FStringNull(pevInflictor->model) && strstr(STRING(pevInflictor->model), "katana") != nullptr)
			return KIND_BLADE;
		if (pevInflictor == pevAttacker && info != nullptr && info->iKnifeType != 0)
			return KIND_BLADE;
	}
	return KIND_OTHER;
}

// ---- the message --------------------------------------------------------------------------------------------------------------------

static bool Pay(int client, int bytes, bool hit)
{
	float& left = s_budget[client];
	if (s_budgetTime[client] != gpGlobals->time)
	{
		const float dt = gpGlobals->time - s_budgetTime[client];
		left += (dt > 0 && dt < 1 ? dt : 1) * BYTES_SECOND;
		left = left > BYTES_SECOND ? BYTES_SECOND : left;
		s_budgetTime[client] = gpGlobals->time;
		s_frameBytes[client] = 0;
	}
	if (s_frameBytes[client] + bytes > BYTES_FRAME || left < bytes + (hit ? HITS_LEAVE : 0.0f))
		return false;
	s_frameBytes[client] += bytes;
	left -= bytes;
	return true;
}

static int Signed8(float f)
{
	const int i = (int)floorf(f + 0.5f);
	return i < -127 ? -127 : (i > 127 ? 127 : i);
}

static void Tell(int what, edict_t* ed, const Victim& v, int blood, const Cuts* cuts, bool pieces, unsigned int seed, bool pile = false)
{
	if (gmsgH9Gore == 0)
		return;
	const Blow& b = v.blow;
	const int head = what | blood << 2 | (b.kind == KIND_BLAST ? GOREMSG_BLAST : 0) | (b.shot ? GOREMSG_SHOT : 0) | (b.kind == KIND_BLADE ? GOREMSG_BLADE : 0);
	const V3 dir = Unit(v.dir);
	const int yaw = (int)floorf(atan2f(dir.y, dir.x) / 6.2831853f * 256.0f + 0.5f) & 255, pitch = Signed8(asinf(dir.z < -1 ? -1 : (dir.z > 1 ? 1 : dir.z)) / 1.5707963f * 127.0f);
	float damage = b.trunk;
	for (int p = 0; p < PART_N; p++)
		damage += b.part[p];
	const int force = damage > 255 ? 255 : (int)damage;
	int bytes = GOREMSG_HIT_BYTES, off = (pieces ? GOREMSG_PIECES : 0) | (pile ? GOREMSG_PILE : 0);
	if (cuts != nullptr)
	{
		bytes = GOREMSG_CUT_BYTES + 3 * cuts->count;
		for (int p = 0; p < PART_N; p++)
			off |= cuts->level[p] << (2 * p);
	}
	const Places* pl = cuts != nullptr && cuts->count > 0 ? PlacesOf(ed) : nullptr;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_PLAYERS; i++)
	{
		CBaseEntity* pEnt = UTIL_PlayerByIndex(i);
		if (pEnt == nullptr || (pEnt->pev->flags & (FL_FAKECLIENT | FL_PROXY)) != 0)
			continue;
		const char* knows = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pEnt->edict()), "_h9gore");
		if (knows == nullptr || knows[0] < '1')
			continue;
		if (H9Instance_Apart(pEnt->pev, &ed->v)) // another instance's blood
			continue;
		if (pEnt->edict() != ed)
		{
			const Vector eye = pEnt->pev->origin + pEnt->pev->view_ofs;
			Vector around = eye;
			if (!ENGINE_CHECK_VISIBILITY(ed, ENGINE_SET_PVS(around)))
				continue;
		}
		if (!Pay(i, bytes + 2, cuts == nullptr))
			continue;
		MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, gmsgH9Gore, nullptr, pEnt->edict());
		WRITE_BYTE(head);
		WRITE_SHORT(v.e);
		WRITE_COORD(v.at.x);
		WRITE_COORD(v.at.y);
		WRITE_COORD(v.at.z);
		WRITE_BYTE(yaw);
		WRITE_CHAR(pitch);
		WRITE_BYTE(force);
		if (cuts != nullptr)
		{
			WRITE_SHORT(seed);
			WRITE_SHORT(off);
			for (int p = 0; p < PART_N; p++)
			{
				if (cuts->level[p] == 0)
					continue;
				V3 from = v.at;
				if (pl != nullptr && pl->has[p])
					from = p != PART_HEAD && cuts->level[p] == LEVEL_FAR ? pl->far1[p] : pl->near1[p];
				const V3 rel = Mul(Sub(from, v.at), 0.5f);
				WRITE_CHAR(Signed8(rel.x));
				WRITE_CHAR(Signed8(rel.y));
				WRITE_CHAR(Signed8(rel.z));
			}
		}
		H9FarSpot_Write(v.at);
		MESSAGE_END();
	}
}

// ---- the blow -----------------------------------------------------------------------------------------------------------------------

// Where a blast was: what went off, if that is a thing of its own; a blast that was told of now (H9Gore_Blast) when it is that one, or when
// only who did it is known; else beside him, on the side it came from. Never the victim or the one who did it
static V3 PlaceOfBlast(const Victim& v, const edict_t* ed, entvars_t* pevInflictor)
{
	const edict_t* in = pevInflictor != nullptr ? pevInflictor->pContainingEntity : nullptr;
	const bool thing = in != nullptr && in != ed && IndexOf(in) > gpGlobals->maxClients;
	V3 at = Sub(v.at, Mul(Unit(v.dir), 64));
	if (thing)
		at = From(in->v.solid == SOLID_BSP ? (in->v.absmin + in->v.absmax) * 0.5f : in->v.origin);
	if (s_blastTime == gpGlobals->time && (!thing || Len(Sub(at, From(s_blastAt))) < 128.0f))
		at = From(s_blastAt);
	return at;
}

// The model's parts, what is gone, and for a blast how near to it each part was
static void Fill(Victim& v, edict_t* ed, entvars_t* pevInflictor)
{
	Blow& b = v.blow;
	const Places* pl = PlacesOf(ed);
	b.maxHealth = v.maxHealth;
	b.chance = v.chance;
	b.corpse = v.dead;
	b.droid = v.droid;
	b.offAsCorpse = v.offAsCorpse;
	for (int p = 0; p < PART_N; p++)
	{
		b.has[p] = pl != nullptr && pl->has[p];
		b.off[p] = v.st.level[p];
		b.near01[p] = 0;
	}
	b.away = b.close = 0;
	if (b.kind != KIND_BLAST)
		return;
	const V3 from = PlaceOfBlast(v, ed, pevInflictor);
	if (pl == nullptr)
	{
		const float far1 = Len(Sub(From((ed->v.absmin + ed->v.absmax) * 0.5f), from));
		b.away = BlastAway(far1);
		b.close = BlastClose(far1);
		return;
	}
	float dist[PART_N], least = 1e9f;
	const float trunk = ToSegment(from, pl->pelvis, pl->neck);
	for (int p = 0; p < PART_N; p++)
	{
		if (!pl->has[p])
			continue;
		dist[p] = Len(Sub(Mul(Add(pl->near1[p], pl->end[p]), 0.5f), from));
		least = dist[p] < least ? dist[p] : least;
	}
	for (int p = 0; p < PART_N; p++)
	{
		if (!pl->has[p])
			continue;
		const float n = 1.0f - (dist[p] - least) / (0.45f * pl->skel->height * pl->scale);
		b.near01[p] = n < 0 ? 0 : n;
		Joint(b, pl, p, from);
	}
	least = trunk < least ? trunk : least;
	b.away = BlastAway(least);
	b.close = BlastClose(least);
	const V3 middle = Mul(Add(pl->pelvis, pl->neck), 0.5f), out = Sub(middle, from);
	v.at = middle;
	v.dir = Len(out) > 1.0f ? Unit(Add(Unit(out), Vec(0, 0, 0.35f))) : Vec(0, 0, 1);
}

static void Log(const char* what, edict_t* ed, const Victim& v, const Cuts* cuts, bool pieces, bool pile)
{
	if (h9_gore_log.value == 0)
		return;
	static const char* const kinds[KIND_N] = {"blade", "heavy", "shotgun", "blast", "other", "fall"};
	static const char* const parts[PART_N] = {"head", "left arm", "right arm", "left leg", "right leg"};
	static const char* const bloods[BLOOD_N] = {"red", "green", "oil", "none", "yellow"};
	const Blow& b = v.blow;
	char off[160] = "nothing";
	if (cuts != nullptr && cuts->count > 0)
	{
		off[0] = 0;
		for (int p = 0; p < PART_N; p++)
			if (cuts->level[p] != 0)
				sprintf(off + strlen(off), "%s%s (%s)", off[0] != 0 ? ", " : "", parts[p],
					p == PART_HEAD ? (cuts->level[p] == HEAD_BURST ? "burst" : "cut") : (cuts->level[p] == LEVEL_FAR ? "far joint" : "near joint"));
	}
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_gore: %s %d %s by %s%s: head %.0f arms %.0f %.0f legs %.0f %.0f trunk %.0f of %.0f, blood %s: off %s%s%s; word %08x\n", what, v.e,
		FStringNull(ed->v.netname) ? STRING(ed->v.classname) : STRING(ed->v.netname), kinds[b.kind], b.shot ? " shot" : "", b.part[0], b.part[1], b.part[2], b.part[3], b.part[4],
		b.trunk, b.maxHealth, bloods[v.st.blood], off, pieces ? ", pieces" : "", pile ? ", pile" : "", (unsigned int)PackState(v.st)));
}

// The answer: of the killing blow, or of a hit on a body
static void Decide(Victim& v, edict_t* ed, int what)
{
	const Blow& b = v.blow;
	const unsigned int seed = v.seed;
	Cuts cuts;
	memset(&cuts, 0, sizeof(cuts));
	if (v.st.pile)
	{
		if (gpGlobals->time < v.nextHit && v.nextHit - gpGlobals->time <= HIT_EVERY)
			return;
		v.nextHit = gpGlobals->time + HIT_EVERY;
		Tell(what, ed, v, v.st.blood, &cuts, false, seed);
		return;
	}
	if (v.cut)
		return; // a volley takes off what it takes off once; its dice are the same for every pellet, the damage grows
	const Numbers n = Now();
	bool pieces = false, pile = false;
	if (Allowed("violence_hgibs", "violence_agibs", v.st.blood))
	{
		cuts = Roll(b, n, seed);
		pile = Worn(b, n, v.taken, cuts);
		if (what == GOREMSG_DEATH && s_burstTime == gpGlobals->time)
		{
			// how far the blast was from his box
			const Vector lo = ed->v.absmin, hi = ed->v.absmax;
			Vector to;
			for (int k = 0; k < 3; k++)
				to[k] = s_burstAt[k] < lo[k] ? lo[k] - s_burstAt[k] : (s_burstAt[k] > hi[k] ? s_burstAt[k] - hi[k] : 0.0f);
			pile |= Burst(b, n, ed == s_burstOn, to.Length(), s_burstInner, s_burstChance, seed, cuts);
		}
		// a creature with nothing to lose loses pieces, by the same numbers, as if the blow had found a limb
		bool any = false;
		for (int p = 0; p < PART_N; p++)
			any |= b.has[p];
		if (!any && !pile)
		{
			Blow whole = b;
			whole.has[PART_ARML] = true;
			whole.near01[PART_ARML] = 1;
			whole.part[PART_ARML] += whole.trunk;
			whole.trunk = 0;
			pieces = Roll(whole, n, seed).count > 0;
		}
	}
	for (int p = 0; p < PART_N; p++)
		if (cuts.level[p] != 0)
		{
			v.st.level[p] = cuts.level[p];
			if (what == GOREMSG_BODY)
				v.offAsCorpse++;
		}
	if (pile)
	{
		v.st.pile = v.st.bled = true;
		for (unsigned char& level : v.st.level)
			level = level != 0 ? level : LEVEL_NEAR; // what its model never had
	}
	v.cut = cuts.count > 0 || pieces || pile;
	if (what == GOREMSG_BODY && !v.cut)
	{
		if (gpGlobals->time < v.nextHit && v.nextHit - gpGlobals->time <= HIT_EVERY)
			return;
		v.nextHit = gpGlobals->time + HIT_EVERY;
	}
	Log(what == GOREMSG_BODY ? "body" : "death", ed, v, &cuts, pieces, pile);
	Tell(what, ed, v, v.st.blood, &cuts, pieces, seed, pile);
}

// A blow that is about to be taken (or a hit on a body). The hits of one volley that come one by one are one blow
static void TakeBlow(Victim& v, edict_t* ed, entvars_t* pevInflictor, entvars_t* pevAttacker, const float* part, float trunk, int bits)
{
	bool shot;
	const int kind = KindOf(pevInflictor, pevAttacker, ed->v.origin, bits, shot);
	Blow& b = v.blow;
	if (v.blowTime != gpGlobals->time || b.kind != kind || b.corpse != v.dead)
	{
		unsigned char joint[PART_N];
		memcpy(joint, b.joint, sizeof(joint));
		memset(&b, 0, sizeof(b));
		memcpy(b.joint, joint, sizeof(joint));
		b.kind = kind;
		b.shot = shot;
		v.wear.Age(gpGlobals->time);
		b.before = v.wear;
		v.blowTime = gpGlobals->time;
		v.seed = NewSeed();
		v.cut = false;
	}
	for (int p = 0; p < PART_N; p++)
	{
		b.part[p] += part[p];
		v.wear.part[p] += part[p];
	}
	b.trunk += trunk;
	v.wear.trunk += trunk;
	Fill(v, ed, pevInflictor);
	if (v.dead && !v.st.pile)
		Count(v.taken, b, part, trunk, Now().fist);
}

static bool Bleeds(int bits) { return (bits & (DMG_BULLET | DMG_SLASH | DMG_CLUB | DMG_BLAST | DMG_MORTAR | DMG_FALL | DMG_CRUSH)) != 0; }

// A blow of which no trace says where it landed (a monster's claws): a part by lot, two times in five the trunk
static int PartByLot(const edict_t* ed)
{
	Dice dice(NewSeed() + IndexOf(ed));
	const float f = dice.F01();
	return f < 0.4f ? -1 : (f < 0.5f ? PART_HEAD : PART_ARML + (int)((f - 0.5f) * 7.999f));
}

static void AliveHit(Victim& v, edict_t* ed)
{
	if (gpGlobals->time < v.nextHit && v.nextHit - gpGlobals->time <= HIT_EVERY)
		return;
	v.nextHit = gpGlobals->time + HIT_EVERY;
	Tell(GOREMSG_HIT, ed, v, v.st.blood, nullptr, false, 0);
}

// ---- bodies that lie as ragdolls ----------------------------------------------------------------------------------------------------------

// The games' ragdolls (cl_dll/h9_ragdoll_solve.h): the trunk is kept within LEASH across of where it began against the entity, from
// LEASH_DOWN under the entity's origin to LEASH_UP over it
static const float RD_LEASH = 28.0f, RD_LEASH_UP = 24.0f, RD_LEASH_DOWN = 72.0f;

// Whether the games show this body as a ragdoll (h9_ragdoll on): a dead player of human shape (his death sequence starts one), his body
// (deadcorpse), and a creature of human shape that died (its death sequence starts one, or the killing blow), but none whose model is
// on the ragdolls' blacklist (NoRagdoll)
static bool Ragdolled(const Victim& v, edict_t* ed)
{
	if (h9_ragdoll.value == 0 || !v.dead || ed == nullptr || ed->free || (ed->v.effects & EF_NODRAW) != 0 || ed->v.modelindex == 0)
		return false;
	const Known* k = KnownOf(ed);
	if (k == nullptr || !k->rig)
		return false;
	if (v.e >= 1 && v.e <= gpGlobals->maxClients)
		return ed->v.deadflag != DEAD_NO;
	return ed->v.renderfx == kRenderFxDeadPlayer || (v.ragdoll && !NoRagdoll(STRING(ed->v.model)));
}

// Where a body that lies as a ragdoll may be: a box round its entity, as wide as the leash and half the body's size each way, from the
// floor under it to as high as a body that lies reaches; as high as the leash and half the body over the entity while it may still be
// falling (two seconds from the death) or when the entity is in the air. lo and hi: the box
static void Room(Victim& v, edict_t* ed, float size, V3& lo, V3& hi)
{
	const V3 o = From(ed->v.origin);
	if (!v.floorOk || Len(Sub(o, v.floorFor)) > 1.0f)
	{
		TraceResult tr;
		UTIL_TraceLine(ed->v.origin, ed->v.origin - Vector(0, 0, RD_LEASH_DOWN + size), ignore_monsters, ed, &tr);
		v.floorZ = tr.flFraction < 1.0f ? tr.vecEndPos.z : o.z - RD_LEASH_DOWN - 0.5f * size;
		v.floorFor = o;
		v.floorOk = true;
	}
	const float across = RD_LEASH + 0.55f * size;
	const bool falling = (v.diedTime >= 0 && gpGlobals->time - v.diedTime < 2.0f) || o.z - v.floorZ > 0.75f * size;
	lo = Vec(o.x - across, o.y - across, v.floorZ - 2.0f);
	hi = Vec(o.x + across, o.y + across, falling ? o.z + RD_LEASH_UP + 0.5f * size : v.floorZ + 0.4f * size);
}

// Where the line from a to b goes into the box lo..hi and out of it (0..1 along it); false: it does not
static bool Through(V3 a, V3 b, V3 lo, V3 hi, float& in, float& out)
{
	in = 0.0f;
	out = 1.0f;
	const float A[3] = {a.x, a.y, a.z}, D[3] = {b.x - a.x, b.y - a.y, b.z - a.z}, L[3] = {lo.x, lo.y, lo.z}, H[3] = {hi.x, hi.y, hi.z};
	for (int k = 0; k < 3; k++)
	{
		if (fabsf(D[k]) < 1e-6f)
		{
			if (A[k] < L[k] || A[k] > H[k])
				return false;
			continue;
		}
		float t0 = (L[k] - A[k]) / D[k], t1 = (H[k] - A[k]) / D[k];
		if (t0 > t1)
		{
			const float s = t0;
			t0 = t1;
			t1 = s;
		}
		in = t0 > in ? t0 : in;
		out = t1 < out ? t1 : out;
		if (in > out)
			return false;
	}
	return true;
}

// ---- players ------------------------------------------------------------------------------------------------------------------------

void H9Gore_Hit(CBasePlayer* pPlayer, entvars_t* pevAttacker, float flDamage, const Vector& vecDir, const TraceResult* ptr, int bitsDamageType)
{
	if (!On() || flDamage <= 0)
		return;
	edict_t* ed = pPlayer->edict();
	if (PlayerMachine(pPlayer) == MACHINE_MECH)
		return;
	Victim* v = FindOrMake(ed);
	if (v == nullptr)
		return;
	const bool blast = (bitsDamageType & (DMG_BLAST | DMG_MORTAR)) != 0;
	const int part = blast ? -1 : PartOfHitgroup(ptr->iHitgroup);
	const float len = vecDir.Length();
	v->at = From(ptr->vecEndPos);
	v->dir = len > 0 ? Mul(From(vecDir), 1.0f / len) : Vec(0, 0, 1);
	Joint(v->blow, part > PART_HEAD ? PlacesOf(ed) : nullptr, part, v->at);

	if (!pPlayer->IsAlive()) // he lies there, his entity still solid: a hit on a body
	{
		if (!v->dead || v->diedTime == gpGlobals->time)
			return; // the rest of the volley that killed him
		if (Ragdolled(*v, ed))
			return; // he lies as a ragdoll, not as his hit boxes: H9Gore_Line takes the shot by its line
		float parts[PART_N] = {0, 0, 0, 0, 0};
		if (part >= 0)
			parts[part] = flDamage;
		TakeBlow(*v, ed, pevAttacker, pevAttacker, parts, part >= 0 ? 0 : flDamage, bitsDamageType);
		Decide(*v, ed, GOREMSG_BODY);
		return;
	}
	if (v->pendTime != gpGlobals->time)
	{
		memset(v->pend, 0, sizeof(v->pend));
		v->pendTrunk = 0;
		v->pendTime = gpGlobals->time;
	}
	if (part >= 0)
		v->pend[part] += flDamage;
	else
		v->pendTrunk += flDamage;
}

void H9Gore_Damage(CBasePlayer* pPlayer, entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	if (!On() || flDamage < 1 || pPlayer->pev->takedamage == DAMAGE_NO || (pPlayer->pev->flags & FL_GODMODE) != 0)
		return;
	edict_t* ed = pPlayer->edict();
	Victim* v = FindOrMake(ed);
	if (v == nullptr)
		return;
	const int machine = PlayerMachine(pPlayer);
	if (machine == MACHINE_MECH)
	{
		Nothing(*v, ed);
		return;
	}
	if (v->dead) // he lives again
	{
		v->dead = false;
		v->offAsCorpse = 0;
		memset(&v->taken, 0, sizeof(v->taken));
		memset(&v->st, 0, sizeof(v->st));
		memset(&v->wear, 0, sizeof(v->wear));
	}
	v->maxHealth = pPlayer->pev->max_health > 100 ? pPlayer->pev->max_health : 100;
	v->droid = machine == MACHINE_DROID;
	v->st.blood = v->droid ? BLOOD_OIL : BLOOD_RED;
	v->st.bled = Bleeds(bitsDamageType);
	float traced = v->pendTime == gpGlobals->time ? v->pendTrunk : 0;
	for (int p = 0; p < PART_N && v->pendTime == gpGlobals->time; p++)
		traced += v->pend[p];
	float parts[PART_N] = {0, 0, 0, 0, 0};
	float trunk = 0;
	if (traced > 0)
	{
		// the hits added up are what came here, less what the armour kept
		const float scale = flDamage / traced;
		for (int p = 0; p < PART_N; p++)
			parts[p] = v->pend[p] * scale;
		trunk = v->pendTrunk * scale;
	}
	else
	{
		const int part = (bitsDamageType & (DMG_BLAST | DMG_MORTAR | DMG_FALL | DMG_CRUSH)) == 0 && Bleeds(bitsDamageType) ? PartByLot(ed) : -1;
		(part >= 0 ? parts[part] : trunk) = flDamage;
		const Places* pl = PlacesOf(ed);
		v->at = pl != nullptr && part >= 0 && pl->has[part] ? pl->far1[part] : From(pPlayer->Center());
		const Vector away = pevAttacker != nullptr ? pPlayer->pev->origin - pevAttacker->origin : Vector(0, 0, 1);
		v->dir = away.Length() > 1 ? Unit(From(away)) : Vec(0, 0, -1);
		if (part > PART_HEAD)
			v->blow.joint[part] = LEVEL_FAR;
		if ((bitsDamageType & DMG_FALL) != 0)
		{
			// on the legs, at the knees; it came from below
			trunk = 0;
			parts[PART_LEGL] = parts[PART_LEGR] = 0.5f * flDamage;
			v->blow.joint[PART_LEGL] = v->blow.joint[PART_LEGR] = LEVEL_FAR;
			v->dir = Vec(0, 0, -1);
		}
	}
	v->pendTime = -1;
	TakeBlow(*v, ed, pevInflictor, pevAttacker, parts, trunk, bitsDamageType);
	if (Bleeds(bitsDamageType) && (bitsDamageType & DMG_FALL) == 0 && (int)flDamage < pPlayer->pev->health)
		AliveHit(*v, ed);
}

bool H9Gore_MachineHit(CBasePlayer* pPlayer, const Vector& vecAt, const Vector& vecDir, float flDamage, bool armored)
{
	if (!On())
		return false;
	const int machine = PlayerMachine(pPlayer);
	if (machine == MACHINE_NOT)
		return false;
	for (int i = 1; i <= gpGlobals->maxClients && armored; i++)
	{
		CBaseEntity* pEnt = UTIL_PlayerByIndex(i);
		if (pEnt == nullptr || (pEnt->pev->flags & (FL_FAKECLIENT | FL_PROXY)) != 0)
			continue;
		// PTakeDam with no damage is the smoke alone; a client without the gore's userinfo key would bleed at it
		const char* knows = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pEnt->edict()), "_h9gore");
		Vector around = pEnt->pev->origin + pEnt->pev->view_ofs;
		if (knows == nullptr || knows[0] == 0 || H9Instance_Apart(pEnt->pev, pPlayer->pev) || !ENGINE_CHECK_VISIBILITY(pPlayer->edict(), ENGINE_SET_PVS(around)))
			continue;
		MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, gmsgTSTakeDamage, nullptr, pEnt->edict());
		WRITE_COORD(vecAt.x);
		WRITE_COORD(vecAt.y);
		WRITE_COORD(vecAt.z);
		WRITE_COORD(vecDir.x);
		WRITE_COORD(vecDir.y);
		WRITE_COORD(vecDir.z);
		WRITE_BYTE(128);
		H9FarSpot_Write(vecAt);
		MESSAGE_END();
	}
	if (machine == MACHINE_DROID)
		UTIL_BloodDrips(vecAt, vecDir, 0, (int)flDamage); // the palette's first colours: black to dark grey
	return true;
}

void H9Gore_Died(CBasePlayer* pPlayer)
{
	if (!On())
		return;
	edict_t* ed = pPlayer->edict();
	Victim* v = FindOrMake(ed);
	if (v == nullptr)
		return;
	if (PlayerMachine(pPlayer) == MACHINE_MECH)
	{
		Nothing(*v, ed);
		return;
	}
	const bool blow = v->blowTime == gpGlobals->time && !v->blow.corpse;
	const unsigned char blood = v->st.blood;
	const bool bled = blow && v->st.bled && Allowed("violence_hblood", "violence_ablood", blood);
	memset(&v->st, 0, sizeof(v->st));
	v->st.blood = blood;
	v->st.bled = bled;
	v->offAsCorpse = 0;
	memset(&v->taken, 0, sizeof(v->taken));
	if (blow) // else he was killed by no blow: the map, an admin, his own word
		Decide(*v, ed, GOREMSG_DEATH);
	v->dead = true;
	v->diedTime = gpGlobals->time;
}

void H9Gore_Corpse(CBasePlayer* pPlayer, CBaseEntity* pCorpse)
{
	if (!On() || pCorpse == nullptr)
		return;
	const Victim* v = Find(pPlayer->edict());
	if (v == nullptr || !v->dead || !Holds(*v, pPlayer->edict()))
		return;
	const Victim was = *v;
	Victim* body = FindOrMake(pCorpse->edict());
	if (body == nullptr)
		return;
	body->dead = true;
	body->st = was.st;
	body->offAsCorpse = was.offAsCorpse;
	body->taken = was.taken;
	body->maxHealth = was.maxHealth;
	body->chance = was.chance;
	body->droid = was.droid;
	body->diedTime = was.diedTime;
}

// ---- the state ----------------------------------------------------------------------------------------------------------------------

int H9Gore_Word(const edict_t* pEdict, bool player)
{
	if (!On())
		return 0;
	const Victim* v = Find(pEdict);
	if (v == nullptr || !Holds(*v, pEdict))
		return 0;
	if (player)
	{
		if (pEdict->v.deadflag == DEAD_NO)
		{
			if (v->st.blood == BLOOD_NONE || pEdict->v.health > h9_gore_drips.value || pEdict->v.health <= 0 || !Allowed("violence_hblood", "violence_ablood", v->st.blood))
				return 0;
			State drips;
			memset(&drips, 0, sizeof(drips));
			drips.drips = true;
			drips.blood = v->st.blood;
			return PackState(drips);
		}
		if (!v->dead)
			return 0;
	}
	return v->dead && pEdict->v.deadflag != DEAD_NO ? PackState(v->st) : 0;
}

// ---- bodies on the ground -----------------------------------------------------------------------------------------------------------

// The nearest approach of two segments; where on the first (0..1)
static float Between(V3 a, V3 b, V3 c, V3 d, float& on)
{
	const V3 u = Sub(b, a), v = Sub(d, c), w = Sub(a, c);
	const float uu = Dot(u, u), uv = Dot(u, v), vv = Dot(v, v), uw = Dot(u, w), vw = Dot(v, w), den = uu * vv - uv * uv;
	float s = den > 1e-6f ? (uv * vw - vv * uw) / den : 0;
	s = s < 0 ? 0 : (s > 1 ? 1 : s);
	float t = vv > 1e-6f ? (uv * s + vw) / vv : 0;
	t = t < 0 ? 0 : (t > 1 ? 1 : t);
	s = uu > 1e-6f ? (uv * t - uw) / uu : 0;
	s = s < 0 ? 0 : (s > 1 ? 1 : s);
	on = s;
	return Len(Sub(Add(a, Mul(u, s)), Add(c, Mul(v, t))));
}

static edict_t* BodyOf(const Victim& v)
{
	if (v.e <= gpGlobals->maxClients || !v.dead)
		return nullptr;
	edict_t* ed = INDEXENT(v.e);
	if (ed == nullptr || ed->free || !Holds(v, ed) || (ed->v.effects & EF_NODRAW) != 0 || ed->v.modelindex == 0)
		return nullptr;
	return ed;
}

// ---- where a player's game has a body that lies as its ragdoll ---------------------------------------------------------------------------

// A game whose ragdoll of a body has come to rest tells the server where its points lie (the command h9rp, cl_dll/h9_ragdoll.cpp): 16
// points (h9rag's Point: pelvis, spine, neck, head, shoulders, elbows, wrists, hips, knees, ankles) against the entity's origin then. That
// player's shots, blades and blows on the body are then taken on those points, as a body's death pose is taken, while the entity is
// where it was. Every game's ragdoll lies a little otherwise, so each player's own; a bot's, and a game that tells nothing, are taken by
// the room (H9Gore_Line). Points out of the room the ragdoll may be in are not taken
static const int SEEN_POINTS = 16, SEEN_PER = 8;
enum
{
	SP_PELVIS = 0, SP_SPINE, SP_NECK, SP_HEAD, SP_SHOULDER_L, SP_SHOULDER_R, SP_ELBOW_L, SP_ELBOW_R, SP_WRIST_L, SP_WRIST_R, SP_HIP_L, SP_HIP_R,
	SP_KNEE_L, SP_KNEE_R, SP_ANKLE_L, SP_ANKLE_R
};
struct Seen
{
	int e, serial;
	float time;
	V3 origin;
	V3 pt[SEEN_POINTS];
};
static Seen s_seen[MAX_PLAYERS + 1][SEEN_PER];

// The body e as player me's game has it, if the entity is where it was then
static const Seen* SeenBy(entvars_t* pevAttacker, edict_t* ed)
{
	const int me = pevAttacker != nullptr ? ENTINDEX(ENT(pevAttacker)) : 0;
	if (me < 1 || me > gpGlobals->maxClients || me > MAX_PLAYERS)
		return nullptr;
	for (const Seen& s : s_seen[me])
		if (s.time > 0 && s.e == IndexOf(ed) && s.serial == ed->serialnumber && Len(Sub(s.origin, From(ed->v.origin))) <= 2.0f)
			return &s;
	return nullptr;
}

bool H9Gore_ClientCommand(edict_t* pEntity)
{
	if (strcmp(CMD_ARGV(0), "h9rp") != 0)
		return false;
	const int me = IndexOf(pEntity);
	if (!On() || h9_ragdoll.value == 0 || CMD_ARGC() < 2 || me < 1 || me > MAX_PLAYERS)
		return true;
	// one argument: the entity, its origin, then the points (whole units against the origin)
	const int count = 4 + 3 * SEEN_POINTS;
	float n[count];
	int got = 0;
	for (const char* s = CMD_ARGV(1); got < count;)
	{
		char* end;
		const float f = strtof(s, &end);
		if (end == s)
			break;
		n[got++] = f;
		s = end;
	}
	const int e = (int)n[0];
	if (got != count || e <= 0 || e >= gpGlobals->maxEntities)
		return true;
	edict_t* ed = INDEXENT(e);
	Victim* v = ed != nullptr && !ed->free ? Find(ed) : nullptr;
	const Places* pl = v != nullptr && Ragdolled(*v, ed) ? PlacesOf(ed) : nullptr;
	const V3 origin = Vec(n[1], n[2], n[3]);
	if (pl == nullptr || Len(Sub(origin, From(ed->v.origin))) > 2.0f)
		return true;
	V3 lo, hi;
	Room(*v, ed, pl->skel->height * pl->scale, lo, hi);
	Seen got1;
	got1.e = e;
	got1.serial = ed->serialnumber;
	got1.time = gpGlobals->time;
	got1.origin = origin;
	for (int i = 0; i < SEEN_POINTS; i++)
	{
		got1.pt[i] = Add(origin, Vec(n[4 + 3 * i], n[5 + 3 * i], n[6 + 3 * i]));
		const V3& p = got1.pt[i];
		if (p.x < lo.x - 16 || p.y < lo.y - 16 || p.z < lo.z - 16 || p.x > hi.x + 16 || p.y > hi.y + 16 || p.z > hi.z + 16)
			return true;
	}
	Seen* to = &s_seen[me][0];
	for (Seen& s : s_seen[me])
	{
		if (s.e == e)
		{
			to = &s;
			break;
		}
		if (s.time < to->time)
			to = &s;
	}
	*to = got1;
	if (h9_gore_log.value != 0)
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_gore: player %d sees body %d lie, pelvis at %.0f %.0f %.0f\n", me, e, got1.pt[0].x, got1.pt[0].y, got1.pt[0].z));
	return true;
}

void H9Gore_Line(const Vector& vecFrom, const Vector& vecTo, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	if (!On() || flDamage <= 0)
		return;
	const V3 from = From(vecFrom), to = From(vecTo);
	const bool blade = (bitsDamageType & DMG_BULLET) == 0;
	Victim* best = nullptr;
	int bestPart = -1;
	float bestOn = 2;
	V3 bestAt = from;
	const Seen* bestSeen = nullptr; // the best is on the points a game told of
	bool seenFar = false;
	// the dead players who still lie there themselves (the death camera) only while ragdolls are on: else their hit boxes have the shot
	const int first = h9_ragdoll.value != 0 ? 1 : MAX_PLAYERS + 1;
	for (int i = first; i < MAX_PLAYERS + 1 + MAX_OTHERS; i++)
	{
		if (i <= MAX_PLAYERS && i > gpGlobals->maxClients)
			continue;
		Victim& v = s_victims[i];
		edict_t* ed = nullptr;
		if (i <= MAX_PLAYERS)
		{
			ed = v.e == i && v.dead ? INDEXENT(i) : nullptr;
			ed = ed != nullptr && !ed->free && Holds(v, ed) && Ragdolled(v, ed) ? ed : nullptr;
		}
		else
			ed = v.e > 0 ? BodyOf(v) : nullptr;
		const Skel* skel = ed != nullptr ? SkeletonOf(ed) : nullptr;
		const float scale = ed != nullptr && ed->v.scale > 0 ? ed->v.scale : 1.0f;
		if (skel == nullptr || ToSegment(From(ed->v.origin), from, to) > 1.3f * skel->height * scale + RD_LEASH)
			continue;
		const Places* pl = PlacesOf(ed);
		if (pl == nullptr)
			continue;
		const float size = pl->skel->height * pl->scale, reach = size * (blade ? 0.14f : 0.055f);
		float on;
		const Seen* seen = Ragdolled(v, ed) ? SeenBy(pevAttacker, ed) : nullptr;
		if (seen != nullptr)
		{
			// where the shooter's own game has it lie: as a body's death pose, on its points
			static const int limb[PART_N][3] = {{SP_NECK, SP_HEAD, -1}, {SP_SHOULDER_L, SP_ELBOW_L, SP_WRIST_L}, {SP_SHOULDER_R, SP_ELBOW_R, SP_WRIST_R},
				{SP_HIP_L, SP_KNEE_L, SP_ANKLE_L}, {SP_HIP_R, SP_KNEE_R, SP_ANKLE_R}};
			const V3* q = seen->pt;
			float on2 = 2;
			const float lower = Between(from, to, q[SP_PELVIS], q[SP_SPINE], on), upper = Between(from, to, q[SP_SPINE], q[SP_NECK], on2);
			const float trunk = lower < upper ? lower : upper;
			on = lower < upper ? on : on2;
			if (trunk < reach * 1.6f && on < bestOn)
			{
				best = &v;
				bestPart = -1;
				bestOn = on;
				bestAt = Add(from, Mul(Sub(to, from), on));
				seenFar = false;
			}
			for (int p = 0; p < PART_N; p++)
			{
				if (v.st.pile || !pl->has[p] || v.st.level[p] == LEVEL_NEAR || (p == PART_HEAD && v.st.level[p] != 0))
					continue;
				const V3 a1 = q[limb[p][0]], b1 = q[limb[p][1]], c1 = limb[p][2] >= 0 ? q[limb[p][2]] : Add(b1, Mul(Sub(b1, a1), 0.6f));
				const float a = Between(from, to, a1, b1, on), b = Between(from, to, b1, c1, on2);
				const bool far2 = b < a;
				if ((far2 ? b : a) < reach && (far2 ? on2 : on) < bestOn)
				{
					best = &v;
					bestPart = p;
					bestOn = far2 ? on2 : on;
					bestAt = Add(from, Mul(Sub(to, from), bestOn));
					seenFar = far2;
				}
			}
			bestSeen = best == &v ? seen : bestSeen;
			continue;
		}
		if (Ragdolled(v, ed))
		{
			// it lies where each game's ragdoll has it: a line through the room the ragdoll may be in is a hit, on the part of the server's
			// pose nearest to the line, the place of the hit on the line where it passes that part (the games put it on their ragdolls)
			V3 lo, hi;
			float in, out;
			Room(v, ed, size, lo, hi);
			if (!Through(from, to, lo, hi, in, out) || in >= bestOn)
				continue;
			int part = -1;
			float near1 = Between(from, to, pl->pelvis, pl->neck, on) * 0.75f, at = on; // the trunk is thicker
			for (int p = 0; p < PART_N; p++)
			{
				if (v.st.pile || !pl->has[p] || v.st.level[p] == LEVEL_NEAR || (p == PART_HEAD && v.st.level[p] != 0))
					continue;
				float on2 = 2;
				const float a = Between(from, to, pl->near1[p], pl->far1[p], on), b = Between(from, to, pl->far1[p], pl->end[p], on2);
				if ((a < b ? a : b) < near1)
				{
					near1 = a < b ? a : b;
					part = p;
					at = a < b ? on : on2;
				}
			}
			at = at < in ? in : (at > out ? out : at);
			bestSeen = nullptr;
			best = &v;
			bestPart = part;
			bestOn = in;
			bestAt = Add(from, Mul(Sub(to, from), at));
			continue;
		}
		// the trunk first: it covers what lies behind it
		if (Between(from, to, pl->pelvis, pl->neck, on) < reach * 1.6f && on < bestOn)
		{
			best = &v;
			bestPart = -1;
			bestOn = on;
			bestAt = Add(from, Mul(Sub(to, from), on));
		}
		for (int p = 0; p < PART_N; p++)
		{
			if (v.st.pile || !pl->has[p] || v.st.level[p] == LEVEL_NEAR || (p == PART_HEAD && v.st.level[p] != 0))
				continue;
			float on2 = 2;
			const float a = Between(from, to, pl->near1[p], pl->far1[p], on), b = Between(from, to, pl->far1[p], pl->end[p], on2);
			const bool far2 = b < a;
			if ((far2 ? b : a) < reach && (far2 ? on2 : on) < bestOn)
			{
				best = &v;
				bestPart = p;
				bestOn = far2 ? on2 : on;
				bestAt = Add(from, Mul(Sub(to, from), bestOn));
			}
		}
	}
	if (best == nullptr)
		return;
	edict_t* ed = INDEXENT(best->e);
	best->at = bestAt;
	best->dir = Unit(Sub(to, from));
	best->used = gpGlobals->time;
	if (bestSeen != nullptr && bestSeen->e == best->e && bestPart > PART_HEAD)
		best->blow.joint[bestPart] = seenFar ? LEVEL_FAR : LEVEL_NEAR;
	else
		Joint(best->blow, PlacesOf(ed), bestPart, best->at);
	float parts[PART_N] = {0, 0, 0, 0, 0};
	if (bestPart >= 0)
		parts[bestPart] = flDamage;
	TakeBlow(*best, ed, pevAttacker, pevAttacker, parts, bestPart >= 0 ? 0 : flDamage, bitsDamageType);
	Decide(*best, ed, GOREMSG_BODY);
}

void H9Gore_Burst(const Vector& vecAt, float flInner, float flChance, CBaseEntity* pDirect)
{
	s_burstTime = gpGlobals->time;
	s_burstAt = vecAt;
	s_burstInner = flInner;
	s_burstChance = flChance;
	s_burstOn = pDirect != nullptr ? pDirect->edict() : nullptr;
}

void H9Gore_Blast(const Vector& vecAt, float flDamage, float flInner, float flOuter)
{
	if (!On())
		return;
	s_blastTime = gpGlobals->time;
	s_blastAt = vecAt;
	for (int i = MAX_PLAYERS + 1; i < MAX_PLAYERS + 1 + MAX_OTHERS; i++)
	{
		Victim& v = s_victims[i];
		edict_t* ed = v.e > 0 ? BodyOf(v) : nullptr;
		if (ed == nullptr)
			continue;
		const Vector at = ed->v.origin;
		const float dist = (at - vecAt).Length();
		if (dist >= flOuter || dist > 800)
			continue;
		const float damage = dist <= flInner || flOuter <= flInner ? flDamage : flDamage * (1.0f - (dist - flInner) / (flOuter - flInner));
		TraceResult tr;
		UTIL_TraceLine(vecAt, at + Vector(0, 0, 8), ignore_monsters, ed, &tr);
		if (tr.flFraction < 1)
			continue;
		const float none[PART_N] = {0, 0, 0, 0, 0};
		v.used = gpGlobals->time;
		TakeBlow(v, ed, nullptr, nullptr, none, damage, DMG_BLAST);
		Decide(v, ed, GOREMSG_BODY);
	}
}

// ---- creatures of a plugin ----------------------------------------------------------------------------------------------------------

static int Api_On() { return On() ? 1 : 0; }

static unsigned char BloodIn(const h9gore_victim_t* victim) { return (unsigned char)(victim->blood >= 0 && victim->blood < BLOOD_N ? victim->blood : BLOOD_RED); }

static void Api_Blow(const h9gore_victim_t* victim, edict_t* attacker, edict_t* inflictor, const float* point, const float* dir, int hitgroup, float damage, int bits)
{
	if (!On() || victim == nullptr || victim->ent == nullptr || damage <= 0)
		return;
	edict_t* ed = victim->ent;
	Victim* v = FindOrMake(ed);
	if (v == nullptr)
		return;
	if (v->dead)
	{
		if (ed->v.deadflag != DEAD_NO)
			return;
		Forget(*v); // it has risen again, whole
		v->e = ENTINDEX(ed);
		v->serial = ed->serialnumber;
	}
	v->maxHealth = victim->maxHealth > 1 ? victim->maxHealth : 100;
	v->chance = victim->chance < 0 ? 1 : victim->chance;
	v->st.blood = BloodIn(victim);
	v->st.bled = Bleeds(bits);
	const Places* pl = PlacesOf(ed);
	v->droid = v->st.blood == BLOOD_OIL && pl != nullptr;
	for (int p = 0; p < PART_N && v->droid; p++)
		v->droid = pl->has[p];
	const bool blast = (bits & (DMG_BLAST | DMG_MORTAR)) != 0;
	int part = -1;
	if (point != nullptr)
	{
		v->at = Vec(point[0], point[1], point[2]);
		part = blast ? -1 : PartOfHitgroup(hitgroup);
		// a model whose boxes have no groups: the part nearest to the hit
		if (part < 0 && !blast && hitgroup == HITGROUP_GENERIC && pl != nullptr)
			part = PartAt(*pl, v->at);
	}
	else
		v->at = pl != nullptr ? Mul(Add(pl->pelvis, pl->neck), 0.5f) : From((ed->v.absmin + ed->v.absmax) * 0.5f);
	if (part >= 0 && (pl == nullptr || !pl->has[part]))
		part = -1;
	v->dir = dir != nullptr ? Unit(Vec(dir[0], dir[1], dir[2])) : (attacker != nullptr ? Unit(From(ed->v.origin - attacker->v.origin)) : Vec(0, 0, 1));
	Joint(v->blow, pl, part, v->at);
	float parts[PART_N] = {0, 0, 0, 0, 0};
	if (part >= 0)
		parts[part] = damage;
	TakeBlow(*v, ed, inflictor != nullptr ? &inflictor->v : nullptr, attacker != nullptr ? &attacker->v : nullptr, parts, part >= 0 ? 0 : damage, bits);
	if (Bleeds(bits) && damage < ed->v.health)
		AliveHit(*v, ed);
}

static void Api_Died(const h9gore_victim_t* victim)
{
	if (!On() || victim == nullptr || victim->ent == nullptr)
		return;
	Victim* v = FindOrMake(victim->ent);
	if (v == nullptr || v->dead)
		return;
	const bool blow = v->blowTime == gpGlobals->time;
	v->chance = victim->chance < 0 ? 1 : victim->chance;
	v->st.blood = BloodIn(victim);
	v->st.bled = blow && v->st.bled && Allowed("violence_hblood", "violence_ablood", v->st.blood) && v->st.blood != BLOOD_NONE;
	if (blow)
		Decide(*v, victim->ent, GOREMSG_DEATH);
	v->ragdoll = true;
	v->dead = true;
	v->diedTime = gpGlobals->time;
}

static void Api_Spray(const h9gore_victim_t* victim, const float* point, const float* dir, float damage)
{
	if (!On() || victim == nullptr || victim->ent == nullptr || point == nullptr || dir == nullptr || damage <= 0)
		return;
	Victim v = {};
	v.e = ENTINDEX(victim->ent);
	v.at = Vec(point[0], point[1], point[2]);
	v.dir = Unit(Vec(dir[0], dir[1], dir[2]));
	v.blow.kind = KIND_OTHER;
	v.blow.trunk = damage;
	Tell(GOREMSG_HIT, victim->ent, v, BloodIn(victim), nullptr, false, 0);
}

static void Api_Blast(const float* at, float damage, float inner, float outer)
{
	if (at != nullptr && damage > 0 && outer > 0)
		H9Gore_Blast(Vector(at[0], at[1], at[2]), damage, inner, outer);
}

static const h9gore_api_t s_api = {H9GORE_API_VERSION, Api_On, Api_Blow, Api_Died, Api_Spray, Api_Blast};

extern "C" DLLEXPORT const h9gore_api_t* H9Gore_GetInterface(int version)
{
	return version == H9GORE_API_VERSION ? &s_api : nullptr;
}
