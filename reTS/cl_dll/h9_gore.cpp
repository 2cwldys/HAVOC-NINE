/***
 *
 *	H9 gore on the client: what the server's H9Gore messages and the bodies' states look like.
 *
 *	  a message   happens once: a spray, a limb in the air, a burst head, a wound (dlls/h9_gore_wire.h)
 *	  a state     is what a body lacks (h9_gore_parts.h, UnpackState), in its entity state: whoever sees the body sees the same
 *
 *	A limb is the victim's own model drawn once more with everything but the limb folded away (h9_gore_mesh.h); the body is his model as it
 *	is drawn anyway, the limb folded away. Both renderers draw it as they draw any model. The flight is worked out here from the message's
 *	seed in steps of a fixed length (h9_gore_fly.h), so it ends in the same place for everybody. Blood is h9_gore_blood.h's; what feet,
 *	hits, moving bodies and the weather do with it h9_gore_wade.h's, and the blood on bodies h9_gore_stain.h's. With h9_newrenderer 1
 *	the pools are drawn by ref_gl.dll as liquid, and the blood on bodies on their models (engine-h9-bloodpools.patch), through functions
 *	this file finds in it by name each frame; where they are missing (an older ref_gl.dll, the web client) all is drawn as before.
 *	Nothing here is an entity of the server's, is solid, or is in the way of anything. ASCII only.
 *
 ****/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "entity_types.h"
#include "dlight.h"
#include "triangleapi.h"
#include "event_api.h"
#include "r_efx.h"
#include "pm_defs.h"

extern playermove_t* pmove; // pm_shared.cpp: the client's player move, the engine's

// The point hull for this file's traces, and the hull as it was given back when the block ends: a hull left set leaked into the
// game's own traces after a gore message or a body's pool (the weather had the same, client item 107)
struct GoreHull
{
	int old;
	GoreHull() : old(pmove != nullptr ? pmove->usehull : 0) { gEngfuncs.pEventAPI->EV_SetTraceHull(2); }
	~GoreHull() { gEngfuncs.pEventAPI->EV_SetTraceHull(old); }
};
#include "pmtrace.h"
#include "studio_util.h"
#include "r_studioint.h"
#include "StudioModelRenderer.h"
#include "parsemsg.h"
#include "h9_farspot.h"

#include "h9_gore.h"
#include "h9_sentside.h"
#include "h9_ragdoll.h"
#include "h9_gore_stain.h"
#include "h9_weather.h"
#include "../dlls/h9_gore_wire.h"

#include <algorithm>
#include <memory>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
// kernel32's two, declared here: windows.h's HSPRITE is not the game's
extern "C" __declspec(dllimport) void* __stdcall GetModuleHandleA(const char* name);
extern "C" __declspec(dllimport) void* __stdcall GetProcAddress(void* module, const char* name);
#elif defined(__linux__)
#include <dlfcn.h>
#endif

extern engine_studio_api_t IEngineStudio;

using namespace h9gore;

static_assert(sizeof(Mat) == sizeof(float[3][4]), "a bone's matrix is the engine's");

