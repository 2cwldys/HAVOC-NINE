/***
 *
 *	H9 gore on the client: what the server's H9Gore messages and the bodies' states look like.
 *
 *	  a message   happens once: a spray, a limb in the air, a burst head, a wound (dlls/h9_gore_wire.h)
 *	  a state     is what a body lacks (h9_gore_parts.h, UnpackState), in its entity state: whoever sees the body sees the same
 *
 *	A limb is the victim's own model drawn once more with everything but the limb folded away (h9_gore_mesh.h); the body is his model as it
 *	is drawn anyway, the limb folded away. Both renderers draw it as they draw any model. The flight is worked out here from the message's
 *	seed in steps of a fixed length (h9_gore_fly.h), so it ends in the same place for everybody. Blood is h9_gore_blood.h's.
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

#include "h9_gore.h"
#include "h9_ragdoll.h"
#include "h9_gore_blood.h"
#include "../dlls/h9_gore_wire.h"

#include <memory>
#include <stdio.h>
#include <string.h>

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

const int MAX_LIMBS = 24, MAX_SHELLS = 21, MAX_HOLES = 64, HOLES_EACH = 4, LIMBS_DRAWN = 10;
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
		gEngfuncs.pEventAPI->EV_PlayerTrace(from, to, PM_STUDIO_IGNORE, -1, &tr);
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
} s_host;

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
std::vector<Vertex> s_holeVerts[2];

float s_time, s_lastTime;
bool s_gotGore; // this server has sent something: until then nothing is stepped or drawn

V3 s_eye, s_right, s_up, s_fwd;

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
	static const char* const liquid[BT_N] = {"splat1", "splat2", "splat3", "splat4", "spray1", "spray2", "stream1", "stream2", "stream3", "pool1", "pool2", "drop", "mist", "hole", "slash"};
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
		d.model = IEngineStudio.SetupPlayerModel(player - 1);
		const player_info_t* info = IEngineStudio.PlayerInfo(player - 1);
		d.top = info != nullptr ? info->topcolor : 0;
		d.bottom = info != nullptr ? info->bottomcolor : 0;
		d.body = s_players[player].body;
		return d.model != nullptr;
	}
	d.model = ent->model;
	d.body = ent->curstate.body;
	d.skin = ent->curstate.skin;
	d.top = ent->curstate.colormap & 0xff;
	d.bottom = ent->curstate.colormap >> 8 & 0xff;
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
	if (what == GOREMSG_HIT)
	{
		if (bleeds)
			s_show.Through(at, dir, force, blood, seed, false);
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
			s_show.Through(from, dir, burst ? 180.0f : 90.0f, blood, mine, true);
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
			s_show.Through(at, dir, force, blood, seed, (off & GOREMSG_PIECES) != 0);
		if (cuts && (off & GOREMSG_PIECES) != 0)
		{
			s_show.Pieces(at, dir, force, blood, seed, 8, info != nullptr && info->ok && info->skel.height > 100 ? 1.6f : 1.0f);
			s_host.Sound(blood == BLOOD_OIL ? SND_CLANG : SND_SPLAT, at, 0.9f, 95 + seed % 12);
		}
	}
	if ((off & GOREMSG_PILE) != 0 && cuts)
	{
		if (bleeds)
			s_show.Through(at, Vec(0, 0, 1), 200.0f, blood, seed + 91, true);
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

void MakeHole(const Pending& p, Info* info, const Mat* bones)
{
	HoleMesh mesh;
	if (!FindHole(info->data, info->skel, info->body, bones, p.at, p.dir, p.size, p.seed, mesh))
		return;
	int have = 0;
	Hole* use = nullptr;
	for (Hole& h : s_holes)
		if (h.ent == p.ent && h.model == info->model)
		{
			have++;
			if (use == nullptr || h.born < use->born)
				use = &h;
		}
	if (have < HOLES_EACH)
		use = &s_holes[s_nextHole++ % MAX_HOLES];
	use->ent = p.ent;
	use->model = info->model;
	use->body = info->body;
	use->born = s_time;
	use->blood = p.blood;
	use->slash = p.slash;
	use->dead = false;
	use->mesh = mesh;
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
	if (s_holeVerts[0].empty() && s_holeVerts[1].empty())
		return;
	gEngfuncs.pTriAPI->RenderMode(kRenderTransAlpha);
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

// ---- from the rest of the client ---------------------------------------------------------------------------------------------------------

void H9Gore_Init()
{
	s_cvGore = CVAR_CREATE("cl_h9_gore", "2", FCVAR_ARCHIVE); // 0 none, 1 blood only, 2 limbs too
	s_cvLog = CVAR_CREATE("cl_h9_gore_log", "0", 0);
	s_cvDm = CVAR_CREATE("cl_h9_gore_dm", "50", FCVAR_ARCHIVE);
	s_cvHeadGibs = CVAR_CREATE("cl_h9_gore_headgibs", "8", FCVAR_ARCHIVE);
	s_cvGibScale = CVAR_CREATE("cl_h9_gore_gibscale", "0.5", FCVAR_ARCHIVE); // the size of a burst head's gibs (1: Half-Life's own)
	s_cvInfo = CVAR_CREATE("_h9gore", Mode() > 0 ? "1" : "0", FCVAR_USERINFO);
	gEngfuncs.pfnHookUserMsg("H9Gore", MsgFunc_H9Gore);
	s_show.host = &s_host;
	s_show.Clear();
}

void H9Gore_VidInit()
{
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
	s_time = s_lastTime = 0;
	s_gotGore = false;
	LoadPictures();
}

void H9Gore_NotePlayer(int player, int word, int solid)
{
	if (player < 1 || player > MAX_PLAYERS)
		return;
	PlayerKnown& k = s_players[player];
	if (k.solid == SOLID_NOT && solid != SOLID_NOT) // back among the living: his skin is whole
		for (Hole& h : s_holes)
			if (h.ent == player)
				h.ent = 0;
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
	s_show.Step(step);
	NoteView();

	// the badly hurt drip, the local player too
	const cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	for (int i = 1; i <= gEngfuncs.GetMaxClients() && i <= MAX_PLAYERS; i++)
	{
		PlayerKnown& k = s_players[i];
		State st;
		if (k.word == 0 || !UnpackState(k.word, st) || !st.drips || k.nextDrip > s_time || !MayBleed(st.blood))
			continue;
		k.nextDrip = s_time + gEngfuncs.pfnRandomFloat(0.35f, 1.1f);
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

void H9Gore_Pose(cl_entity_t* ent, model_t* model, void* header, float bones[][3][4], int player, bool corpse, int top, int bottom)
{
	if (player > 0 && !corpse && player <= MAX_PLAYERS)
		s_players[player].body = ent->curstate.body;
	if (!s_gotGore && ent->curstate.iuser4 == 0)
		return;
	if (Mode() == 0 || ent->index <= 0 || H9Gore_IsLimb(ent))
		return;
	const int e = player > 0 && !corpse ? player : ent->index;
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
			s_show.PoolUnder(key, middle, st.blood, 48.0f * (tall > 1.8f ? 1.8f : tall), false);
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
		// the pool, once the trunk lies still
		if (s != nullptr)
		{
			if (Len(Sub(trunk, s->trunk)) > 1.5f)
			{
				s->trunk = trunk;
				s->still = s_time;
			}
			if (st.bled && s_time - s->still > 0.25f && MayBleed(st.blood))
			{
				V3 at, n;
				GoreHull hull_;
				const float tall = info->skel.height > 40 && info->skel.height < 400 ? info->skel.height / 72.0f : 1.0f;
				if (s_show.HasPool(corpse ? player : e, trunk) || (s_host.Trace(trunk, Add(trunk, Vec(0, 0, -20.0f * tall)), at, n) && n.z > 0.7f))
				{
					s_show.now = s_time;
					s_show.PoolUnder(corpse ? player : e, trunk, st.blood, (15.0f + 6.0f * lost) * (tall > 1.8f ? 1.8f : tall), !s->freshDeath);
				}
			}
		}
	}
	else if (told && st.drips && player == 0 && s != nullptr && s->nextDrip < s_time && MayBleed(st.blood))
	{
		s->nextDrip = s_time + gEngfuncs.pfnRandomFloat(0.35f, 1.1f);
		s_show.now = s_time;
		s_show.DripFrom(Col(b[info->skel.pelvis >= 0 ? info->skel.pelvis : 0], 3), st.blood, (unsigned int)gEngfuncs.pfnRandomLong(1, 60000));
	}

	if (!close || !solidLook)
		return;
	for (Hole& h : s_holes)
	{
		if (h.ent != e || h.model != model || h.body != ent->curstate.body)
			continue;
		h.dead = h.dead || dead;
		if (!dead && !corpse && (h.dead || s_time - h.born > HOLE_LIFE))
		{
			h.ent = 0;
			continue;
		}
		const V3 tint = HoleColour(h.blood);
		const V3 light = s_host.Light(Col(b[h.mesh.c[0].bone], 3)), c = Vec(tint.x * light.x, tint.y * light.y, tint.z * light.z);
		if (s_holeVerts[0].size() + s_holeVerts[1].size() > 6000)
			break;
		std::vector<Vertex>& out = s_holeVerts[h.slash ? 1 : 0];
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
	DrawBlood(0);
	DrawHoles();
	gEngfuncs.pTriAPI->CullFace(TRI_FRONT);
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