namespace
{
cvar_t* s_cvGore;
cvar_t* s_cvLog;  // cl_h9_gore_log 1: every message, every state and where each limb came to rest, in the console
cvar_t* s_cvInfo; // _h9gore: the server sends H9Gore only to a game that says 1
cvar_t* s_cvDm;   // cl_h9_gore_dm: the percent of its time the blood lasts on a map of TS's own deathmatch (ts_)
cvar_t* s_cvHeadGibs; // cl_h9_gore_headgibs: the gibs a burst head throws besides its own pieces, 0 none
cvar_t* s_cvGibScale; // cl_h9_gore_gibscale: their size
cvar_t* s_cvFootprints; // cl_h9_gore_footprints: bloody feet leave prints
cvar_t* s_cvWade;       // cl_h9_gore_wade: feet that cross a fresh pool are bloody; the new renderer's liquid pools
cvar_t* s_cvBodyBlood;  // cl_h9_gore_bodyblood: blood on bodies at all (h9_gore_stain.h, StainRules)
cvar_t* s_cvStains;     // cl_h9_gore_stains: seconds it lasts on the living, 0 till washed off or death
cvar_t* s_cvStainCover; // cl_h9_gore_stains_cover: percent of a bone's part at most
cvar_t* s_cvSplashOn;   // cl_h9_gore_splash: on bystanders from others' wounds, gibs and lost limbs
cvar_t* s_cvHands;      // cl_h9_gore_hands: on your own first-person hands
cvar_t* s_cvSpurts;     // cl_h9_gore_spurts: a hit spurts from the wound, a heavy one in pulses
cvar_t* s_cvTrails;     // cl_h9_gore_trails: the wounded drip and smear as they move, a body dragged smears

const int MAX_LIMBS = 24, MAX_SHELLS = 21, MAX_HOLES = 128, HOLES_EACH = 4, LIMBS_DRAWN = 10; // HOLES_EACH of each kind: holes, stains
const float LIMB_LIFE = 45.0f, LIMB_SINKS = 3.0f, SHELL_LIFE = 30.0f, HOLE_LIFE = 60.0f;
const float FAR_AWAY = 2500.0f, LIMB_FAR = 1600.0f;

V3 From(const float* p) { return Vec(p[0], p[1], p[2]); }

// ---- models --------------------------------------------------------------------------------------------------------------------------

struct Info
{
	model_t* model;
	int body;
	bool ok;
	Bytes data;
	Skel skel;
	std::unique_ptr<LimbShape> shape[PART_N][3];
};
std::vector<std::unique_ptr<Info>> s_infos;

Info* InfoOf(model_t* model, int body)
{
	if (model == nullptr)
		return nullptr;
	studiohdr_t* hdr = (studiohdr_t*)IEngineStudio.Mod_Extradata(model);
	if (hdr == nullptr)
		return nullptr;
	for (auto& i : s_infos)
		if (i->model == model && i->body == body)
		{
			if (i->data.p == (const unsigned char*)hdr && i->data.len == hdr->length)
				return i.get();
			i = std::move(s_infos.back()); // the engine loaded it again elsewhere
			s_infos.pop_back();
			break;
		}
	if (s_infos.size() >= 128)
		return nullptr;
	std::unique_ptr<Info> n(new Info);
	n->model = model;
	n->body = body;
	n->data = Bytes{(const unsigned char*)hdr, hdr->length};
	n->ok = BuildSkel(n->data.p, n->data.len, n->skel);
	if (n->ok)
		DropBare(n->data, n->skel);
	s_infos.push_back(std::move(n));
	return s_infos.back().get();
}

// the shape of one cut; level of a head: either of its two is the same cut
const LimbShape* ShapeOf(Info* info, int part, int level)
{
	if (info == nullptr || !info->ok || part < 0 || part >= PART_N || level < 1 || level > 2)
		return nullptr;
	std::unique_ptr<LimbShape>& s = info->shape[part][level];
	if (!s)
	{
		s.reset(new LimbShape);
		BuildShape(info->data, info->skel, info->body, part, level, *s);
	}
	return s->ok ? s.get() : nullptr;
}

// ---- the engine for the blood ----------------------------------------------------------------------------------------------------------

struct EngineHost : Host
{
	bool Trace(V3 a, V3 b, V3& at, V3& n) override
	{
		pmtrace_t tr;
		memset(&tr, 0, sizeof(tr));
		float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
		// Blood lies on the world and what is built, never on a box about a thing or somebody: that is gone later, and the blood hung in the air
		gEngfuncs.pEventAPI->EV_PlayerTrace(from, to, PM_STUDIO_IGNORE, -1, &tr);
		for (int again = 0; again < 2 && tr.ent > 0; again++)
		{
			const physent_t* pe = gEngfuncs.pEventAPI->EV_GetPhysent(tr.ent);
			if (pe != nullptr && pe->model != nullptr)
				break;
			const int past = tr.ent;
			memset(&tr, 0, sizeof(tr));
			gEngfuncs.pEventAPI->EV_PlayerTrace(from, to, again == 0 ? PM_STUDIO_IGNORE : PM_WORLD_ONLY, again == 0 ? past : -1, &tr);
		}
		if (tr.fraction >= 1.0f || 0 != tr.allsolid || 0 != tr.startsolid)
			return false;
		at = From(tr.endpos);
		n = From(tr.plane.normal);
		hitEnt = 0;
		if (tr.ent > 0)
		{
			const physent_t* pe = gEngfuncs.pEventAPI->EV_GetPhysent(tr.ent);
			hitEnt = pe != nullptr ? pe->info : 0;
		}
		return true;
	}
	V3 Where(int ent) override
	{
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(ent);
		return e != nullptr ? Add(From(e->curstate.origin), Mul(From(e->curstate.angles), 8.0f)) : Vec(0, 0, 0);
	}
	void Sound(int snd, V3 at, float volume, int pitch) override
	{
		static const struct
		{
			const char* name;
			int count;
		} files[SND_N] = {{"cut", 3}, {"burst", 2}, {"fall", 3}, {"splat", 3}, {"drip", 3}, {"squirt", 2}, {"tear", 2}, {"clang", 2}};
		char name[64];
		snprintf(name, sizeof(name), "h9gore/%s%d.wav", files[snd].name, 1 + gEngfuncs.pfnRandomLong(0, files[snd].count - 1));
		float o[3] = {at.x, at.y, at.z};
		gEngfuncs.pEventAPI->EV_PlaySound(0, o, CHAN_STATIC, name, volume, volume < 0.5f ? ATTN_STATIC : ATTN_NORM, 0, pitch);
	}
	void Sparks(V3 at) override
	{
		float o[3] = {at.x, at.y, at.z};
		gEngfuncs.pEfxAPI->R_SparkEffect(o, 10, -180, 180);
	}
	V3 Light(V3 at) override
	{
		float o[3] = {at.x, at.y, at.z}, c[3] = {0, 0, 0};
		gEngfuncs.pTriAPI->LightAtPoint(o, c);
		return Vec(c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f); // as the floor it lies on: dark where that is dark
	}
	bool Sky(V3 at) override
	{
		const float p[3] = {at.x, at.y, at.z};
		return H9Weather_Sky(p);
	}
	bool Puddle(V3 at) override
	{
		const float p[3] = {at.x, at.y, at.z};
		return H9Weather_Puddle(p);
	}
	bool InWater(V3 at) override
	{
		float p[3] = {at.x, at.y, at.z};
		const int c = gEngfuncs.PM_PointContents(p, nullptr);
		return c == CONTENTS_WATER || c == CONTENTS_SLIME || c == CONTENTS_LAVA;
	}
	void Ripple(V3 at, float radius, float height) override;
} s_host;

// ---- the new renderer (engine-h9-bloodpools.patch) -----------------------------------------------------------------------------------------
// ref_gl.dll's exports, looked up by name each frame (a renderer can be swapped while the game runs); null where it has none

struct RendererBlood
{
	int (*begin)(void);                       // H9_BloodPoolsBegin: 1 when it draws this frame's pools as liquid
	int (*pool)(const float*, int);           // H9_AddBloodPool
	int (*wet)(const float*, int);            // H9_AddBloodWet: a wet and glossy picture on the floor (a print, a fresh splash)
	int (*draw)(void);                        // H9_BloodPoolsDraw: 1 when it drew them
	int (*ripple)(float, float, float, float); // H9_BloodRipple
	int (*model)(int, const float*, int);     // H9_BloodModel: the blood on a body's model, -1 the view model
} s_nr;
bool s_nrPools;  // this frame's pools are the renderer's
bool s_nrBroken; // it said it would draw them and did not: as before until the next map

void* RendererFunction(const char* name)
{
#if defined(_WIN32)
	void* ref = GetModuleHandleA("ref_gl.dll");
	return ref != nullptr ? GetProcAddress(ref, name) : nullptr;
#elif defined(__linux__)
	void* ref = dlopen("libref_gl.so", RTLD_LAZY | RTLD_NOLOAD);
	void* fn = ref != nullptr ? dlsym(ref, name) : nullptr;
	if (ref != nullptr)
		dlclose(ref);
	return fn;
#else
	(void)name;
	return nullptr;
#endif
}

void FindRenderer()
{
	s_nr.begin = (int (*)(void))RendererFunction("H9_BloodPoolsBegin");
	s_nr.pool = (int (*)(const float*, int))RendererFunction("H9_AddBloodPool");
	s_nr.wet = (int (*)(const float*, int))RendererFunction("H9_AddBloodWet");
	s_nr.draw = (int (*)(void))RendererFunction("H9_BloodPoolsDraw");
	s_nr.ripple = (int (*)(float, float, float, float))RendererFunction("H9_BloodRipple");
	s_nr.model = (int (*)(int, const float*, int))RendererFunction("H9_BloodModel");
}

void EngineHost::Ripple(V3 at, float radius, float height)
{
	if (s_nrPools && s_nr.ripple != nullptr)
		s_nr.ripple(at.x, at.y, radius, height);
}

BloodShow s_show;

// ---- what there is -----------------------------------------------------------------------------------------------------------------------

struct Limb
{
	bool on;
	cl_entity_t ent;
	model_t* model;
	int part, level, body, top, bottom;
	Flight f;
	unsigned int seed0, seed; // the message's, and one that goes on
	float born, nextDrop;
	unsigned char blood;
	bool landed, drawn;
};
Limb s_limbs[MAX_LIMBS];
unsigned int s_nextLimb;

struct HeadPiece
{
	bool on;
	model_t* model;
	int skin;
	Shell shell;
	Flight f;
	float born;
	V3 light;
	unsigned char blood;
};
HeadPiece s_pieces[MAX_SHELLS];
unsigned int s_nextPiece;

struct Hole
{
	int ent; // 0: free
	model_t* model;
	int body;
	float born;
	unsigned char blood;
	bool slash, dead; // dead: its body was seen dead; somebody alive with that number is somebody new
	bool stain;       // blood on the skin, not a hole: drawn only while the renderer draws no blood on models (h9_newrenderer 0)
	HoleMesh mesh;
};
Hole s_holes[MAX_HOLES];
unsigned int s_nextHole;

// a hit that waits for its model to be drawn, for the hole in it
struct Pending
{
	int ent;
	V3 at, dir;
	float size, born;
	unsigned char blood;
	bool slash;
	unsigned int seed;
};
Pending s_pending[8];
int s_searchFrame, s_searches;

// blood out of a body's wound, for some seconds after the cut
struct JetOf
{
	int ent, part;
	float until, next;
};
JetOf s_jets[16];

// what is known of a player, by his index
struct PlayerKnown
{
	int word, solid, body;
	float nextDrip;
};
PlayerKnown s_players[MAX_PLAYERS + 1];
OwnWord s_own; // the local player's word: his entity state's is overwritten with his stunt bits (H9Gore_NoteOwnState)
// how long ago each living body was last hit, for its drips and trail (BleedClock, DRIP_SECONDS); by entity, a player's by his number
const int MAX_BLEEDING = 4096;
BleedClock s_bleed[MAX_BLEEDING];

// the bodies on the ground and the creatures seen of late: when their trunk came to rest, and how a corpse is dressed
struct Seen
{
	int ent;
	model_t* model;
	int body, top, bottom, player;
	bool corpse;
	float last, still, nextDrip;
	V3 trunk, origin;
	int word;
	bool freshDeath; // its death was seen here: its pool starts small
};
Seen s_seen[64];

// bodies of which a pile is left. A pile lies as long as its body is there, and LIMB_LIFE at least
struct Pile
{
	int key; // as the pool's: the player, or the creature's entity
	V3 middle, at, n, light;
	float size, born, seen, sunk;
	unsigned char blood;
};
Pile s_piles[24];


std::vector<Wound> s_wounds; // this frame's

struct Vertex
{
	V3 at, c;
	float u, v;
};
std::vector<Vertex> s_holeVerts[3]; // holes, cuts, and blood on the skin (the old renderer's)

float s_time, s_lastTime;
float BleedLeft(int ent) { return ent > 0 && ent < MAX_BLEEDING ? s_bleed[ent].Left(s_time) : 0.0f; }
bool s_gotGore; // this server has sent something: until then nothing is stepped or drawn

V3 s_eye, s_right, s_up, s_fwd;

// ---- blood on bodies (h9_gore_stain.h, h9_nr_bloodmodels) ------------------------------------------------------------------------------------

const int MAX_STAINED = 48;  // bodies with blood on them; the oldest seen goes
const int MODELS_SENT = 16;  // the nearest this many a frame go to the renderer
const float STAIN_FAR = 1200.0f;
BodyStains s_stained[MAX_STAINED];
BodyStains s_lastLife[MAX_PLAYERS + 1]; // what was on each player when he died: his body takes it when it is first seen
BodyStains s_hands;                     // on the view model's hands (bone 0)
StainRules s_rules;                     // the player's settings for it, this frame
float s_stainLife = STAIN_SECONDS;      // how long it lasts on the living now (StainLife), 0 for ever
int s_sentModels;
float s_sentFrame;

// blood that landed on a body, waiting for its bones (the next time it is drawn)
struct StainWait
{
	int ent;
	V3 at;
	unsigned char blood;
	float amount, radius, born;
};
StainWait s_stainWait[32];
unsigned int s_stainNext;

// the bodies drawn of late: who stands near a hit, and how fast each goes
struct NearBody
{
	int ent;
	V3 origin, vel;
	float seen;
	bool alive;
};
NearBody s_near[64];

BodyStains* StainsOf(int ent, bool make)
{
	BodyStains* use = nullptr;
	for (BodyStains& b : s_stained)
	{
		if (b.key == ent)
			return &b;
		if (use == nullptr || b.key == 0 || (use->key != 0 && b.seen < use->seen))
			use = &b;
	}
	if (!make)
		return nullptr;
	use->Clear();
	use->key = ent;
	use->seen = s_time;
	return use;
}

void StainAt(int ent, V3 at, int blood, float amount, float radius)
{
	if (ent <= 0 || blood == BLOOD_NONE || amount <= 0 || !HitStains(s_rules))
		return;
	StainWait& w = s_stainWait[s_stainNext++ % 32];
	w.ent = ent;
	w.at = at;
	w.blood = (unsigned char)blood;
	w.amount = amount;
	w.radius = radius;
	w.born = s_time;
}

NearBody* NearOf(int ent, bool make)
{
	NearBody* use = &s_near[0];
	for (NearBody& n : s_near)
	{
		if (n.ent == ent)
			return &n;
		if (n.ent == 0 || n.seen < use->seen)
			use = &n;
	}
	if (!make)
		return nullptr;
	memset(use, 0, sizeof(*use));
	use->ent = ent;
	use->seen = -100;
	return use;
}

// A splash of `source`'s blood at `at`: on whoever stands within reach, on the side facing it, more the closer; on this player's hands when
// it is close in front of him (a blow, a cut, a shot at arm's length)
void SplashAround(int source, V3 at, int blood, float reach, float scale)
{
	if (blood == BLOOD_NONE || !SplashStains(s_rules))
		return;
	for (const NearBody& n : s_near)
	{
		if (n.ent <= 0 || n.ent == source || s_time - n.seen > 0.5f)
			continue;
		const V3 mid = Add(n.origin, Vec(0, 0, n.ent <= gEngfuncs.GetMaxClients() ? 6.0f : 20.0f)), to = Sub(at, mid);
		const float d = Len(to), k = SplashOn(d, reach) * scale;
		if (k <= 0)
			continue;
		// scattered drops on the side facing it, not a coat: a small one, and a fleck beside it from a nearer splash
		const V3 face = Unit(to), side = Unit(Cross(face, Vec(0, 0, 1)));
		StainAt(n.ent, Add(mid, Mul(face, 11.0f)), blood, fminf(k, 0.85f), 2.0f + 2.5f * fminf(k, 1.0f));
		if (k > 0.35f)
			StainAt(n.ent, Add(Add(mid, Mul(face, 11.0f)), Add(Mul(side, 8.0f), Vec(0, 0, 5.0f))), blood, fminf(k * 0.8f, 0.7f), 1.5f + 1.5f * fminf(k, 1.0f));
	}
	const V3 to = Sub(at, s_eye);
	const float d = Len(to);
	if (HandStains(s_rules) && d < reach * 0.6f && Dot(to, s_fwd) > d * 0.5f)
		s_hands.Bleed(0, Vec(0, 0, 0), blood, SplashOn(d, reach * 0.6f) * scale * 1.5f, 4.5f, s_time);
}

// a body that has died: what was on a player goes to his body when it is first seen; an NPC's body is the NPC and keeps its own
void BodyDied(int ent, int player)
{
	BodyStains* b = StainsOf(ent, false);
	if (player >= 1 && player <= MAX_PLAYERS)
	{
		if (b != nullptr)
			s_lastLife[player] = *b;
		else
			s_lastLife[player].Clear();
	}
	else if (b != nullptr)
		b->body = true;
}

// What share of its time the blood lasts: cl_h9_gore_dm percent (5 to 100) on a map whose name begins ts_, TS's own deathmatch, else all of it
float DeathmatchLife()
{
	const char* level = gEngfuncs.pfnGetLevelName ? gEngfuncs.pfnGetLevelName() : nullptr;
	if (level == nullptr)
		return 1.0f;
	const char* name = strrchr(level, '/');
	name = name != nullptr ? name + 1 : level;
	if ((name[0] != 't' && name[0] != 'T') || (name[1] != 's' && name[1] != 'S') || name[2] != '_')
		return 1.0f;
	const float pct = s_cvDm != nullptr ? s_cvDm->value : 50.0f;
	return (pct < 5.0f ? 5.0f : pct > 100.0f ? 100.0f : pct) * 0.01f;
}

int Mode()
{
	const int m = s_cvGore != nullptr ? (int)s_cvGore->value : 0;
	return m < 0 ? 0 : (m > 2 ? 2 : m);
}

bool Violence(const char* red, const char* other, int blood)
{
	if (blood == BLOOD_OIL || blood == BLOOD_NONE)
		return true;
	return gEngfuncs.pfnGetCvarFloat(blood == BLOOD_RED ? red : other) != 0;
}
bool MayBleed(int blood) { return Mode() >= 1 && Violence("violence_hblood", "violence_ablood", blood); }
bool MayCut(int blood) { return Mode() >= 2 && Violence("violence_hgibs", "violence_agibs", blood); }

Seen* SeenOf(int ent, bool make)
{
	Seen* use = &s_seen[0];
	for (Seen& s : s_seen)
	{
		if (s.ent == ent)
			return &s;
		if (s.last < use->last || s.ent == 0)
			use = &s;
	}
	if (!make)
		return nullptr;
	memset(use, 0, sizeof(*use));
	use->ent = ent;
	return use;
}

// ---- pictures ------------------------------------------------------------------------------------------------------------------------

const int STEPS = 5; // the triangle interface has no alpha of its own: a picture that fades is there in five strengths
int s_solidTex[TEX_OPAQUE_N], s_bloodTex[BT_ALL][STEPS];
bool s_texOk;

int LoadPicture(const char* file, int step, bool clamp)
{
	char name[96], path[96];
	snprintf(name, sizeof(name), "#h9gore/%s/%d", file, step);
	int tex = H9Render_FindTexture(name);
	if (tex > 0)
		return tex;
	snprintf(path, sizeof(path), "gfx/h9gore/%s.tga", file);
	int len = 0;
	unsigned char* data = gEngfuncs.COM_LoadFile(path, 5, &len);
	if (data == nullptr)
		return 0;
	// h9_gore_art.py's own: 32 bits, no packing, the top row first
	const int w = len >= 18 ? data[12] | data[13] << 8 : 0, h = len >= 18 ? data[14] | data[15] << 8 : 0;
	if (w > 0 && h > 0 && w <= 1024 && h <= 1024 && data[2] == 2 && data[16] == 32 && len >= 18 + w * h * 4)
	{
		std::vector<unsigned char> rgba(w * h * 4);
		for (int i = 0; i < w * h; i++)
		{
			const unsigned char* p = data + 18 + i * 4;
			rgba[i * 4] = p[2], rgba[i * 4 + 1] = p[1], rgba[i * 4 + 2] = p[0];
			rgba[i * 4 + 3] = (unsigned char)(p[3] * (step + 1) / STEPS);
		}
		tex = H9Render_MakeTexture(name, w, h, rgba.data(), clamp);
	}
	gEngfuncs.COM_FreeFile(data);
	return tex;
}

void LoadPictures()
{
	static const char* const solid[TEX_OPAQUE_N] = {"wound_red", "wound_green", "wound_metal", "wound_dry", "wound_yellow", "burst_red", "burst_green", "burst_metal", "burst_dry", "burst_yellow", "meat_red",
		"meat_green", "meat_metal", "meat_dry", "meat_yellow", "bone"};
	static const char* const liquid[BT_N] = {"splat1", "splat2", "splat3", "splat4", "spray1", "spray2", "stream1", "stream2", "stream3", "pool1", "pool2", "drop", "mist", "hole", "slash", "foot"};
	s_texOk = true;
	for (int i = 0; i < TEX_OPAQUE_N; i++)
		s_texOk = (s_solidTex[i] = LoadPicture(solid[i], STEPS - 1, false)) > 0 && s_texOk;
	for (int i = 0; i < BT_N; i++)
		for (int k = 0; k < STEPS; k++)
		{
			const bool fades = i != BT_DROP && i != BT_HOLE && i != BT_SLASH;
			s_bloodTex[i][k] = fades || k == STEPS - 1 ? LoadPicture(liquid[i], k, true) : 0;
			if (fades || k == STEPS - 1)
				s_texOk = s_texOk && s_bloodTex[i][k] > 0;
		}
	for (int i = 0; i < BT_DROP; i++)
	{
		char name[32];
		snprintf(name, sizeof(name), "%s_shine", liquid[i]);
		s_texOk = (s_bloodTex[BT_SHINE + i][STEPS - 1] = LoadPicture(name, STEPS - 1, true)) > 0 && s_texOk;
	}
}

// ---- a message -----------------------------------------------------------------------------------------------------------------------

struct Dressed
{
	model_t* model;
	int body, skin, top, bottom;
	float scale;
};

// How entity e is dressed: a player by his own model, a corpse as it was last drawn, anything else by its entity
bool DressOf(int e, Dressed& d)
{
	memset(&d, 0, sizeof(d));
	cl_entity_t* ent = gEngfuncs.GetEntityByIndex(e);
	if (ent == nullptr)
		return false;
	int player = e >= 1 && e <= gEngfuncs.GetMaxClients() ? e : 0;
	if (player == 0 && ent->curstate.renderfx == kRenderFxDeadPlayer)
	{
		const Seen* s = SeenOf(e, false);
		if (s != nullptr && s->model != nullptr && s->corpse)
		{
			d.model = s->model;
			d.body = s->body;
			d.top = s->top;
			d.bottom = s->bottom;
			return true;
		}
		player = ent->curstate.rendercolor.r;
	}
	if (player >= 1 && player <= gEngfuncs.GetMaxClients() && player <= MAX_PLAYERS)
	{
		const player_info_t* info = IEngineStudio.PlayerInfo(player - 1);
		// a player with no model of his own: the renderer would take the entity it draws, and here, between the frames, it draws none (a crash)
		d.model = info != nullptr && info->model[0] != 0 ? IEngineStudio.SetupPlayerModel(player - 1) : ent->model;
		d.top = info != nullptr ? info->topcolor : 0;
		d.bottom = info != nullptr ? info->bottomcolor : 0;
		d.body = s_players[player].body;
		return d.model != nullptr;
	}
	d.model = ent->model;
	d.body = ent->curstate.body;
	d.skin = ent->curstate.skin;
	const int colours = h9sentside::Colours(ent->curstate.colormap); // (a Strategy soldier's side is no colour)
	d.top = colours & 0xff;
	d.bottom = colours >> 8 & 0xff;
	return d.model != nullptr && d.model->type == mod_studio;
}

void ThrowLimb(const Dressed& d, const LimbShape& l, V3 from, V3 dir, float force, float yaw, int blood, unsigned int seed)
{
	Limb& m = s_limbs[s_nextLimb++ % MAX_LIMBS];
	memset(&m, 0, sizeof(m));
	m.on = true;
	m.model = d.model;
	m.part = l.part;
	m.level = l.level;
	m.body = d.body;
	m.top = d.top;
	m.bottom = d.bottom;
	m.seed0 = m.seed = seed;
	m.born = m.nextDrop = s_time;
	m.blood = (unsigned char)blood;
	Dice dice(seed);
	Launch(m.f, dice, from, dir, force, yaw, l.longWay, l.thick);
	m.ent.model = d.model;
	m.ent.curstate.body = d.body;
	m.ent.curstate.skin = d.skin;
	m.ent.curstate.colormap = d.top | d.bottom << 8;
	m.ent.curstate.framerate = 1.0f;
	m.ent.curstate.scale = 1.0f;
	m.ent.curstate.renderamt = 255;
	m.ent.baseline = m.ent.prevstate = m.ent.curstate;
}

// A burst head throws Half-Life's gibs too (hgibs.mdl: a skull, bones and meat; agibs.mdl for green blood), cl_h9_gore_headgibs of
// them, flying out along the blow and bouncing off the world with the sounds of flesh, each a random piece of the model drawn at
// cl_h9_gore_gibscale of its size (StudioModelRenderer.cpp's transform scales them: a temporary entity of these two models alone).
// Nothing for a droid's oil or a bloodless body, nor when the game has no such model
void HeadGibs(V3 at, V3 dir, float force, int blood)
{
	const int count = s_cvHeadGibs != nullptr ? (int)s_cvHeadGibs->value : 0;
	if (count <= 0 || blood == BLOOD_OIL || blood == BLOOD_NONE)
		return;
	int index = 0;
	model_t* model = gEngfuncs.CL_LoadModel(blood == BLOOD_GREEN ? "models/agibs.mdl" : "models/hgibs.mdl", &index);
	if (model == nullptr || index <= 0)
		return;
	const studiohdr_t* hdr = (const studiohdr_t*)IEngineStudio.Mod_Extradata(model);
	int pieces = 1;
	if (hdr != nullptr && hdr->numbodyparts > 0)
	{
		const mstudiobodyparts_t* part = (const mstudiobodyparts_t*)((const byte*)hdr + hdr->bodypartindex);
		pieces = part->nummodels > 0 ? part->nummodels : 1;
	}
	float scale = s_cvGibScale != nullptr ? s_cvGibScale->value : 0.5f;
	scale = scale < 0.1f ? 0.1f : (scale > 1.0f ? 1.0f : scale);
	const float speed = 120.0f + (force > 400.0f ? 400.0f : force) * 0.5f;
	for (int i = 0; i < (count > 16 ? 16 : count); i++)
	{
		float pos[3] = {at.x + gEngfuncs.pfnRandomFloat(-5.0f, 5.0f), at.y + gEngfuncs.pfnRandomFloat(-5.0f, 5.0f), at.z + gEngfuncs.pfnRandomFloat(-5.0f, 5.0f)};
		float vel[3] = {dir.x * speed + gEngfuncs.pfnRandomFloat(-160.0f, 160.0f), dir.y * speed + gEngfuncs.pfnRandomFloat(-160.0f, 160.0f),
						dir.z * speed + 120.0f + gEngfuncs.pfnRandomFloat(-160.0f, 160.0f)};
		float angles[3] = {gEngfuncs.pfnRandomFloat(0.0f, 360.0f), gEngfuncs.pfnRandomFloat(0.0f, 360.0f), gEngfuncs.pfnRandomFloat(0.0f, 360.0f)};
		TEMPENTITY* t = gEngfuncs.pEfxAPI->R_TempModel(pos, vel, angles, 8.0f + gEngfuncs.pfnRandomFloat(0.0f, 1.0f), index, 0);
		if (t == nullptr)
			break;
		t->flags = FTENT_COLLIDEWORLD | FTENT_FADEOUT | FTENT_SLOWGRAVITY | FTENT_ROTATE;
		t->hitSound = BREAK_FLESH;
		t->entity.curstate.body = gEngfuncs.pfnRandomLong(0, pieces - 1);
		t->entity.curstate.scale = scale;
		t->entity.baseline.angles[0] = gEngfuncs.pfnRandomFloat(-256.0f, 255.0f); // the spin
		t->entity.baseline.angles[1] = gEngfuncs.pfnRandomFloat(-256.0f, 255.0f);
		t->entity.baseline.angles[2] = gEngfuncs.pfnRandomFloat(-256.0f, 255.0f);
	}
}


void BurstHead(const Dressed& d, Info* info, const LimbShape& l, V3 from, V3 dir, float force, int blood, unsigned int seed)
{
	Shell shells[SHELLS];
	BuildShells(info->data, info->skel, info->body, l.cutBone, seed, shells);
	const V3 light = s_host.Light(from);
	for (int k = 0; k < SHELLS; k++)
	{
		if (shells[k].tris.empty())
			continue;
		HeadPiece& p = s_pieces[s_nextPiece++ % MAX_SHELLS];
		p.on = true;
		p.model = d.model;
		p.skin = d.skin;
		Dice dice(seed + 13 * k);
		Launch(p.f, dice, Add(from, shells[k].mid), Unit(Add(dir, Mul(Unit(shells[k].mid), 0.6f))), force * 0.6f, 0, Vec(0, 0, 0), shells[k].thick);
		p.shell = std::move(shells[k]);
		p.born = s_time;
		p.blood = (unsigned char)blood;
		p.light = light;
	}
}

void StartJet(int ent, int part)
{
	JetOf* use = &s_jets[0];
	for (JetOf& j : s_jets)
		if (j.until < use->until)
			use = &j;
	use->ent = ent;
	use->part = part;
	use->until = s_time + 3.2f;
	use->next = s_time;
}

int MsgFunc_H9Gore(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	BEGIN_READ(pbuf, iSize);
	const int head = READ_BYTE(), e = READ_SHORT();
	V3 at;
	at.x = READ_COORD();
	at.y = READ_COORD();
	at.z = READ_COORD();
	const float yaw = READ_BYTE() * (6.2831853f / 256.0f), pitch = READ_CHAR() * (1.5707963f / 127.0f), force = (float)READ_BYTE();
	const V3 dir = Vec(cosf(yaw) * cosf(pitch), sinf(yaw) * cosf(pitch), sinf(pitch));
	const int what = head & 3, blood = head >> 2 & 7;
	if (Mode() == 0 || e < 0 || what < GOREMSG_HIT || what > GOREMSG_BODY || blood >= BLOOD_N)
		return 1;
	s_gotGore = true;
	s_time = gEngfuncs.GetClientTime();
	s_show.now = s_time;
	GoreHull hull_;
	unsigned int seed = (unsigned int)((int)(at.x * 8) * 73 ^ (int)(at.y * 8) * 911 ^ (int)(at.z * 8) * 5);
	int off = 0;
	if (what != GOREMSG_HIT)
	{
		seed = (unsigned int)READ_SHORT() & 0xffffu;
		off = READ_SHORT();
	}
	int plain = what == GOREMSG_HIT ? 12 : 16; // and three bytes for each part that has a level
	for (int p = 0; p < PART_N; p++)
		plain += what != GOREMSG_HIT && (off >> (2 * p) & 3) != 0 ? 3 : 0;
	h9far4k::Fix(&at.x, pbuf, iSize, plain);
	if (s_cvLog->value != 0)
		gEngfuncs.Con_Printf("h9_gore client: message %d of %d, seed %u, off %03x\n", what, e, seed, off);
	const bool bleeds = MayBleed(blood), cuts = MayCut(blood);
	const cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	const bool self = local != nullptr && local->index == e;

	// a killing blow, or a hit on a body, pushes its ragdoll (h9_ragdoll.cpp). A hit on a body that lies as a ragdoll is where the shot's
	// line passes the ragdoll, and one whose line passes it is not seen to hit (the server cannot tell the two apart)
	bool missed = false;
	if (what != GOREMSG_HIT)
	{
		const float at3[3] = {at.x, at.y, at.z}, dir3[3] = {dir.x, dir.y, dir.z};
		float hit3[3];
		const int onDoll = H9Ragdoll_Blow(e, what, head, at3, dir3, force, hit3);
		if (onDoll == 1)
			at = Vec(hit3[0], hit3[1], hit3[2]);
		missed = onDoll == 0;
	}
	if ((head & (GOREMSG_SHOT | GOREMSG_BLADE)) != 0 && bleeds && !missed)
	{
		Pending* use = &s_pending[0];
		for (Pending& p : s_pending)
			if (p.born < use->born)
				use = &p;
		use->ent = e;
		use->at = at;
		use->dir = dir;
		use->slash = (head & GOREMSG_BLADE) != 0;
		use->size = use->slash ? 4.5f : (force > 60 ? 2.6f : 1.7f);
		use->born = s_time;
		use->blood = (unsigned char)blood;
		use->seed = seed;
	}
	if (bleeds && !missed && what != GOREMSG_BODY)
	{
		if (e > 0 && e < MAX_BLEEDING)
			s_bleed[e].Hit(s_time); // he bleeds again, for DRIP_SECONDS
		// blood where it went in, on that part of the body, and on whoever stands near
		StainAt(e, at, blood, fminf(0.55f + force / 500.0f, 0.9f), 3.5f + fminf(force, 250.0f) / 100.0f); // a patch round the wound, a few inches
		SplashAround(e, at, blood, 80.0f, 0.6f + force / 300.0f);
		if (self)
			if (HandStains(s_rules))
				s_hands.Bleed(0, Vec(0, 0, 0), blood, 0.1f, 4.5f, s_time);
	}
	if (what == GOREMSG_HIT)
	{
		if (bleeds)
		{
			s_show.Through(at, dir, force, blood, seed, false);
			s_show.Spurt(at, Mul(dir, -1.0f), dir, force, blood, seed); // and a spurt from the wound, back toward the shooter
		}
		return 1;
	}

	Dressed d;
	Info* info = DressOf(e, d) ? InfoOf(d.model, d.body) : nullptr;
	int lost = 0;
	for (int p = 0; p < PART_N; p++)
	{
		const int level = off >> (2 * p) & 3;
		if (level == 0)
			continue;
		V3 from = at;
		from.x += READ_CHAR() * 2.0f;
		from.y += READ_CHAR() * 2.0f;
		from.z += READ_CHAR() * 2.0f;
		float joint[3];
		if (H9Ragdoll_Joint(e, p, level, joint)) // the ragdoll's joint, not where the server has it
			from = Vec(joint[0], joint[1], joint[2]);
		const unsigned int mine = seed + 7 * p;
		const bool burst = p == PART_HEAD && level == HEAD_BURST;
		lost++;
		if (bleeds)
		{
			s_show.Through(from, dir, burst ? 180.0f : 90.0f, blood, mine, true);
			StainAt(e, from, blood, 0.7f, 6.0f);
			SplashAround(e, from, blood, burst ? 170.0f : 110.0f, burst ? 1.5f : 1.0f);
			if (burst)
				s_show.BurstPools(e, from, blood, mine); // small pools round him, which his own takes in
		}
		if (!cuts)
			continue;
		const LimbShape* l = ShapeOf(info, p, level);
		if (burst)
		{
			if (l != nullptr)
				BurstHead(d, info, *l, from, dir, force, blood, mine);
			s_show.Pieces(from, dir, force, blood, mine, 9, 1.0f);
			HeadGibs(from, dir, force, blood);
			s_host.Sound(SND_BURST, from, 1.0f, 95 + mine % 12);
		}
		else if (l != nullptr)
		{
			ThrowLimb(d, *l, from, dir, force, yaw, blood, mine);
			s_host.Sound((head & GOREMSG_BLADE) != 0 ? SND_CUT : SND_TEAR, from, 1.0f, 95 + mine % 12);
		}
		if (blood == BLOOD_OIL)
			s_host.Sound(SND_CLANG, from, 0.8f, 95 + mine % 12);
		else if (bleeds && blood != BLOOD_NONE)
		{
			StartJet(e, p);
			if (lost == 1)
				s_host.Sound(SND_SQUIRT, from, 0.7f, 95 + mine % 12);
		}
	}
	if (lost == 0)
	{
		if (bleeds && !missed)
		{
			s_show.Through(at, dir, force, blood, seed, (off & GOREMSG_PIECES) != 0);
			s_show.Spurt(at, Mul(dir, -1.0f), dir, force, blood, seed); // the killing shot, or a shot into a body, spurts as a hit does
		}
		if (cuts && (off & GOREMSG_PIECES) != 0)
		{
			s_show.Pieces(at, dir, force, blood, seed, 8, info != nullptr && info->ok && info->skel.height > 100 ? 1.6f : 1.0f);
			s_host.Sound(blood == BLOOD_OIL ? SND_CLANG : SND_SPLAT, at, 0.9f, 95 + seed % 12);
		}
	}
	if ((off & GOREMSG_PILE) != 0 && cuts)
	{
		if (bleeds)
		{
			s_show.Through(at, Vec(0, 0, 1), 200.0f, blood, seed + 91, true);
			SplashAround(e, at, blood, 160.0f, 1.4f);
		}
		s_show.Pieces(at, Unit(Add(dir, Vec(0, 0, 1))), 120.0f, blood, seed + 92, 14, 1.4f);
		s_host.Sound(SND_BURST, at, 1.0f, 80 + seed % 10);
		s_host.Sound(blood == BLOOD_OIL ? SND_CLANG : SND_SPLAT, at, 1.0f, 85 + seed % 10);
	}
	if (what == GOREMSG_DEATH)
	{
		Seen* s = SeenOf(e, true);
		s->last = s_time;
		s->freshDeath = true;
	}
	if (self)
		s_show.NoMist(); // his own eyes are in it
	return 1;
}

// ---- holes -------------------------------------------------------------------------------------------------------------------------------

// A body's size against a man's, for its pool: its skeleton's height, and for a creature its box's width too
float BodyScale(const cl_entity_t* ent, const Info* info, int player, bool corpse)
{
	float k = info != nullptr && info->ok && info->skel.height > 40 && info->skel.height < 400 ? info->skel.height / 72.0f : 1.0f;
	if (player == 0 && !corpse && ent != nullptr)
	{
		const float wide = ent->curstate.maxs[0] - ent->curstate.mins[0];
		if (wide > 1.0f)
			k = fmaxf(k, wide / 32.0f);
	}
	return k < 0.5f ? 0.5f : (k > 2.2f ? 2.2f : k);
}

// What a creature that is no person bleeds of a pool, against a person's of its size: msscript's mutants have models of their own, its people the
// players' (models/player)
const float CREATURE_POOL = 0.75f;
float PoolShare(const model_t* model, int player, bool corpse)
{
	return player == 0 && !corpse && model != nullptr && strncmp(model->name, "models/player/", 14) != 0 ? CREATURE_POOL : 1.0f;
}

// A hole, a cut or a stain of blood on a body's skin where `at` is, along `dir`: the oldest of its kind on that body goes past HOLES_EACH
void MakeMark(int ent, Info* info, const Mat* bones, V3 at, V3 dir, float size, unsigned int seed, unsigned char blood, bool slash, bool stain)
{
	HoleMesh mesh;
	if (!FindHole(info->data, info->skel, info->body, bones, at, dir, size, seed, mesh))
		return;
	int have = 0;
	Hole* use = nullptr;
	for (Hole& h : s_holes)
		if (h.ent == ent && h.model == info->model && h.stain == stain)
		{
			have++;
			if (use == nullptr || h.born < use->born)
				use = &h;
		}
	if (have < HOLES_EACH)
		use = &s_holes[s_nextHole++ % MAX_HOLES];
	use->ent = ent;
	use->model = info->model;
	use->body = info->body;
	use->born = s_time;
	use->blood = blood;
	use->slash = slash;
	use->stain = stain;
	use->dead = false;
	use->mesh = mesh;
}

void MakeHole(const Pending& p, Info* info, const Mat* bones) { MakeMark(p.ent, info, bones, p.at, p.dir, p.size, p.seed, p.blood, p.slash, false); }

// The renderer draws the blood on models (engine-h9-bloodpools.patch, h9_newrenderer 1, h9_nr_bloodmodels 1): no stains of the old look
bool NewModelBlood()
{
	return s_nr.model != nullptr && gEngfuncs.pfnGetCvarFloat("h9_newrenderer") >= 1.0f && gEngfuncs.pfnGetCvarFloat("h9_nr_bloodmodels") >= 1.0f;
}

// light from above and a little from the side, over what the place is lit with
V3 Shade(V3 light, V3 n)
{
	const float d = n.x * 0.32f - n.y * 0.24f + n.z * 0.92f;
	return Mul(light, 0.62f + 0.38f * d);
}

std::vector<Vertex> s_solidList[TEX_OPAQUE_N];

// ---- piles -------------------------------------------------------------------------------------------------------------------------------

// The pile of a body that is being drawn; middle: where its trunk is
void PileOf(int key, V3 middle, int blood, float tall, float sunk)
{
	Pile* use = nullptr;
	for (Pile& p : s_piles)
		if (p.size > 0 && p.key == key && Len(Sub(Vec(p.middle.x, p.middle.y, 0), Vec(middle.x, middle.y, 0))) < 48)
			use = &p;
	const bool isNew = use == nullptr;
	for (Pile& p : s_piles)
		if (isNew && (use == nullptr || (use->size > 0 && (p.size <= 0 || p.seen < use->seen))))
			use = &p;
	if (isNew)
	{
		memset(use, 0, sizeof(*use));
		use->key = key;
		use->born = s_time;
		use->size = 17.0f * tall;
		use->blood = (unsigned char)blood;
		if (s_cvLog->value != 0)
			gEngfuncs.Con_Printf("h9_gore client: a pile of %d at %.0f %.0f %.0f, blood %d\n", key, middle.x, middle.y, middle.z, blood);
	}
	if (isNew || Len(Sub(middle, use->middle)) > 1.5f)
	{
		use->middle = middle;
		GoreHull hull_;
		if (!s_host.Trace(Add(middle, Vec(0, 0, 6)), Add(middle, Vec(0, 0, -60.0f * tall)), use->at, use->n) || use->n.z < 0.5f)
		{
			use->at = middle;
			use->n = Vec(0, 0, 1);
		}
		use->light = s_host.Light(Add(use->at, Vec(0, 0, 3)));
	}
	use->seen = s_time;
	use->sunk = sunk * use->size * 0.8f;
}

void DrawPiles()
{
	for (Pile& p : s_piles)
	{
		if (p.size <= 0)
			continue;
		const float age = s_time - p.born;
		float sunk = p.sunk;
		if (s_time - p.seen > 0.5f || s_time < p.seen)
		{
			if (age > LIMB_LIFE || age < 0)
			{
				p.size = 0;
				continue;
			}
			const float going = (age - (LIMB_LIFE - LIMB_SINKS)) / LIMB_SINKS;
			sunk = fmaxf(sunk, going * p.size * 0.8f);
		}
		const V3 to = Sub(p.at, s_eye);
		if (Dot(to, to) > LIMB_FAR * LIMB_FAR || Dot(to, s_fwd) < -p.size || !MayCut(p.blood))
			continue;
		DrawPile(p.at, p.n, p.size, sunk, p.blood, (unsigned int)p.key, [&](int tex, const Corner* c, V3 n) {
			const V3 col = Shade(p.light, n);
			for (int i = 0; i < 3; i++)
				s_solidList[tex].push_back({c[i].at, col, c[i].u, c[i].v});
		});
	}
}

// ---- triangles -------------------------------------------------------------------------------------------------------------------------

void Emit(V3 at, V3 c, float u, float v)
{
	triangleapi_t* t = gEngfuncs.pTriAPI;
	const float most = fmaxf(c.x, fmaxf(c.y, c.z)), k = most > 1 ? 1 / most : 1;
	t->Color4f(c.x * k, c.y * k, c.z * k, 1.0f);
	t->TexCoord2f(u, v);
	t->Vertex3f(at.x, at.y, at.z);
}

void DrawList(std::vector<Vertex>& list, int tex)
{
	if (list.empty())
		return;
	if (H9Render_Bind(tex))
	{
		gEngfuncs.pTriAPI->Begin(TRI_TRIANGLES);
		for (const Vertex& v : list)
			Emit(v.at, v.c, v.u, v.v);
		gEngfuncs.pTriAPI->End();
	}
	list.clear();
}

void DrawWounds()
{
	for (const Wound& w : s_wounds)
	{
		const V3 light = s_host.Light(Add(w.centre, Mul(w.out, 2.0f)));
		DrawWound(w, [&](int tex, const Corner* c, V3 n) {
			const V3 col = Shade(light, n);
			for (int i = 0; i < 3; i++)
				s_solidList[tex].push_back({c[i].at, col, c[i].u, c[i].v});
		});
	}
	s_wounds.clear();
	for (int i = 0; i < TEX_OPAQUE_N; i++)
		DrawList(s_solidList[i], s_solidTex[i]);
}

void DrawHoles()
{
	if (s_holeVerts[0].empty() && s_holeVerts[1].empty() && s_holeVerts[2].empty())
		return;
	gEngfuncs.pTriAPI->RenderMode(kRenderTransAlpha);
	DrawList(s_holeVerts[2], s_bloodTex[BT_SPLAT][STEPS - 1]); // the stains under the holes
	DrawList(s_holeVerts[0], s_bloodTex[BT_HOLE][STEPS - 1]);
	DrawList(s_holeVerts[1], s_bloodTex[BT_SLASH][STEPS - 1]);
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
}

void DrawHeadPieces()
{
	for (HeadPiece& p : s_pieces)
	{
		if (!p.on)
			continue;
		const V3 to = Sub(p.f.pos, s_eye);
		const float far2 = Dot(to, to);
		if (far2 > LIMB_FAR * LIMB_FAR || far2 < 34.0f * 34.0f || Dot(to, s_fwd) < 0)
			continue;
		const studiohdr_t* hdr = (const studiohdr_t*)IEngineStudio.Mod_Extradata(p.model);
		if (hdr == nullptr || hdr->numtextures <= 0)
			continue;
		const mstudiotexture_t* tex = (const mstudiotexture_t*)((const byte*)hdr + hdr->textureindex);
		const short* skins = (const short*)((const byte*)hdr + hdr->skinindex);
		if (p.skin > 0 && p.skin < hdr->numskinfamilies)
			skins += p.skin * hdr->numskinref;
		Mat at = p.f.rot;
		at.m[0][3] = p.f.pos.x, at.m[1][3] = p.f.pos.y, at.m[2][3] = p.f.pos.z;
		int bound = -1;
		bool open = false;
		for (const ShellTri& t : p.shell.tris)
		{
			V3 v[3];
			for (int c = 0; c < 3; c++)
				v[c] = Apply(at, t.c[c].at);
			const V3 n = Unit(Cross(Sub(v[2], v[0]), Sub(v[1], v[0])));
			if (Dot(n, Sub(s_eye, v[0])) <= 0) // seen from inside: flesh
			{
				const V3 col = Shade(p.light, Mul(n, -1));
				for (int c = 0; c < 3; c++)
					s_solidList[TEX_MEAT_RED + p.blood].push_back({Apply(at, Mul(t.c[c].at, 0.9f)), col, t.c[c].at.x * 0.14f, t.c[c].at.y * 0.14f + t.c[c].at.z * 0.1f});
				continue;
			}
			if (t.mesh < 0 || t.mesh >= hdr->numskinref || skins[t.mesh] < 0 || skins[t.mesh] >= hdr->numtextures)
				continue;
			const mstudiotexture_t& m = tex[skins[t.mesh]];
			if (m.index != bound)
			{
				if (open)
					gEngfuncs.pTriAPI->End();
				open = H9Render_Bind(bound = m.index);
				if (open)
					gEngfuncs.pTriAPI->Begin(TRI_TRIANGLES);
			}
			if (!open)
				continue;
			const V3 col = Shade(p.light, n);
			for (int c = 0; c < 3; c++)
				Emit(v[c], col, t.c[c].s / (float)m.width, t.c[c].t / (float)m.height);
		}
		if (open)
			gEngfuncs.pTriAPI->End();
	}
}

void DrawBlood(int flat)
{
	static std::vector<Vertex> list[BT_ALL][STEPS];
	s_show.Draw(s_eye, s_right, s_up, flat, [&](int tex, V3 c, float alpha, const BloodCorner* t) {
		const V3 to = Sub(t[0].at, s_eye);
		if (Dot(to, to) > FAR_AWAY * FAR_AWAY)
			return;
		int step = (int)(alpha * STEPS + 0.5f) - 1;
		if (step < 0)
			return;
		step = step >= STEPS || s_bloodTex[tex][step] == 0 ? STEPS - 1 : step;
		for (int i = 0; i < 3; i++)
			list[tex][step].push_back({t[i].at, c, t[i].u, t[i].v});
	});
	gEngfuncs.pTriAPI->RenderMode(kRenderTransAlpha);
	for (int step = 0; step < STEPS; step++)
		for (int i = 0; i < BT_ALL; i++)
			DrawList(list[i][step], s_bloodTex[i][step]);
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
}

const size_t RENDERER_POOLS = 24; // as many as it takes (gl_nrblood.c BLOOD_POOLS)

// The pools as the new renderer draws them, liquid, and what lies wet and glossy on the floor (prints, fresh splashes), over the rest
void DrawLiquid()
{
	// The renderer's list anew for every view: the water's mirror is a view of its own, 20 times a second, and its pools were drawn again on top of
	// the main view's in those frames, so they blinked wherever water was in sight
	s_nr.begin();
	static std::vector<BloodShow::Liquid> near1;
	near1.clear();
	s_show.EachLiquid([&](const BloodShow::Liquid& q) {
		const V3 to = Sub(q.at, s_eye);
		if (Dot(to, to) <= FAR_AWAY * FAR_AWAY)
			near1.push_back(q);
	});
	if (near1.size() > RENDERER_POOLS) // the nearest
		std::nth_element(near1.begin(), near1.begin() + RENDERER_POOLS, near1.end(), [](const BloodShow::Liquid& a, const BloodShow::Liquid& b) {
			const V3 x = Sub(a.at, s_eye), y = Sub(b.at, s_eye);
			return Dot(x, x) < Dot(y, y);
		}), near1.resize(RENDERER_POOLS);
	for (const BloodShow::Liquid& q : near1)
	{
		float d[21 + LID_POINTS];
		const V3 v[4] = {q.at, q.n, q.u, q.colour};
		for (int i = 0; i < 4; i++)
			d[i * 3] = v[i].x, d[i * 3 + 1] = v[i].y, d[i * 3 + 2] = v[i].z;
		d[12] = q.alpha, d[13] = q.wet, d[14] = q.gloss, d[15] = q.dilute, d[16] = q.cover, d[17] = q.acid, d[18] = (float)q.ground, d[19] = (float)q.key;
		d[20] = (float)LID_POINTS;
		for (int i = 0; i < LID_POINTS; i++)
			d[21 + i] = q.rad[i];
		s_nr.pool(d, 21 + LID_POINTS);
	}
	if (s_nr.wet != nullptr)
		s_show.EachWet([&](int tex, V3 at, V3 u, V3 v, float wet) {
			const V3 to = Sub(at, s_eye);
			if (wet <= 0.02f || Dot(to, to) > 900.0f * 900.0f || tex < 0 || tex >= BT_N || s_bloodTex[tex][STEPS - 1] <= 0)
				return;
			const float d[11] = {(float)s_bloodTex[tex][STEPS - 1], at.x, at.y, at.z, u.x, u.y, u.z, v.x, v.y, v.z, wet};
			s_nr.wet(d, 11);
		});
	if (s_nr.draw() == 0)
		s_nrBroken = true; // it said it would and did not: the pools as before from the next frame
}

void NoteView()
{
	float o[3], f[3], r[3], u[3];
	IEngineStudio.GetViewInfo(o, u, r, f);
	s_eye = From(o);
	s_up = From(u);
	s_right = From(r);
	s_fwd = From(f);
}
} // namespace

// ---- tests (docs/RAGDOLLS.txt): blood without a fight, for this game alone --------------------------------------------------------------

int Arg(int i, int otherwise) { return gEngfuncs.Cmd_Argc() > i ? atoi(gEngfuncs.Cmd_Argv(i)) : otherwise; }

// where the view looks, on what it meets within 600 units
bool LookAt(V3& at, V3& n)
{
	GoreHull hull_;
	return s_host.Trace(s_eye, Add(s_eye, Mul(s_fwd, 600.0f)), at, n);
}

// cl_h9_gore_testpool [blood 0-4] [size]: a pool where you look, as under a body that bled there
void TestPool()
{
	V3 at, n;
	NoteView();
	if (Mode() == 0 || !LookAt(at, n))
		return;
	static int key = 0;
	s_gotGore = true;
	s_show.now = s_time = gEngfuncs.GetClientTime();
	GoreHull hull_;
	s_show.PoolUnder(-500000 - (++key % 1000), Add(at, Vec(0, 0, 8)), Arg(1, BLOOD_RED) % BLOOD_N, (float)Arg(2, 44), false);
}

// cl_h9_gore_testhit [blood 0-4] [force 0-255] [0 a hit, 1 a burst head, 2 an arm off]: as the server's H9Gore would say of the body nearest to
// where you look (any player, monster or NPC drawn), or of the place you look at
void TestHit()
{
	NoteView();
	if (Mode() == 0)
		return;
	const int blood = Arg(1, BLOOD_RED) % BLOOD_N, what = Arg(3, 0);
	const float force = (float)Arg(2, 60);
	int e = 0;
	float best = 0.97f;
	V3 at = Add(s_eye, Mul(s_fwd, 120.0f));
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	for (const NearBody& b : s_near)
	{
		if (b.ent <= 0 || s_time - b.seen > 0.5f || (me != nullptr && b.ent == me->index))
			continue;
		const V3 mid = Add(b.origin, Vec(0, 0, b.ent <= gEngfuncs.GetMaxClients() ? 10.0f : 30.0f)), to = Sub(mid, s_eye);
		const float k = Dot(Unit(to), s_fwd);
		if (k > best)
			best = k, e = b.ent, at = Sub(mid, Mul(Unit(to), 9.0f));
	}
	s_gotGore = true;
	s_show.now = s_time = gEngfuncs.GetClientTime();
	GoreHull hull_;
	const V3 dir = Unit(Sub(at, s_eye));
	if (e > 0)
	{
		StainAt(e, at, blood, what == 0 ? 0.2f + force / 400.0f : 0.7f, what == 0 ? 4.0f : 6.0f);
		SplashAround(e, at, blood, what == 1 ? 130.0f : (what == 2 ? 80.0f : 56.0f), what == 0 ? 0.6f : 1.3f);
	}
	s_show.Through(at, dir, what == 0 ? force : 180.0f, blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000), what != 0);
	if (what == 0)
		s_show.Spurt(at, Mul(dir, -1.0f), dir, force, blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000));
	else
	{
		s_show.Pieces(at, dir, force, blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000), what == 1 ? 9 : 4, 1.0f);
		if (what == 1)
			s_show.BurstPools(e > 0 ? e : 4000, Add(at, Vec(0, 0, -20)), blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000));
	}
}

// cl_h9_gore_testfeet [steps] [blood 0-4]: your feet as if you had walked through a pool
void TestFeet()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (Mode() == 0 || me == nullptr)
		return;
	s_gotGore = true;
	s_show.now = gEngfuncs.GetClientTime();
	s_show.GiveSteps(me->index, Arg(1, FEET_STEPS), Arg(2, BLOOD_RED) % BLOOD_N);
}

// cl_h9_gore_testself [blood 0-4] [hits 1-6]: blood on your own body where hits would leave it (seen in thirdperson: give it while the
// camera is there) and on your hands
void TestSelf()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (Mode() == 0 || me == nullptr)
		return;
	const int blood = Arg(1, BLOOD_RED) % BLOOD_N, hits = Arg(2, 3);
	s_gotGore = true;
	s_show.now = s_time = gEngfuncs.GetClientTime();
	const V3 o = From(me->origin);
	const float yaw = me->angles[1] * (3.14159265f / 180.0f);
	const V3 f = Vec(cosf(yaw), sinf(yaw), 0), r = Vec(sinf(yaw), -cosf(yaw), 0);
	static const float spots[6][3] = {{8, 0, 14}, {6, 9, 6}, {6, -4, -16}, {7, -9, 10}, {-7, 0, 18}, {5, 4, -28}}; // ahead, right, up from the origin
	for (int i = 0; i < hits && i < 6; i++)
		StainAt(me->index, Add(o, Add(Mul(f, spots[i][0]), Add(Mul(r, spots[i][1]), Vec(0, 0, spots[i][2])))), blood, 0.8f, 5.0f);
	if (HandStains(s_rules))
		s_hands.Bleed(0, Vec(0, 0, 0), blood, 0.8f, 4.5f, s_time);
}

// ---- from the rest of the client ---------------------------------------------------------------------------------------------------------

void H9Gore_Init()
{
	s_cvGore = CVAR_CREATE("cl_h9_gore", "2", FCVAR_ARCHIVE); // 0 none, 1 blood only, 2 limbs too
	s_cvLog = CVAR_CREATE("cl_h9_gore_log", "0", 0);
	s_cvDm = CVAR_CREATE("cl_h9_gore_dm", "50", FCVAR_ARCHIVE);
	s_cvHeadGibs = CVAR_CREATE("cl_h9_gore_headgibs", "8", FCVAR_ARCHIVE);
	s_cvGibScale = CVAR_CREATE("cl_h9_gore_gibscale", "0.5", FCVAR_ARCHIVE); // the size of a burst head's gibs (1: Half-Life's own)
	s_cvFootprints = CVAR_CREATE("cl_h9_gore_footprints", "1", FCVAR_ARCHIVE); // bloody feet leave prints
	s_cvWade = CVAR_CREATE("cl_h9_gore_wade", "1", FCVAR_ARCHIVE);             // feet in a fresh pool are bloody; liquid pools (h9_newrenderer)
	s_cvSpurts = CVAR_CREATE("cl_h9_gore_spurts", "1", FCVAR_ARCHIVE);         // a hit spurts from the wound
	s_cvTrails = CVAR_CREATE("cl_h9_gore_trails", "1", FCVAR_ARCHIVE);         // the wounded drip and smear as they move
	s_cvBodyBlood = CVAR_CREATE("cl_h9_gore_bodyblood", "1", FCVAR_ARCHIVE);    // blood on bodies at all
	s_cvStains = CVAR_CREATE("cl_h9_gore_stains", "150", FCVAR_ARCHIVE);       // seconds it lasts on the living, 0 till washed off or death
	s_cvStainCover = CVAR_CREATE("cl_h9_gore_stains_cover", "35", FCVAR_ARCHIVE); // percent of a bone's part at most
	s_cvSplashOn = CVAR_CREATE("cl_h9_gore_splash", "1", FCVAR_ARCHIVE);       // on bystanders
	s_cvHands = CVAR_CREATE("cl_h9_gore_hands", "1", FCVAR_ARCHIVE);           // on your own first-person hands
	gEngfuncs.pfnAddCommand((char*)"cl_h9_gore_testpool", TestPool);
	gEngfuncs.pfnAddCommand((char*)"cl_h9_gore_testhit", TestHit);
	gEngfuncs.pfnAddCommand((char*)"cl_h9_gore_testfeet", TestFeet);
	gEngfuncs.pfnAddCommand((char*)"cl_h9_gore_testself", TestSelf);
	s_cvInfo = CVAR_CREATE("_h9gore", Mode() > 0 ? "1" : "0", 0);
	gEngfuncs.pfnHookUserMsg("H9Gore", MsgFunc_H9Gore);
	s_show.host = &s_host;
	s_show.Clear();
}

void H9Gore_VidInit()
{
	s_own = OwnWord();
	for (BleedClock& c : s_bleed)
		c = BleedClock();
	s_infos.clear();
	s_show.Clear();
	for (Limb& l : s_limbs)
		l.on = false;
	for (HeadPiece& p : s_pieces)
	{
		p.on = false;
		p.shell.tris.clear();
	}
	for (Hole& h : s_holes)
		h.ent = 0;
	memset(s_pending, 0, sizeof(s_pending));
	memset(s_jets, 0, sizeof(s_jets));
	memset(s_players, 0, sizeof(s_players));
	memset(s_seen, 0, sizeof(s_seen));
	memset(s_piles, 0, sizeof(s_piles));
	s_wounds.clear();
	s_holeVerts[0].clear();
	s_holeVerts[1].clear();
	s_holeVerts[2].clear();
	s_time = s_lastTime = 0;
	s_gotGore = false;
	for (BodyStains& b : s_stained)
		b = BodyStains();
	for (BodyStains& b : s_lastLife)
		b = BodyStains();
	s_hands = BodyStains();
	memset(s_stainWait, 0, sizeof(s_stainWait));
	memset(s_near, 0, sizeof(s_near));
	s_nrBroken = s_nrPools = false;
	LoadPictures();
}

void H9Gore_NoteOwnState(int ent, int sent, int stunts, float health)
{
	if (s_own.Seen(ent, sent, stunts, health) && ent > 0 && ent < MAX_BLEEDING)
		s_bleed[ent].Healed(); // healed: he stops bleeding at once
}

void H9Gore_NotePlayer(int player, int word, int solid)
{
	if (player < 1 || player > MAX_PLAYERS)
		return;
	if (player == s_own.ent)
		word = s_own.word; // his own state's iuser4 is his stunt bits by now: without this his own model lacked nothing until his body lay
	PlayerKnown& k = s_players[player];
	if ((k.solid == SOLID_NOT) != (solid == SOLID_NOT))
		s_show.Forget(player); // he died or came back: no bloody boots carried over either way
	if (k.solid == SOLID_NOT && solid != SOLID_NOT) // back among the living: his skin is whole
	{
		for (Hole& h : s_holes)
			if (h.ent == player)
				h.ent = 0;
		// and clean (his body keeps what was on him)
		if (BodyStains* b = StainsOf(player, false))
			b->Clear();
		const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
		if (me != nullptr && me->index == player)
			s_hands.Clear();
	}
	else if (k.solid != SOLID_NOT && solid == SOLID_NOT)
		BodyDied(player, player);
	// badly hurt from now (the server's drips): he bleeds from here, if no hit was seen; no longer badly hurt (healed): he stops
	State was, now;
	const bool dripped = UnpackState(k.word, was) && was.drips, drips = UnpackState(word, now) && now.drips;
	if (drips && !dripped && s_bleed[player].Left(s_time) <= 0.0f)
		s_bleed[player].Hit(s_time);
	else if (dripped && !drips && now.Whole() && !now.bled)
		s_bleed[player].Healed();
	k.word = word;
	k.solid = solid;
	if (word != 0)
		s_gotGore = true;
}

bool H9Gore_IsLimb(const cl_entity_t* ent)
{
	const char* p = (const char*)ent;
	return p >= (const char*)s_limbs && p < (const char*)(s_limbs + MAX_LIMBS);
}

void H9Gore_CreateEntities()
{
	if (s_cvInfo == nullptr)
		return;
	const char* want = Mode() > 0 ? "1" : "0";
	if (s_cvInfo->string == nullptr || 0 != strcmp(s_cvInfo->string, want))
		gEngfuncs.Cvar_Set((char*)"_h9gore", (char*)want);

	s_time = gEngfuncs.GetClientTime();
	const float dt = s_time - s_lastTime;
	s_lastTime = s_time;
	if (!s_gotGore || Mode() == 0)
		return;
	const float step = dt < 0 ? 0 : (dt > 0.25f ? 0.25f : dt);
	GoreHull hull_;
	s_show.now = s_time;
	s_show.life = DeathmatchLife();
	// the switches, the renderer's liquid pools (engine-h9-bloodpools.patch) and the weather for this frame
	FindRenderer();
	s_nrPools = !s_nrBroken && s_nr.begin != nullptr && s_nr.pool != nullptr && s_nr.draw != nullptr && s_cvWade->value != 0 && s_nr.begin() != 0;
	Switch(s_show, Mode(), s_cvSpurts->value != 0, s_cvTrails->value != 0, s_cvFootprints->value != 0, s_cvWade->value != 0, s_nrPools);
	s_show.splashes = gEngfuncs.pfnGetCvarFloat("cl_h9_splashes") != 0; // the weather's (h9_weather.cpp)
	s_rules.body = Mode() > 0 && s_cvBodyBlood->value != 0;
	s_rules.seconds = s_cvStains->value;
	s_rules.cover = s_cvStainCover->value;
	s_rules.splash = s_cvSplashOn->value != 0;
	s_rules.hands = s_cvHands->value != 0;
	s_stainLife = StainLife(s_rules, s_show.life);
	Weather& wx = s_show.weather;
	H9Weather_Amounts(&wx.rain, &wx.snow, &wx.sand, &wx.water, &wx.acid, &wx.snowing);
	s_show.Step(step);
	NoteView();
	s_sentModels = 0;

	// this player walks too, from where the camera has him (his own model is not drawn in first person)
	const cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local != nullptr && local->index > 0 && (local->curstate.solid == SOLID_NOT || g_iUser1 != 0))
		s_show.Forget(local->index); // dead, or a spectator whose "player" is the camera: no bloody boots, no trail
	if (local != nullptr && local->index > 0 && local->curstate.solid != SOLID_NOT && g_iUser1 == 0)
	{
		const V3 o = From(local->origin);
		NearBody* n = NearOf(local->index, true);
		const float since = s_time - n->seen;
		n->vel = since > 0 && since < 0.5f ? Mul(Sub(o, n->origin), 1.0f / since) : Vec(0, 0, 0);
		n->origin = o;
		n->seen = s_time;
		n->alive = true;
		const bool ducked = local->curstate.usehull == 1;
		const V3 feet = Add(o, Vec(0, 0, ducked ? -18.0f : -36.0f));
		s_show.Walk(local->index, feet, 1.0f, ducked, false, H9Weather_OwnPrints());
		State st;
		const int word = local->index <= MAX_PLAYERS ? s_players[local->index].word : 0;
		if (UnpackState(word, st) && MayBleed(st.blood))
		{
			const BodyStains* b = StainsOf(local->index, false);
			const float hurt = BleedHurt(st.drips, b != nullptr ? b->Total(s_time, s_stainLife) : 0.0f, BleedLeft(local->index));
			s_show.Trail(local->index, o, feet, n->vel, hurt, st.blood);
		}
	}
	// the blood on bodies: rain under the sky washes it off, water at once
	for (BodyStains& b : s_stained)
	{
		if (b.key == 0)
			continue;
		const NearBody* n = NearOf(b.key, false);
		if (n == nullptr || s_time - n->seen > 2.0f)
		{
			if (!b.body && s_time - b.seen > (s_stainLife > 0 ? s_stainLife : 600.0f))
				b.key = 0;
			continue;
		}
		const float p[3] = {n->origin.x, n->origin.y, n->origin.z + 20.0f};
		b.Step(step, s_time, s_stainLife, H9Weather_Sky(p) ? wx.rain : 0.0f, s_host.InWater(Vec(p[0], p[1], p[2])));
	}
	s_hands.Step(step, s_time, s_stainLife, H9Weather_Sky(&s_eye.x) ? wx.rain : 0.0f, s_host.InWater(s_eye));

	// the badly hurt drip
	for (int i = 1; i <= gEngfuncs.GetMaxClients() && i <= MAX_PLAYERS; i++)
	{
		PlayerKnown& k = s_players[i];
		State st;
		if (k.word == 0 || !UnpackState(k.word, st) || !st.drips || k.nextDrip > s_time || !MayBleed(st.blood))
			continue;
		const float gap = BadlyHurtGap(BleedLeft(i), gEngfuncs.pfnRandomFloat(0.0f, 1.0f));
		if (gap <= 0.0f)
			continue; // DRIP_SECONDS since his last hit: badly hurt or not, he drips no more
		k.nextDrip = s_time + gap;
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (e == nullptr || (local != nullptr && e != local && e->curstate.messagenum != local->curstate.messagenum))
			continue;
		const V3 at = From(e->origin);
		s_show.DripFrom(Add(at, Vec(gEngfuncs.pfnRandomFloat(-9, 9), gEngfuncs.pfnRandomFloat(-9, 9), gEngfuncs.pfnRandomFloat(-8, 6))), st.blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000));
	}

	const auto trace = [](V3 a, V3 b, V3& at, V3& n) { return s_host.Trace(a, b, at, n); };
	for (HeadPiece& p : s_pieces)
	{
		if (!p.on)
			continue;
		if (s_time - p.born > SHELL_LIFE)
		{
			p.on = false;
			continue;
		}
		if (!p.f.lying)
		{
			Fly(p.f, step, trace, [&](V3 at, V3 n, float speed) {
				if (speed > 120 && MayBleed(p.blood))
					s_show.Splash(at, n, Unit(p.f.vel), 2.5f, p.blood, (unsigned int)speed + p.blood, false);
			});
			p.light = s_host.Light(p.f.pos);
		}
	}

	float nearest[LIMBS_DRAWN];
	int drawn = 0;
	for (Limb& l : s_limbs)
	{
		l.drawn = false;
		if (!l.on)
			continue;
		const float age = s_time - l.born;
		if (age > LIMB_LIFE || !MayCut(l.blood))
		{
			l.on = false;
			continue;
		}
		if (!l.f.lying)
		{
			Fly(l.f, step, trace, [&](V3 at, V3 n, float speed) {
				if (speed < 60)
					return;
				if (MayBleed(l.blood) && speed > 120)
					s_show.Splash(at, n, Unit(l.f.vel), 6.0f, l.blood, l.seed + (unsigned int)speed, false);
				if (!l.landed)
					s_host.Sound(l.blood == BLOOD_OIL ? SND_CLANG : SND_FALL, at, 0.8f, 92 + l.seed % 16);
				l.landed = true;
			});
			if (l.f.lying && s_cvLog->value != 0)
				gEngfuncs.Con_Printf("h9_gore client: limb %u part %d rests at %.1f %.1f %.1f\n", l.seed0, l.part, l.f.pos.x, l.f.pos.y, l.f.pos.z);
			if (s_time > l.nextDrop && MayBleed(l.blood))
			{
				l.nextDrop = s_time + 0.05f;
				s_show.AddDrop(l.f.pos, Mul(l.f.vel, 0.35f), 0.7f, l.blood, (l.seed++ & 3) == 0);
			}
		}
		if (l.f.lying && age < 25.0f && MayBleed(l.blood))
			s_show.LimbPool((int)(&l - s_limbs) + 1, l.f.pos, l.blood, 9.0f); // a smaller pool where it lies
		V3 pos = l.f.pos;
		if (age > LIMB_LIFE - LIMB_SINKS) // goes into the floor, and is gone
			pos.z -= (age - (LIMB_LIFE - LIMB_SINKS)) / LIMB_SINKS * (l.f.thick * 2.0f + 2.0f);
		for (int i = 0; i < 3; i++)
		{
			const float c = i == 0 ? pos.x : (i == 1 ? pos.y : pos.z);
			l.ent.origin[i] = l.ent.curstate.origin[i] = l.ent.prevstate.origin[i] = c;
		}
		const V3 to = Sub(pos, s_eye);
		const float far1 = Len(to);
		if (far1 > LIMB_FAR || far1 < 26.0f || Dot(to, s_fwd) < -20.0f)
			continue;
		// the nearest few: each is a draw of the whole model
		int at = drawn < LIMBS_DRAWN ? drawn : LIMBS_DRAWN - 1;
		if (drawn >= LIMBS_DRAWN && far1 >= nearest[at])
			continue;
		if (drawn >= LIMBS_DRAWN)
			for (Limb& o : s_limbs)
				if (o.drawn && Len(Sub(From(o.ent.origin), s_eye)) >= nearest[at] - 0.01f)
				{
					o.drawn = false;
					break;
				}
		for (; at > 0 && nearest[at - 1] > far1; at--)
			nearest[at] = nearest[at - 1];
		nearest[at] = far1;
		drawn = drawn < LIMBS_DRAWN ? drawn + 1 : drawn;
		l.drawn = true;
	}
	for (Limb& l : s_limbs)
		if (l.on && l.drawn)
			gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, &l.ent);
}

namespace
{
// The blood on a body's model for the renderer: its stains where its bones are now, and its boots (h9_nr_bloodmodels). key -1 the view model
void SendModel(int key, const BodyStains* b, const Mat* bones, int numbones, float feetZ, float tall, int feetKey)
{
	if (s_nr.model == nullptr || !s_rules.body)
		return;
	float d[8 + 10 * MAX_STAINS];
	int n = 0;
	const BloodShow::Liquid* none = nullptr;
	(void)none;
	const Feet* f = feetKey != 0 ? s_show.FeetFor(feetKey) : nullptr;
	const float boots = f != nullptr ? Clamp01((float)f->steps / FEET_STEPS) : 0.0f;
	const V3 bc = f != nullptr ? BloodColour(f->blood, f->dry, false) : Vec(0, 0, 0);
	d[0] = bc.x, d[1] = bc.y, d[2] = bc.z, d[3] = boots, d[4] = feetZ, d[5] = (6.0f + 12.0f * boots) * tall;
	d[6] = f != nullptr ? (f->blood == BLOOD_OIL ? 0.8f : Wetness(f->dry + (s_time - f->seen))) : 0.0f;
	for (int i = 0; b != nullptr && i < MAX_STAINS; i++)
	{
		const Stain& t = b->s[i];
		const float k = b->Shows(i, s_time, s_stainLife);
		if (k <= 0.01f || t.bone < 0 || t.bone >= numbones)
			continue;
		const V3 at = Apply(bones[t.bone], t.local), c = t.Colour(s_time);
		float* o = d + 8 + 10 * n++;
		o[0] = at.x, o[1] = at.y, o[2] = at.z, o[3] = t.radius, o[4] = k, o[5] = t.Wet(s_time), o[6] = c.x, o[7] = c.y, o[8] = c.z, o[9] = t.Run(s_time);
	}
	if (n == 0 && boots <= 0)
		return;
	d[7] = (float)n;
	s_nr.model(key, d, 8 + 10 * n);
}

// Each living player, monster and NPC drawn, before anything else of the gore: where it is and how fast it goes, its feet in the blood, the
// drops of the wounded, the blood that landed on it since it was last drawn, and that blood to the renderer
void NoteBody(cl_entity_t* ent, model_t* model, void* header, Mat* b, int player, bool corpse)
{
	if (Mode() == 0 || ent->index <= 0 || H9Gore_IsLimb(ent) || header == nullptr)
		return;
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const int e = ent->index;
	const bool own = me != nullptr && e == me->index;
	const bool alive = h9gore::BodyAlive(player > 0, ent->curstate.solid, corpse, ent->curstate.movetype == MOVETYPE_STEP); // never by a player's solid (h9_gore_wade.h)
	const int numbones = ((const studiohdr_t*)header)->numbones;
	NearBody* n = NearOf(e, true);
	const V3 o = From(ent->origin);
	const bool first = n->seen != s_time; // the model may be drawn twice a frame (a mirror)
	if (first && !own)
	{
		const float since = s_time - n->seen;
		n->vel = since > 0 && since < 0.5f ? Mul(Sub(o, n->origin), 1.0f / since) : Vec(0, 0, 0);
		if (n->alive && !alive && player == 0)
			BodyDied(e, 0); // a monster's body is the monster: it keeps its blood
		n->origin = o;
		n->seen = s_time;
		n->alive = alive;
	}
	State st;
	const int word = player > 0 && !corpse && player <= MAX_PLAYERS ? s_players[player].word : ent->curstate.iuser4;
	const bool told = UnpackState(word, st);
	float feetZ = o.z, tall = 1.0f;
	if (player > 0 && !corpse)
		feetZ = o.z + (ent->curstate.usehull == 1 ? -18.0f : -36.0f);
	else if (!corpse)
	{
		feetZ = o.z + ent->curstate.mins[2];
		const float high = ent->curstate.maxs[2] - ent->curstate.mins[2];
		tall = high > 8.0f ? Clamp01(high / 72.0f) * 1.5f + 0.25f : 1.0f;
	}
	if (first && !own && alive)
	{
		float size = 1.0f;
		bool crawl = false;
		if (player == 0)
		{
			const float wide = ent->curstate.maxs[0] - ent->curstate.mins[0], high = ent->curstate.maxs[2] - ent->curstate.mins[2];
			size = wide > 1.0f ? fminf(fmaxf(wide / 32.0f, 0.6f), 2.5f) : 1.0f;
			crawl = high > 1.0f && high < 30.0f; // what drags itself along leaves smears
		}
		const V3 feet = Vec(o.x, o.y, feetZ);
		s_show.Walk(e, feet, size, ent->curstate.usehull == 1 && player > 0, crawl, H9Weather_LeavesPrints(model, header, player > 0));
		if (told && MayBleed(st.blood))
		{
			const BodyStains* bs = StainsOf(e, false);
			const float hurt = BleedHurt(st.drips, bs != nullptr ? bs->Total(s_time, s_stainLife) : 0.0f, BleedLeft(e));
			s_show.Trail(e, Add(feet, Vec(0, 0, 30.0f * tall)), feet, n->vel, hurt, st.blood);
		}
	}
	// the blood that landed on it, on the bone nearest to where it landed
	for (StainWait& w : s_stainWait)
	{
		if (w.ent != e || w.born <= 0)
			continue;
		if (s_time - w.born < 0.6f && MayBleed(w.blood) && numbones > 0)
		{
			int best = 0;
			float near1 = 1e9f;
			for (int i = 0; i < numbones && i < MAXSTUDIOBONES; i++)
			{
				const float d = Len(Sub(Col(b[i], 3), w.at));
				if (d < near1)
					near1 = d, best = i;
			}
			BodyStains* bs = StainsOf(e, true);
			bs->seen = s_time;
			float r = 0;
			const bool took = bs->Bleed(best, Apply(Inverse(b[best]), w.at), w.blood, w.amount, w.radius, s_time, CoverShare(s_rules.cover), &r);
			if (!alive)
				bs->body = true;
			// and for the old renderer, the same blood as a picture on the skin (drawn only while the renderer draws none: NewModelBlood), as big as
			// the stain got under the cover
			Info* info = took && r >= 1.0f && w.amount >= 0.12f ? InfoOf(model, ent->curstate.body) : nullptr;
			if (info != nullptr && info->ok && info->data.p == (const unsigned char*)header)
			{
				const V3 in = Sub(Col(b[best], 3), w.at);
				const V3 dir = Len(in) > 0.5f ? Unit(in) : Vec(0, 0, -1);
				MakeMark(e, info, b, Sub(w.at, Mul(dir, 6.0f)), dir, 1.5f + r * 0.8f, (unsigned int)(w.born * 1000.0f) + (unsigned int)e * 31u, w.blood, false, true);
			}
		}
		w.born = 0;
	}
	BodyStains* bs = StainsOf(e, false);
	if (bs != nullptr)
		bs->seen = s_time;
	if (s_sentFrame != s_time)
	{
		s_sentFrame = s_time;
		s_sentModels = 0;
	}
	if (s_sentModels < MODELS_SENT && Len(Sub(o, s_eye)) < STAIN_FAR && ent->curstate.rendermode == kRenderNormal)
	{
		s_sentModels++;
		// bloody boots only on a body that stands: one in its death sequence lies within the boots' height of its feet (BootsOn)
		float top = -1e9f;
		for (int i = 0; i < numbones && i < MAXSTUDIOBONES; i++)
			top = fmaxf(top, Col(b[i], 3).z);
		const float height = player > 0 ? (ent->curstate.usehull == 1 ? 36.0f : 72.0f) : ent->curstate.maxs[2] - ent->curstate.mins[2];
		const bool upright = BootsOn(1.0f, top - feetZ, height) > 0.0f;
		SendModel(e, bs, b, numbones, feetZ, tall, alive && upright ? e : 0);
	}
}
} // namespace

void H9Gore_ViewHands(void* header)
{
	const studiohdr_t* hdr = (const studiohdr_t*)header;
	if (Mode() == 0 || !HandStains(s_rules) || hdr == nullptr || s_nr.model == nullptr || !s_hands.Any(s_time, s_stainLife))
		return;
	float(*bones)[MAXSTUDIOBONES][3][4] = (float(*)[MAXSTUDIOBONES][3][4])IEngineStudio.StudioGetBoneTransform();
	if (bones == nullptr)
		return;
	// the hands: bones named for a hand, a palm or a wrist (the view models' arms are the player's own: h9_hands.cpp)
	BodyStains on;
	const mstudiobone_t* bone = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	int found = 0;
	for (int i = 0; i < hdr->numbones && i < MAXSTUDIOBONES && found < 2; i++)
	{
		char lower[32];
		int k = 0;
		for (; k < 31 && bone[i].name[k] != 0; k++)
			lower[k] = (char)((bone[i].name[k] >= 'A' && bone[i].name[k] <= 'Z') ? bone[i].name[k] + 32 : bone[i].name[k]);
		lower[k] = 0;
		if (strstr(lower, "hand") == nullptr && strstr(lower, "palm") == nullptr && strstr(lower, "wrist") == nullptr)
			continue;
		if (found == 1 && on.s[0].bone >= 0 && bone[i].parent == on.s[0].bone)
			continue; // a finger of the same hand
		on.s[found] = s_hands.s[0].On() ? s_hands.s[0] : s_hands.s[1];
		on.s[found].bone = i;
		on.s[found].local = Vec(0, 0, 0);
		on.s[found].radius = fminf(on.s[found].radius, 4.5f); // a splash on the hand, not a red glove
		found++;
	}
	if (found > 0)
		SendModel(-1, &on, reinterpret_cast<const Mat*>(&(*bones)[0]), hdr->numbones, -10000.0f, 1.0f, 0);
}

void H9Gore_Pose(cl_entity_t* ent, model_t* model, void* header, float bones[][3][4], int player, bool corpse, int top, int bottom)
{
	NoteBody(ent, model, header, reinterpret_cast<Mat*>(bones), player, corpse);
	if (player > 0 && !corpse && player <= MAX_PLAYERS)
		s_players[player].body = ent->curstate.body;
	if (!s_gotGore && ent->curstate.iuser4 == 0)
		return;
	if (Mode() == 0 || ent->index <= 0 || H9Gore_IsLimb(ent))
		return;
	const int e = player > 0 && !corpse ? player : ent->index;
	GoreHull line_; // what is laid from here falls on the floor by a line. By this player's own size it hung 36 units over it under who jumped
	State st;
	const bool told = UnpackState(player > 0 && !corpse && player <= MAX_PLAYERS ? s_players[player].word : ent->curstate.iuser4, st);
	bool wanted = told;
	for (int i = 0; i < 8 && !wanted; i++)
		wanted = s_pending[i].ent == e && s_pending[i].born > 0;
	for (int i = 0; i < MAX_HOLES && !wanted; i++)
		wanted = s_holes[i].ent == e || (corpse && s_holes[i].ent == player);
	if (!wanted)
		return;
	s_gotGore = true;
	Info* info = InfoOf(model, ent->curstate.body);
	Mat* b = reinterpret_cast<Mat*>(bones);
	if (told && st.pile && MayCut(st.blood))
	{
		// nothing of the model is left to see: all of it in one point, in the pile
		const int count = header != nullptr ? ((const studiohdr_t*)header)->numbones : 0;
		if (count <= 0 || count > MAXSTUDIOBONES)
			return;
		const bool human = info != nullptr && info->ok && info->data.p == (const unsigned char*)header && info->skel.pelvis >= 0 && info->skel.neck >= 0;
		V3 middle = Vec(0, 0, 0);
		for (int i = 0; i < count && !human; i++)
			middle = Add(middle, Mul(Col(b[i], 3), 1.0f / count));
		if (human)
			middle = Mul(Add(Col(b[info->skel.pelvis], 3), Col(b[info->skel.neck], 3)), 0.5f);
		const float high = info != nullptr && info->ok ? info->skel.height : 72.0f;
		float tall = high > 40 && high < 400 ? high / 72.0f : 1.0f;
		tall = tall > 2.5f ? 2.5f : tall;
		const int key = corpse ? player : e;
		PileOf(key, middle, st.blood, tall, ent->curstate.rendermode == kRenderNormal ? 0.0f : 1.0f - ent->curstate.renderamt / 255.0f);
		if (MayBleed(st.blood))
		{
			s_show.now = s_time;
			GoreHull hull_;
			s_show.BodyPool(key, middle, st.blood, DeathPoolSize(tall, 2, 1) * PoolShare(model, player, corpse), false, 96.0f * tall, e);
		}
		Seen* was = SeenOf(e, true);
		const int word = player > 0 && !corpse && player <= MAX_PLAYERS ? s_players[player].word : ent->curstate.iuser4;
		if (word != was->word && s_cvLog->value != 0)
			gEngfuncs.Con_Printf("h9_gore client: body %d of player %d is %08x\n", e, player, word);
		was->word = word;
		was->last = s_time;
		for (Hole& h : s_holes)
			if (h.ent == e)
				h.ent = 0;
		for (int i = 0; i < count; i++)
		{
			memset(&b[i], 0, sizeof(Mat));
			b[i].m[0][3] = middle.x, b[i].m[1][3] = middle.y, b[i].m[2][3] = middle.z - 4.0f;
		}
		return;
	}
	if (info == nullptr || info->data.p != (const unsigned char*)header || !info->ok)
		return;
	const int frame = (int)(s_time * 1000.0f);
	const bool dead = told && !st.drips;

	Seen* s = nullptr;
	if (told || corpse)
	{
		s = SeenOf(e, true);
		const bool isNew = s->last <= 0 || s->model != model || s_time - s->last > 5.0f;
		const V3 origin = From(ent->curstate.origin);
		if (corpse && (s->player != player || Len(Sub(origin, s->origin)) > 64.0f)) // a body seen for the first time: it has the holes its player had
		{
			for (Hole& h : s_holes)
				if (h.ent == e)
					h.ent = 0;
			const Seen* was = SeenOf(player, false);
			s->freshDeath = was != nullptr && was->freshDeath;
			if (player >= 1 && player <= MAX_PLAYERS && (s_lastLife[player].Any(s_time, s_stainLife) || StainsOf(player, false) != nullptr))
			{
				// and the blood that was on him
				const BodyStains* living = StainsOf(player, false);
				BodyStains* mine = StainsOf(e, true);
				mine->TakeFrom(s_lastLife[player].Any(s_time, s_stainLife) ? s_lastLife[player] : *living);
				mine->key = e;
				mine->seen = s_time;
			}
			if (player <= MAX_PLAYERS && s_players[player].solid == SOLID_NOT)
				for (Hole& h : s_holes)
					if (h.ent == player)
						h.ent = e;
		}
		if (isNew)
			s->still = s_time;
		s->model = model;
		s->body = ent->curstate.body;
		s->top = top;
		s->bottom = bottom;
		s->player = player;
		s->corpse = corpse;
		const int word = player > 0 && !corpse && player <= MAX_PLAYERS ? s_players[player].word : ent->curstate.iuser4;
		if (word != s->word && s_cvLog->value != 0)
			gEngfuncs.Con_Printf("h9_gore client: body %d of player %d is %08x\n", e, player, word);
		s->word = word;
		s->origin = origin;
		s->last = s_time;
	}

	// the holes before anything is folded: the place of the hit may be on what is gone
	if (frame != s_searchFrame)
	{
		s_searchFrame = frame;
		s_searches = 0;
	}
	for (Pending& p : s_pending)
	{
		if (p.ent != e || p.born <= 0)
			continue;
		if (s_time - p.born > 0.3f)
			p.born = 0;
		else if (s_searches < 2)
		{
			s_searches++;
			MakeHole(p, info, b);
			p.born = 0;
		}
	}

	const bool solidLook = ent->curstate.rendermode == kRenderNormal || ent->curstate.renderamt >= 128;
	const V3 eyeTo = Sub(From(ent->origin), s_eye);
	const bool close = Dot(eyeTo, eyeTo) < 1200.0f * 1200.0f;

	if (dead)
	{
		const V3 trunk = info->skel.pelvis >= 0 && info->skel.neck >= 0 ? Mul(Add(Col(b[info->skel.pelvis], 3), Col(b[info->skel.neck], 3)), 0.5f) : Col(b[0], 3);
		int lost = 0;
		for (int p = 0; p < PART_N; p++)
		{
			if (st.level[p] == 0 || !MayCut(st.blood))
				continue;
			const LimbShape* l = ShapeOf(info, p, st.level[p]);
			if (l == nullptr)
				continue;
			lost++;
			FoldBody(info->skel, *l, b);
			Wound w;
			PlaceWound(l->lid[1], b, st.blood, p == PART_HEAD && st.level[p] == HEAD_BURST, (unsigned int)(e * 31 + p), w);
			if (solidLook && close && s_wounds.size() < 80)
				s_wounds.push_back(w);
			for (JetOf& j : s_jets)
				if ((j.ent == e || (corpse && j.ent == player)) && j.part == p && j.until > s_time && j.next <= s_time && MayBleed(st.blood))
				{
					j.next = s_time + 0.066f;
					const float left = (j.until - s_time) / 3.2f;
					s_show.Jet(w.centre, w.out, (0.4f + 0.6f * fabsf(sinf(s_time * 7.0f))) * left, st.blood, (unsigned int)(s_time * 1000.0f) + p);
				}
		}
		// the pool: from the first frame the body is seen dead, under its trunk wherever the floor is, a puddle at once that spreads; it
		// follows the body while that still falls or slides (BodyPool). Bigger for a bigger body, for each part gone and for more wounds
		if (s != nullptr)
		{
			if (Len(Sub(trunk, s->trunk)) > 1.5f)
			{
				if (st.bled && MayBleed(st.blood) && Len(Sub(trunk, s->trunk)) < 40.0f)
					s_show.Drag(corpse ? player : e, trunk, st.blood); // a body that slides or is dragged smears
				s->trunk = trunk;
				s->still = s_time;
			}
			if (st.bled && MayBleed(st.blood))
			{
				GoreHull hull_;
				const float scale = BodyScale(ent, info, player, corpse);
				int wounds = 0;
				for (const Hole& h : s_holes)
					wounds += !h.stain && (h.ent == e || (corpse && h.ent == player));
				s_show.now = s_time;
				s_show.BodyPool(corpse ? player : e, trunk, st.blood, DeathPoolSize(scale, lost, wounds) * PoolShare(model, player, corpse), !s->freshDeath, 96.0f * scale, e);
			}
		}
	}
	else if (told && st.drips && player == 0 && s != nullptr && s->nextDrip < s_time && MayBleed(st.blood) && BleedLeft(e) > 0.0f)
	{
		s->nextDrip = s_time + BadlyHurtGap(BleedLeft(e), gEngfuncs.pfnRandomFloat(0.0f, 1.0f));
		s_show.now = s_time;
		s_show.DripFrom(Col(b[info->skel.pelvis >= 0 ? info->skel.pelvis : 0], 3), st.blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000));
	}

	if (!close || !solidLook)
		return;
	const bool newBlood = NewModelBlood();
	for (Hole& h : s_holes)
	{
		if (h.ent != e || h.model != model || h.body != ent->curstate.body)
			continue;
		h.dead = h.dead || dead;
		if (!dead && !corpse && (h.dead || s_time - h.born > (!h.stain ? HOLE_LIFE : (s_stainLife > 0 ? s_stainLife : 1e9f))))
		{
			h.ent = 0;
			continue;
		}
		if (h.stain && (newBlood || !MayBleed(h.blood) || !s_rules.body))
			continue;
		const V3 tint = h.stain ? BloodColour(h.blood, (s_time - h.born) * 0.6f, false) : HoleColour(h.blood);
		const V3 light = s_host.Light(Col(b[h.mesh.c[0].bone], 3)), c = Vec(tint.x * light.x, tint.y * light.y, tint.z * light.z);
		if (s_holeVerts[0].size() + s_holeVerts[1].size() + s_holeVerts[2].size() > 9000)
			break;
		std::vector<Vertex>& out = s_holeVerts[h.stain ? 2 : (h.slash ? 1 : 0)];
		DrawHole(h.mesh, b, [&](const Corner* q) {
			for (int k = 0; k < 3; k++)
				out.push_back({q[k].at, c, q[k].u, q[k].v});
		});
	}
}

bool H9Gore_Lacks(const cl_entity_t* ent, int player, bool corpse, unsigned char* level, bool* pile)
{
	if (ent == nullptr || Mode() == 0)
		return false;
	State st;
	if (!UnpackState(player > 0 && !corpse && player <= MAX_PLAYERS ? s_players[player].word : ent->curstate.iuser4, st) || !MayCut(st.blood))
		return false;
	memcpy(level, st.level, sizeof(st.level));
	*pile = st.pile;
	return true;
}

void H9Gore_DrawSolid()
{
	if (!s_gotGore || !s_texOk || Mode() == 0)
	{
		s_wounds.clear();
		s_holeVerts[0].clear();
		s_holeVerts[1].clear();
		s_holeVerts[2].clear();
		return;
	}
	NoteView();
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	DrawHeadPieces();
	s_show.EachLump([&](const Lump& l) {
		const V3 to = Sub(l.f.pos, s_eye);
		const float far2 = Dot(to, to);
		if (far2 > LIMB_FAR * LIMB_FAR || far2 < 34.0f * 34.0f || !MayCut(l.blood))
			return;
		Mat at = l.f.rot;
		at.m[0][3] = l.f.pos.x, at.m[1][3] = l.f.pos.y, at.m[2][3] = l.f.pos.z;
		DrawLump(l.seed, at, l.size, l.tex, [&](int tex, const Corner* c, V3 n) {
			const V3 col = Shade(l.light, n);
			for (int i = 0; i < 3; i++)
				s_solidList[tex].push_back({c[i].at, col, c[i].u, c[i].v});
		});
	});
	DrawPiles();
	DrawWounds();
	s_show.poolsElsewhere = s_nrPools;
	DrawBlood(0);
	DrawHoles();
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
	if (s_nrPools)
		DrawLiquid();
}

void H9Gore_DrawTransparent()
{
	if (!s_gotGore || !s_texOk || Mode() == 0)
		return;
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	DrawWounds();
	DrawHoles();
	DrawBlood(1);
	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
}

// A limb: the model with every bone but the limb's folded under its wound, where the flight has it
bool CStudioModelRenderer::StudioDrawLimb(int flags)
{
	m_pCurrentEntity = IEngineStudio.GetCurrentEntity();
	const Limb& l = s_limbs[((const char*)m_pCurrentEntity - (const char*)s_limbs) / sizeof(Limb)];
	if ((flags & STUDIO_RENDER) == 0)
		return true; // no events, no attachments
	Info* info = InfoOf(l.model, l.body);
	const LimbShape* shape = ShapeOf(info, l.part, l.level);
	if (!l.on || shape == nullptr)
		return false;

	IEngineStudio.GetTimes(&m_nFrameCount, &m_clTime, &m_clOldTime);
	IEngineStudio.GetViewInfo(m_vRenderOrigin, m_vUp, m_vRight, m_vNormal);
	IEngineStudio.GetAliasScale(&m_fSoftwareXScale, &m_fSoftwareYScale);
	m_pPlayerInfo = NULL;
	m_pRenderModel = l.model;
	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	if (m_pStudioHeader == NULL || m_pStudioHeader->numbodyparts == 0)
		return false;
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);

	Mat at = l.f.rot;
	for (int i = 0; i < 3; i++)
		at.m[i][3] = m_pCurrentEntity->origin[i];
	memcpy(*m_protationmatrix, &at, sizeof(at));
	Mat* bones = reinterpret_cast<Mat*>(&(*m_pbonetransform)[0]);
	PoseLimb(info->skel, *shape, l.seed0, at, bones);
	memcpy(&(*m_plighttransform)[0], bones, sizeof(Mat) * info->skel.numbones);
	StudioSaveBones();

	(*m_pModelsDrawn)++;
	(*m_pStudioModelCount)++; // render data cache cookie

	alight_t lighting;
	Vector dir;
	lighting.plightvec = dir;
	IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);
	IEngineStudio.StudioEntityLight(&lighting);
	IEngineStudio.StudioSetupLighting(&lighting);
	m_nTopColor = l.top;
	m_nBottomColor = l.bottom;
	IEngineStudio.StudioSetRemapColors(m_nTopColor, m_nBottomColor);
	StudioRenderModel();

	Wound w;
	PlaceWound(shape->lid[0], bones, l.blood, false, l.seed0, w);
	if (s_wounds.size() < 80)
		s_wounds.push_back(w);
	return true;
}

// The bloody steps this entity's feet have left: the weather's prints give way to blood's (h9_weather_ground.inl). 0 with the gore off.
int H9Gore_BloodySteps(int ent)
{
	return Mode() == 0 || s_cvFootprints == nullptr || s_cvFootprints->value == 0 ? 0 : s_show.StepsOf(ent);
}

// A gib HeadGibs threw: one of Half-Life's two gib models, drawn smaller (its scale)
bool H9Gore_GibScale(const cl_entity_t* ent, float* scale)
{
	if (ent == nullptr || ent->model == nullptr || ent->curstate.scale <= 0.0f || ent->curstate.scale >= 1.0f)
		return false;
	const char* name = ent->model->name;
	if (strcmp(name, "models/hgibs.mdl") != 0 && strcmp(name, "models/agibs.mdl") != 0)
		return false;
	*scale = ent->curstate.scale;
	return true;
}
