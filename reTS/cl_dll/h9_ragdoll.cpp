/***
 *
 *	H9 ragdolls on the client: a dead player's, bot's or creature's body falls, slumps and comes to rest as a body does
 *	(h9_ragdoll_solve.h).
 *
 *	  the switch   cl_h9_ragdoll, and the server's word: the physics key h9rd (the server's h9_ragdoll), read once a frame. A server
 *	               that says 0 starts no ragdoll and moves none: what falls stops where it is. A server that says nothing (TS's own)
 *	               allows them.
 *	  a player     drawn in a death sequence (its name has "die" or "death" in it) starts one, from the pose he was last drawn in alive
 *	               (a dive, a flip or a wall jump stays what it was), moved on with his entity, its points moving as they moved in his
 *	               last two frames drawn alive, and pushed by the killing blow (the H9Gore message's death, which a game with
 *	               cl_h9_gore on gets).
 *	  the animation  while the entity's death sequence plays (to its last frame, by its frames, fps and frame rate against animtime),
 *	               it leads the ragdoll (h9rag::Lead): the body plays it, kept out of walls and floors and nudged by hits. When it is
 *	               over the ragdoll has the body, from the pose and the speeds the animation left (h9rag::Release). A death sequence
 *	               that starts again (TS's bullet dance: a new normal_die while he dies, or a body's) leads again until it is over,
 *	               by its motion alone (h9rag::Dance): the body stays limp and dances where it lies, and never springs back into the
 *	               animation's pose. A body first seen after its death sequence was over is a ragdoll from the start. A creature: the
 *	               same, with its sequence.
 *	  his body     TS keeps the dying player for some seconds (the death camera), then makes his body (deadcorpse) and hides him. The
 *	               ragdoll is the player's until then, and goes to the body that is drawn as him near it: it never jumps back to the
 *	               death pose. A body that was not seen dying starts one when it is first drawn, if the death was less than FRESH ago.
 *	  a creature   (msscript's monsters and NPCs, anything drawn by StudioDrawModel) starts one when it is drawn in a death sequence
 *	               (or one that lies dead: "dead" in its name), or within CREATURE_WAITS of a killing blow the H9Gore message tells of,
 *	               and only on a skeleton of human shape (h9gore::BuildSkel finds its pelvis, neck, arms and legs) whose model is not
 *	               on the ragdolls' blacklist (the game folder's ragdoll_blacklist.txt, h9gore::NoRagdoll); the others keep their
 *	               animation. Its ragdoll stays while its entity does, in the packets or out of them, and ends when the creature
 *	               plays another sequence that is no death's (one that feigned death gets up again: the Revenant).
 *	  tells        a body that has come to rest is told to the server once (the command h9rp, when the server's physics key h9rp
 *	               says it takes it): its points against its entity's origin. The server then takes this player's shots, blades and
 *	               blows on that body where his game has it lie (dlls/h9_gore.cpp, SeenBy). Again after it was pushed and came to rest.
 *	  the steps    in HUD_CreateEntities, of the newest cl_h9_ragdoll_max that still fall within FAR_AWAY of the view; at most
 *	               h9rag::MOST_STEPS of each in a frame, time beyond them dropped. The others wait where they are. A body is drawn
 *	               between its last two steps, and every draw of a frame (a shadow's, a mirror's) draws the same pose.
 *	  the world    the traces go through the map and the doors, lifts and other brush entities near the body, nothing else (no players,
 *	               no creatures, no bodies), by the engine's PM_TraceLineEx on the client's player move (pm_shared.cpp's pmove), which
 *	               gives its hull back itself: nothing here writes into pmove. They are made in HUD_CreateEntities alone, never while a
 *	               model is drawn: a body that starts while it is drawn is put out of the walls at its first step.
 *	  the server   its body stays where it is: the ragdoll's trunk is drawn towards the entity it is drawn on (h9rag::LEASH), so a body
 *	               is searched, looted and named where it is seen, and one killed in the air comes down where the server's lands.
 *	  gore         a part cut off moves no more (its flying limb is h9_gore.cpp's, from where the ragdoll has the joint), a pile stops
 *	               the ragdoll where it lies (h9_gore.cpp heaps it there), and a hit on a body is put on the ragdoll where the shot's
 *	               line passes it (H9Ragdoll_Blow): there it pushes, bleeds and holes; a line that passes the ragdoll does none of it.
 *	  the view     the box the engine checks against the view holds both the model's own box and the ragdoll's, so a body is never
 *	               left out where it would be drawn without its ragdoll (H9Ragdoll_ViewBox). Nothing here moves the camera, the view,
 *	               the view model or the prediction: the only things it writes are its own, and a model's bones while it is drawn.
 *	  never lost   a ragdoll ends when its entity jumps (a body entity used again for another body) or when it lies far from its
 *	               entity: the body is then drawn where its entity is, as without a ragdoll.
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
#include "event_api.h"
#include "pm_defs.h"
#include "pmtrace.h"
#include "r_studioint.h"

#include "h9_gore.h"
#include "h9_ragdoll.h"
#include "h9_ragdoll_solve.h"
#include "../dlls/h9_gore_wire.h"

#include <memory>
#include <string.h>
#include <vector>

extern engine_studio_api_t IEngineStudio;
extern playermove_t* pmove; // pm_shared.cpp: the client's player move, the engine's (HUD_PlayerMoveInit)

using namespace h9rag;

static_assert(sizeof(Mat) == sizeof(float[3][4]), "a bone's matrix is the engine's");

namespace
{
cvar_t* s_cvOn;  // cl_h9_ragdoll: 0 off, 1 on
cvar_t* s_cvMax; // cl_h9_ragdoll_max: how many fall at once

const int MAX_DOLLS = 32;
const float FAR_AWAY = 1500.0f;
const float FRESH = 20.0f;          // a body not seen dying starts a ragdoll at most this long after the death
const float HAND_OVER = 15.0f;      // a dying player's ragdoll goes to his body if it appears within this long
const float BLOW_WAITS = 0.6f;      // a killing blow pushes a ragdoll that started this long before it at most
const float CREATURE_WAITS = 1.0f;  // a creature drawn this long after its killing blow at most starts one
const float GONE = 30.0f;           // a creature's entity not in the packets for this long is gone
const float MOST_TRAIL = 350.0f;    // the most speed a point starts with
const float HIT_SLACK = 4.0f;       // a shot's line counts as on the body this far past a bone's thickness (times the body's size)
const float DRAWN_PAD = 10.0f;      // the model's skin round the points: the box against the view is this much larger (times the size)
const float JUMP = 96.0f;           // a body's or a creature's entity that moves this far between two frames is another body now

V3 From(const float* p) { return Vec(p[0], p[1], p[2]); }

bool On() { return s_cvOn != nullptr && s_cvOn->value != 0; }

// the server's word, read once a frame: "0" no ragdolls; anything else, or nothing, allows them. And whether it takes h9rp
bool s_allowed = true, s_tells = false;
float s_toldAt;
void ReadAllowed()
{
	const char* v = gEngfuncs.PhysInfo_ValueForKey("h9rd");
	s_allowed = v == nullptr || v[0] != '0';
	const char* t = gEngfuncs.PhysInfo_ValueForKey("h9rp");
	s_tells = t != nullptr && t[0] == '1';
}

// ---- the world -----------------------------------------------------------------------------------------------------------------------------

// what is near the body being worked out: a brush entity whose box is not in it is left out of its traces
V3 s_nearLo, s_nearHi;

int FarFromBody(physent_t* pe)
{
	if (pe->info == 0)
		return 0; // the map
	if (pe->model == nullptr || pe->model->type != mod_brush)
		return 1; // a player, a creature, a body, a box: the body falls through them
	V3 lo, hi;
	if (pe->angles[0] != 0 || pe->angles[1] != 0 || pe->angles[2] != 0)
	{
		const float r = pe->model->radius > 0 ? pe->model->radius : Len(Sub(From(pe->model->maxs), From(pe->model->mins)));
		lo = Sub(From(pe->origin), Vec(r, r, r));
		hi = Add(From(pe->origin), Vec(r, r, r));
	}
	else
	{
		lo = Add(From(pe->origin), From(pe->model->mins));
		hi = Add(From(pe->origin), From(pe->model->maxs));
	}
	return lo.x > s_nearHi.x || lo.y > s_nearHi.y || lo.z > s_nearHi.z || hi.x < s_nearLo.x || hi.y < s_nearLo.y || hi.z < s_nearLo.z ? 1 : 0;
}

// The traces of one body, while this is: what is near it. Only from H9Ragdoll_Step (HUD_CreateEntities), never while a model is drawn
struct Traces
{
	Traces(V3 lo, V3 hi)
	{
		s_nearLo = lo;
		s_nearHi = hi;
	}
};

// A trace with a point's hull (2) through the physents the engine's player move has (pm_shared.cpp's pmove). The engine's own
// PM_TraceLineEx takes the hull for the trace and gives the one it had back; this code writes nothing into pmove, so the prediction,
// the view and the view model never see a trace of a body
bool Trace(V3 a, V3 b, V3& at, V3& n)
{
	if (pmove == nullptr || pmove->PM_TraceLineEx == nullptr)
		return false;
	float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
	const pmtrace_t* got = pmove->PM_TraceLineEx(from, to, PM_TRACELINE_PHYSENTSONLY, 2, FarFromBody);
	if (got == nullptr)
		return false;
	const pmtrace_t tr = *got;
	if (tr.fraction >= 1.0f || 0 != tr.allsolid || 0 != tr.startsolid)
		return false;
	at = From(tr.endpos);
	n = From(tr.plane.normal);
	return true;
}

// no trace: a body made while a model is drawn is put out of the walls at its first step (Doll::pushOut)
bool NoTrace(V3, V3, V3&, V3&) { return false; }

// the box round a body's points, grown by grow
void BoxOf(const Body& b, const V3* p, float grow, V3& lo, V3& hi)
{
	lo = Vec(1e9f, 1e9f, 1e9f);
	hi = Vec(-1e9f, -1e9f, -1e9f);
	for (int i = 0; i < P_N; i++)
	{
		if (!b.on[i])
			continue;
		lo = Vec(fminf(lo.x, p[i].x), fminf(lo.y, p[i].y), fminf(lo.z, p[i].z));
		hi = Vec(fmaxf(hi.x, p[i].x), fmaxf(hi.y, p[i].y), fmaxf(hi.z, p[i].z));
	}
	if (lo.x > hi.x)
		lo = hi = p[P_PELVIS];
	lo = Sub(lo, Vec(grow, grow, grow));
	hi = Add(hi, Vec(grow, grow, grow));
}

// ---- models --------------------------------------------------------------------------------------------------------------------------

struct Rigged
{
	model_t* model;
	const void* header;
	int length;
	Rig rig;
};
std::vector<std::unique_ptr<Rigged>> s_rigs;

const Rigged* RigOf(model_t* model, const studiohdr_t* hdr)
{
	if (model == nullptr || hdr == nullptr)
		return nullptr;
	for (auto& r : s_rigs)
		if (r->model == model)
		{
			if (r->header == hdr && r->length == hdr->length)
				return r->rig.ok ? r.get() : nullptr;
			r = std::move(s_rigs.back()); // the engine loaded it again elsewhere
			s_rigs.pop_back();
			break;
		}
	if (s_rigs.size() >= 128)
		return nullptr;
	std::unique_ptr<Rigged> n(new Rigged);
	n->model = model;
	n->header = hdr;
	n->length = hdr->length;
	std::unique_ptr<h9gore::Skel> skel(new h9gore::Skel);
	if (!h9gore::BuildSkel((const unsigned char*)hdr, hdr->length, *skel) || !BuildRig(*skel, n->rig))
		n->rig.ok = false;
	s_rigs.push_back(std::move(n));
	return s_rigs.back()->rig.ok ? s_rigs.back().get() : nullptr;
}

// a death sequence: TS's die_spin and normal_die1..3, Half-Life's die_simple, die_backwards and the like; and one that lies dead (a
// creature's deadground, dead_on_stomach)
bool Dying(const studiohdr_t* hdr, int seq)
{
	if (hdr == nullptr || seq < 0 || seq >= hdr->numseq)
		return false;
	const mstudioseqdesc_t* d = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	char name[33];
	int n = 0;
	for (; n < 32 && d->label[n] != 0; n++)
		name[n] = (char)(d->label[n] >= 'A' && d->label[n] <= 'Z' ? d->label[n] + 32 : d->label[n]);
	name[n] = 0;
	return strncmp(name, "die", 3) == 0 || strstr(name, "_die") != nullptr || strstr(name, "death") != nullptr || strncmp(name, "dead", 4) == 0 ||
		   strstr(name, "_dead") != nullptr;
}

// Whether the entity's sequence is a death animation that is still playing: a death sequence (or, for a creature, the one it had when
// its ragdoll began), not looping, whose frame now (its frame at animtime, on at the frame rate and the sequence's fps) has not reached
// its last
bool Playing(const studiohdr_t* hdr, const cl_entity_t* ent, int startSeq, bool creature, float now)
{
	const int seq = ent->curstate.sequence;
	if (hdr == nullptr || seq < 0 || seq >= hdr->numseq)
		return false;
	const mstudioseqdesc_t* d = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	if ((d->flags & STUDIO_LOOPING) != 0 || d->numframes <= 1 || ent->curstate.framerate <= 0.0f)
		return false;
	if (!Dying(hdr, seq) && !(creature && seq == startSeq))
		return false;
	const float since = now > ent->curstate.animtime ? now - ent->curstate.animtime : 0.0f;
	const float frame = ent->curstate.frame * (d->numframes - 1) / 256.0f + since * ent->curstate.framerate * d->fps;
	return frame < d->numframes - 1.0f;
}

// The frame of the entity's sequence now, as Playing works it out; -1 when it has none
float FrameNow(const studiohdr_t* hdr, const cl_entity_t* ent, float now)
{
	const int seq = ent->curstate.sequence;
	if (hdr == nullptr || seq < 0 || seq >= hdr->numseq)
		return -1.0f;
	const mstudioseqdesc_t* d = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	const float since = now > ent->curstate.animtime ? now - ent->curstate.animtime : 0.0f;
	return ent->curstate.frame * (d->numframes - 1) / 256.0f + since * ent->curstate.framerate * d->fps;
}

// the player a dead player's body (kRenderFxDeadPlayer) is drawn as: as StudioDrawModel works it out
int DeadPlayerOf(const cl_entity_t* e)
{
	int i = e->curstate.rendercolor.r;
	if (i <= 0 || i > gEngfuncs.GetMaxClients())
		i = e->curstate.renderamt;
	return i > 0 && i <= gEngfuncs.GetMaxClients() ? i : 0;
}

// ---- what is known before a body starts ----------------------------------------------------------------------------------------------

// a living player as he was last drawn: his bones and his entity's origin, and his points in the two frames before
struct Trail
{
	int frame;
	float time, before;
	const void* header;
	int numbones;
	V3 origin;
	V3 now[P_N], was[P_N];
	Mat bones[MAXSTUDIOBONES];
};
Trail s_trails[MAX_PLAYERS + 1];

void NoteTrail(int player, const Rigged* rig, const cl_entity_t* ent, const Mat* bones, int numbones, int frame, float now)
{
	Trail& t = s_trails[player];
	if (t.frame == frame && t.header == rig->header && t.time > 0)
		return;
	if (t.header != rig->header)
	{
		t.before = 0;
		t.header = rig->header;
	}
	else
	{
		memcpy(t.was, t.now, sizeof(t.was));
		t.before = t.time;
	}
	Points(rig->rig, bones, t.now);
	t.numbones = numbones;
	memcpy(t.bones, bones, sizeof(Mat) * numbones);
	t.origin = From(ent->origin);
	t.time = now;
	t.frame = frame;
}

// the pose he was last drawn in alive, where his entity is now, and how fast its points moved; false when that is not of a moment ago
bool FromTrail(int player, const void* header, int numbones, V3 origin, float now, Mat* bones, V3* vel)
{
	const Trail& t = s_trails[player];
	const float dt = t.time - t.before;
	if (t.header != header || t.numbones != numbones || t.time <= 0 || now - t.time > 0.25f)
		return false;
	const V3 move = Sub(origin, t.origin);
	for (int i = 0; i < numbones; i++)
	{
		bones[i] = t.bones[i];
		bones[i].m[0][3] += move.x, bones[i].m[1][3] += move.y, bones[i].m[2][3] += move.z;
	}
	for (int i = 0; i < P_N; i++)
	{
		vel[i] = t.before > 0 && dt > 0.001f && dt < 0.25f ? Mul(Sub(t.now[i], t.was[i]), 1.0f / dt) : Vec(0, 0, 0);
		const float speed = Len(vel[i]);
		if (speed > MOST_TRAIL)
			vel[i] = Mul(vel[i], MOST_TRAIL / speed);
	}
	return true;
}

// a killing blow that came before its ragdoll started
struct Blow
{
	int ent, what, flags;
	V3 at, dir;
	float force, time;
};
Blow s_blows[16];

Blow* BlowFor(int ent, float now, float within)
{
	for (Blow& b : s_blows)
		if (b.time > 0 && b.ent == ent && now >= b.time && now - b.time < within)
			return &b;
	return nullptr;
}

// ---- the ragdolls ----------------------------------------------------------------------------------------------------------------------

enum Kind
{
	K_DYING = 0, // a player while he dies, on his own entity
	K_BODY,      // his body (deadcorpse)
	K_CREATURE
};

struct Doll
{
	bool used;
	bool off;     // ended (the model changed): kept so that it does not start again
	bool pile;    // gore left a pile of it: it moves no more, and is drawn as it lies for the pile's place
	bool pushOut; // made while it was drawn: its points are put out of the walls at its first step
	bool told;    // its rest told to the server (h9rp)
	int lastSeq;  // the entity's sequence and frame when it was last led: a frame that goes back is a new animation over it
	float lastFrame;
	int kind;
	int ent;      // the entity it is drawn on
	int player;   // whose (a player's and his body's); 0 a creature's
	model_t* model;
	const void* header;
	float born, seen, inPacket, stepped;
	int startSeq; // the entity's sequence when it began (a creature's death sequence need not be named so)
	V3 origin;    // where its entity was at the last step
	Rig rig;
	Body body;
};
Doll s_dolls[MAX_DOLLS];
bool s_any;
float s_last;

// How far from its entity a ragdoll may lie at most: the leash and the body's size round it. Farther, it is lost (its entity moved on
// while it lay still, or it went through the world) and ends, and the body is drawn where its entity is
float Stray(const Doll& d) { return LEASH + LEASH_DOWN + 1.5f * d.rig.height; }

bool Strayed(const Doll& d, const cl_entity_t* e) { return Len(Sub(Middle(d.body), From(e->origin))) > Stray(d); }

Doll* Find(int ent, int kind)
{
	for (Doll& d : s_dolls)
		if (d.used && d.ent == ent && d.kind == kind)
			return &d;
	return nullptr;
}

// a dying player's ragdoll that his body takes over
Doll* HandedOver(int player, V3 at, float now)
{
	Doll* his = Find(player, K_DYING);
	if (his == nullptr || now - his->born > HAND_OVER)
		return nullptr;
	const V3 d = Sub(his->origin, at);
	return d.x * d.x + d.y * d.y < 96.0f * 96.0f ? his : nullptr;
}

// the ragdoll drawn on an entity: player 0 a creature's; else his own (corpse false) or his body's
Doll* DrawnOn(const cl_entity_t* ent, int player, bool corpse)
{
	if (!s_any || ent == nullptr || ent->index <= 0)
		return nullptr;
	Doll* d = nullptr;
	if (player == 0)
		d = ent->index > gEngfuncs.GetMaxClients() ? Find(ent->index, K_CREATURE) : nullptr;
	else if (player > MAX_PLAYERS)
		return nullptr;
	else if (corpse && ent->curstate.rendercolor.b == 0)
	{
		d = Find(ent->index, K_BODY);
		if (d != nullptr && (d->player != player || Len(Sub(From(ent->origin), d->origin)) > JUMP)) // another body in that entity
			d = nullptr;
		if (d == nullptr)
			d = HandedOver(player, From(ent->origin), gEngfuncs.GetClientTime());
	}
	else if (!corpse && ent->index == player)
		d = Find(player, K_DYING);
	return d != nullptr && !d->off && !Strayed(*d, ent) ? d : nullptr;
}

// the points as the body is drawn now
void DrawnPoints(const Body& b, V3* p)
{
	const float t = DrawnShare(b);
	for (int i = 0; i < P_N; i++)
		p[i] = Add(b.prev[i], Mul(Sub(b.pos[i], b.prev[i]), t));
}

void Strike(Doll& d, const Blow& b)
{
	const float scale = Clamp(d.rig.height / 72.0f, 0.5f, 2.5f);
	const bool death = b.what == h9gore::GOREMSG_DEATH;
	const float most = death ? DEATH_MOST : HIT_MOST;
	if ((b.flags & h9gore::GOREMSG_BLAST) != 0)
	{
		const float speed = Clamp(60.0f + b.force * 1.4f, 0.0f, most);
		PushAll(d.body, Add(Mul(b.dir, speed * 0.7f), Vec(0, 0, speed * 0.5f)));
	}
	else
		Push(d.body, b.at, Mul(b.dir, Clamp((death ? 80.0f : 50.0f) + b.force * 1.5f, 0.0f, most)), 20.0f * scale);
	if (!d.pile)
		Wake(d.body);
}

// A body at rest, told to the server: where its points lie against its entity's origin, in whole units, as one argument
void Tell(const Doll& d, const cl_entity_t* e)
{
	char cmd[512];
	int n = snprintf(cmd, sizeof(cmd), "h9rp \"%d %.1f %.1f %.1f", d.ent, e->origin[0], e->origin[1], e->origin[2]);
	for (int i = 0; i < P_N && n > 0 && n < (int)sizeof(cmd) - 40; i++)
	{
		const V3 p = Sub(d.body.pos[i], From(e->origin));
		n += snprintf(cmd + n, sizeof(cmd) - n, " %d %d %d", (int)floorf(p.x + 0.5f), (int)floorf(p.y + 0.5f), (int)floorf(p.z + 0.5f));
	}
	if (n <= 0 || n >= (int)sizeof(cmd) - 2)
		return;
	cmd[n++] = '"';
	cmd[n] = 0;
	gEngfuncs.pfnServerCmd(cmd);
}

Doll* Start(cl_entity_t* ent, int kind, int player, const Rigged* rig, model_t* model, const studiohdr_t* hdr, const Mat* drawn, float now)
{
	Doll* d = &s_dolls[0];
	for (Doll& o : s_dolls)
	{
		if (!o.used)
		{
			d = &o;
			break;
		}
		if (o.seen < d->seen)
			d = &o;
	}
	memset(d, 0, sizeof(*d));
	d->used = true;
	d->kind = kind;
	d->ent = ent->index;
	d->player = player;
	d->model = model;
	d->header = hdr;
	d->born = d->seen = d->inPacket = now;
	d->origin = From(ent->origin);
	d->rig = rig->rig;
	d->startSeq = ent->curstate.sequence;
	d->stepped = now;
	static Mat alive[MAXSTUDIOBONES];
	V3 vel[P_N];
	const bool trail = kind == K_DYING && FromTrail(player, hdr, hdr->numbones, d->origin, now, alive, vel);
	// while the death animation plays it starts from the animation's pose (it leads from there), else from the last pose alive
	const bool playing = Playing(hdr, ent, d->startSeq, kind == K_CREATURE, now);
	Seed(d->body, d->rig, trail && !playing ? alive : drawn, hdr->numbones, trail ? vel : nullptr, d->origin, NoTrace);
	d->body.dance = !playing; // a body first seen lying: an animation that plays on it later is a dance
	d->pushOut = true;
	Blow* b = BlowFor(kind == K_DYING ? player : ent->index, now, kind == K_CREATURE ? CREATURE_WAITS : BLOW_WAITS);
	if (b != nullptr && b->what == h9gore::GOREMSG_DEATH)
	{
		Strike(*d, *b);
		b->time = 0;
	}
	s_any = true;
	return d;
}
} // namespace

// ---- from the rest of the client ---------------------------------------------------------------------------------------------------------

void H9Ragdoll_Init()
{
#ifndef __EMSCRIPTEN__
	s_cvOn = CVAR_CREATE("cl_h9_ragdoll", "1", FCVAR_ARCHIVE);
#else
	s_cvOn = CVAR_CREATE("cl_h9_ragdoll", "0", FCVAR_ARCHIVE); // the browser's game: off unless asked for
#endif
	s_cvMax = CVAR_CREATE("cl_h9_ragdoll_max", "8", FCVAR_ARCHIVE);
}

void H9Ragdoll_VidInit()
{
	// the ragdolls' blacklist, as the server reads it at its map start
	int length = 0;
	char* text = (char*)gEngfuncs.COM_LoadFile((char*)"ragdoll_blacklist.txt", 5, &length);
	h9gore::SetBlacklist(text, text != nullptr ? length : 0);
	if (text != nullptr)
		gEngfuncs.COM_FreeFile(text);
	s_rigs.clear();
	memset(s_dolls, 0, sizeof(s_dolls));
	memset(s_trails, 0, sizeof(s_trails));
	memset(s_blows, 0, sizeof(s_blows));
	s_any = false;
	s_last = 0;
	s_allowed = true;
}

void H9Ragdoll_Step()
{
	const float now = gEngfuncs.GetClientTime();
	float dt = now - s_last;
	s_last = now;
	dt = dt < 0.0f ? 0.0f : (dt > 0.25f ? 0.25f : dt);
	ReadAllowed();
	if (!On())
	{
		if (s_any) // switched off: what was falling is forgotten
		{
			memset(s_dolls, 0, sizeof(s_dolls));
			s_any = false;
		}
		return;
	}
	if (!s_any)
		return;
	float o[3], f[3], r[3], u[3];
	IEngineStudio.GetViewInfo(o, u, r, f);
	const V3 eye = From(o);
	int most = s_cvMax != nullptr ? (int)s_cvMax->value : 8;
	most = most < 0 ? 0 : (most > MAX_DOLLS ? MAX_DOLLS : most);
	const cl_entity_t* local = gEngfuncs.GetLocalPlayer();

	Doll* falling[MAX_DOLLS];
	int n = 0;
	bool any = false;
	for (Doll& d : s_dolls)
	{
		if (!d.used)
			continue;
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(d.ent);
		bool gone = e == nullptr;
		if (!gone && local != nullptr && e->curstate.messagenum == local->curstate.messagenum)
			d.inPacket = now;
		if (!gone && d.kind == K_BODY) // the body is gone, or its entity is somebody else's now, or another body of his elsewhere
			gone = e->curstate.renderfx != kRenderFxDeadPlayer || DeadPlayerOf(e) != d.player || Len(Sub(From(e->origin), d.origin)) > JUMP;
		else if (!gone && d.kind == K_DYING) // the player is back among the living, or has not been seen for long
			gone = now - d.seen > 20.0f || IEngineStudio.Mod_Extradata(d.model) != d.header || !Dying((const studiohdr_t*)d.header, e->curstate.sequence);
		else if (!gone) // the creature's entity is gone, or is another's
			gone = now - d.inPacket > GONE || e->model != d.model || Len(Sub(From(e->origin), d.origin)) > JUMP;
		gone = gone || Strayed(d, e); // never drawn far from where the server has the body
		if (gone)
		{
			d.used = false;
			continue;
		}
		any = true;
		d.origin = From(e->origin);
		if (!d.body.settled)
			d.told = false;
		else if (!d.told && !d.off && !d.pile && s_tells && s_allowed && now - s_toldAt >= 0.1f)
		{
			Tell(d, e);
			d.told = true;
			s_toldAt = now;
		}
		if (d.off || d.pile || d.body.settled || Len(Sub(Middle(d.body), eye)) > FAR_AWAY)
			continue;
		// the newest first
		int at = n++;
		for (; at > 0 && falling[at - 1]->born < d.born; at--)
			falling[at] = falling[at - 1];
		falling[at] = &d;
	}
	s_any = any;
	if (!s_allowed) // the server allows none: what falls stops where it is
		return;
	for (int i = 0; i < n && i < most; i++)
	{
		Doll& d = *falling[i];
		// what it may strike in this frame: round where it is, as far as it can go in the steps of a frame
		V3 lo, hi;
		BoxOf(d.body, d.body.pos, 24.0f + MOST_SPEED * STEP * MOST_STEPS, lo, hi);
		lo = Vec(fminf(lo.x, d.origin.x - LEASH), fminf(lo.y, d.origin.y - LEASH), fminf(lo.z, d.origin.z - LEASH_DOWN - 16.0f));
		hi = Vec(fmaxf(hi.x, d.origin.x + LEASH), fmaxf(hi.y, d.origin.y + LEASH), fmaxf(hi.z, d.origin.z + LEASH_UP));
		Traces traces(lo, hi);
		if (d.pushOut)
		{
			PushOut(d.body, d.rig, d.origin, Trace);
			d.pushOut = false;
		}
		Step(d.body, d.rig, dt, d.origin, Trace);
		d.stepped = now;
	}
}

int H9Ragdoll_Blow(int ent, int what, int flags, const float* at, const float* dir, float force, float* hit)
{
	if (!On() || !s_allowed || (what != h9gore::GOREMSG_DEATH && what != h9gore::GOREMSG_BODY))
		return -1;
	const float now = gEngfuncs.GetClientTime();
	Blow b = {ent, what, flags, From(at), From(dir), force, now};
	Doll* d = Find(ent, K_BODY);
	d = d != nullptr ? d : Find(ent, K_DYING);
	d = d != nullptr ? d : Find(ent, K_CREATURE);
	if (d != nullptr && !d->off && (what == h9gore::GOREMSG_BODY || now - d->born < BLOW_WAITS))
	{
		if ((flags & h9gore::GOREMSG_BLAST) == 0)
		{
			// the shot's line, on the body as it is drawn: a line that passes a body neither pushes it nor bleeds on it. (A killing blow
			// struck the living player's own hit boxes, the pose the ragdoll began in a moment ago: it is where the server says.)
			const float scale = Clamp(d->rig.height / 72.0f, 0.5f, 2.5f);
			V3 on;
			int point;
			if (HitOn(d->body, b.at, Unit(b.dir), d->rig.radius, HIT_SLACK * scale, on, point))
				b.at = on;
			else if (what == h9gore::GOREMSG_BODY)
				return 0;
			if (hit != nullptr)
				hit[0] = b.at.x, hit[1] = b.at.y, hit[2] = b.at.z;
		}
		else if (hit != nullptr)
		{
			const V3 m = Middle(d->body);
			hit[0] = m.x, hit[1] = m.y, hit[2] = m.z;
		}
		Strike(*d, b);
		return 1;
	}
	if (what != h9gore::GOREMSG_DEATH)
		return -1;
	Blow* use = &s_blows[0];
	for (Blow& o : s_blows)
		if (o.time < use->time)
			use = &o;
	*use = b;
	return -1;
}

bool H9Ragdoll_Joint(int ent, int part, int level, float* out)
{
	if (!On())
		return false;
	Doll* d = Find(ent, K_BODY);
	d = d != nullptr ? d : Find(ent, K_DYING);
	d = d != nullptr ? d : Find(ent, K_CREATURE);
	if (d == nullptr || d->off)
		return false;
	V3 p[P_N];
	DrawnPoints(d->body, p);
	const bool far = level == h9gore::LEVEL_FAR;
	V3 at;
	switch (part)
	{
	case h9gore::PART_HEAD: at = Mul(Add(p[P_NECK], p[P_HEAD]), 0.5f); break;
	case h9gore::PART_ARML: at = p[far ? P_ELBOW_L : P_SHOULDER_L]; break;
	case h9gore::PART_ARMR: at = p[far ? P_ELBOW_R : P_SHOULDER_R]; break;
	case h9gore::PART_LEGL: at = p[far ? P_KNEE_L : P_HIP_L]; break;
	case h9gore::PART_LEGR: at = p[far ? P_KNEE_R : P_HIP_R]; break;
	default: return false;
	}
	out[0] = at.x, out[1] = at.y, out[2] = at.z;
	return true;
}

int H9Ragdoll_ViewBox(const cl_entity_t* ent, int player, bool corpse, const model_t* model, const void* header, const float drawn[3][4], float check[3][4])
{
	if (!On() || model == nullptr || header == nullptr)
		return -1;
	const Doll* d = DrawnOn(ent, player, corpse);
	if (d == nullptr)
		return -1;
	V3 p[P_N], lo, hi;
	DrawnPoints(d->body, p);
	BoxOf(d->body, p, DRAWN_PAD * Clamp(d->rig.height / 72.0f, 0.5f, 2.5f), lo, hi);
	// the model's box as the engine's check takes it (R_StudioComputeBBox): its own box when it has one, and its sequence's
	const studiohdr_t* hdr = (const studiohdr_t*)header;
	V3 mins = Vec(1e9f, 1e9f, 1e9f), maxs = Vec(-1e9f, -1e9f, -1e9f);
	const V3 mmin = Vec(model->mins[0], model->mins[1], model->mins[2]), mmax = Vec(model->maxs[0], model->maxs[1], model->maxs[2]);
	if (Dot(mmin, mmin) > 0.0f && Dot(mmax, mmax) > 0.0f)
		mins = mmin, maxs = mmax;
	if (hdr->numseq > 0)
	{
		const int seq = ent->curstate.sequence >= 0 && ent->curstate.sequence < hdr->numseq ? ent->curstate.sequence : 0;
		const mstudioseqdesc_t* s = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
		mins = Vec(fminf(mins.x, s->bbmin[0]), fminf(mins.y, s->bbmin[1]), fminf(mins.z, s->bbmin[2]));
		maxs = Vec(fmaxf(maxs.x, s->bbmax[0]), fmaxf(maxs.y, s->bbmax[1]), fmaxf(maxs.z, s->bbmax[2]));
	}
	Mat was, out;
	memcpy(was.m, drawn, sizeof(was.m));
	if (!ViewMatrix(mins, maxs, was, lo, hi, out))
		return 0; // a flat box: no matrix puts it on the larger one; the body is drawn unchecked
	memcpy(check, out.m, sizeof(out.m));
	return 1;
}

void H9Ragdoll_Pose(cl_entity_t* ent, model_t* model, void* header, float bones[][3][4], float light[][3][4], int player, bool corpse, int frame)
{
	if (!On() || ent == nullptr || header == nullptr || ent->index <= 0 || player < 0 || player > MAX_PLAYERS)
		return;
	if (player == 0 ? ent->index <= gEngfuncs.GetMaxClients() : (corpse ? ent->curstate.rendercolor.b != 0 : ent->index != player))
		return; // a player not drawn as one; a slow motion ghost; the first-person body
	const float now = gEngfuncs.GetClientTime();
	const studiohdr_t* hdr = (const studiohdr_t*)header;
	// a creature: one that has a ragdoll, or is drawn dying or dead, or a killing blow just now
	if (player == 0 && Find(ent->index, K_CREATURE) == nullptr &&
		(!s_allowed || h9gore::NoRagdoll(model != nullptr ? model->name : nullptr) ||
			(BlowFor(ent->index, now, CREATURE_WAITS) == nullptr && !Dying(hdr, ent->curstate.sequence))))
		return; // and never one whose model is on the ragdolls' blacklist (h9gore::NoRagdoll, ragdoll_blacklist.txt)
	if (hdr->numbones <= 0 || hdr->numbones > MAXSTUDIOBONES)
		return;
	const Rigged* rig = RigOf(model, hdr);
	if (rig == nullptr)
		return;
	Mat* b = reinterpret_cast<Mat*>(bones);
	const V3 at = From(ent->origin);
	Doll* d = nullptr;
	if (player == 0)
	{
		d = Find(ent->index, K_CREATURE);
		if (d != nullptr && !Dying(hdr, ent->curstate.sequence) && ent->curstate.sequence != d->startSeq)
		{
			d->used = false; // it lives again (it feigned death) or is another now
			return;
		}
		if (d == nullptr)
			d = Start(ent, K_CREATURE, 0, rig, model, hdr, b, now);
	}
	else if (!corpse)
	{
		d = Find(player, K_DYING);
		if (!Dying(hdr, ent->curstate.sequence))
		{
			if (d != nullptr) // back among the living
				d->used = false;
			NoteTrail(player, rig, ent, b, hdr->numbones, frame, now);
			return;
		}
		if (d == nullptr && s_allowed)
			d = Start(ent, K_DYING, player, rig, model, hdr, b, now);
	}
	else
	{
		d = Find(ent->index, K_BODY);
		if (d != nullptr && (d->player != player || Len(Sub(at, d->origin)) > 96.0f)) // another body in the same entity
		{
			d->used = false;
			d = nullptr;
		}
		if (d == nullptr)
		{
			d = HandedOver(player, at, now);
			if (d != nullptr)
			{
				d->ent = ent->index;
				d->kind = K_BODY;
				d->origin = at; // the body's entity from now on: its next move is measured from here
			}
			else if (s_allowed && ent->curstate.animtime > 0 && now >= ent->curstate.animtime && now - ent->curstate.animtime < FRESH)
				d = Start(ent, K_BODY, player, rig, model, hdr, b, now); // TS's body has the time its death sequence last moved
		}
	}
	if (d == nullptr || d->off)
		return;
	if (Strayed(*d, ent)) // lost: the body is drawn where its entity is
	{
		d->used = false;
		return;
	}
	if (d->header != hdr || d->body.numbones != hdr->numbones)
	{
		d->off = true;
		return;
	}
	unsigned char level[h9gore::PART_N];
	bool pile = false;
	if (H9Gore_Lacks(ent, player, corpse, level, &pile))
	{
		if (pile && !d->pile) // nothing of the body is left to fall: it stops where it lies, and the pile is heaped there (h9_gore.cpp)
		{
			d->pile = true;
			d->body.settled = true;
			d->body.owed = 0;
			memcpy(d->body.prev, d->body.pos, sizeof(d->body.prev));
		}
		for (int p = 0; p < h9gore::PART_N; p++)
			Cut(d->body, p, level[p]);
	}
	d->seen = now;
	// the death animation: while it plays its pose this frame (the bones as the engine set them up) leads the body; when it is over the
	// ragdoll takes the body from there
	if (!d->pile && s_allowed && Playing(hdr, ent, d->startSeq, d->kind == K_CREATURE, now))
	{
		// a new death animation over the last one (the bullet dance): its frame went back, or the sequence changed while it led
		const float f = FrameNow(hdr, ent, now);
		if (d->body.playing && (ent->curstate.sequence != d->lastSeq || f < d->lastFrame - 0.5f))
			Dance(d->body);
		d->lastSeq = ent->curstate.sequence;
		d->lastFrame = f;
		V3 target[P_N];
		Points(d->rig, b, target);
		SetTarget(d->body, target, now);
		Lead(d->body);
		if (now - d->stepped > 0.1f && !d->body.dance)
		{
			// not stepped of late (too far, or too many fall): it is the animation as the engine has it, and goes on from there
			memcpy(d->body.pos, target, sizeof(target));
			memcpy(d->body.prev, target, sizeof(target));
			memcpy(d->body.old, target, sizeof(target));
			d->body.owed = 0;
			d->stepped = now;
			memcpy(light, bones, sizeof(Mat) * hdr->numbones);
			return;
		}
	}
	else if (d->body.playing)
		Release(d->body, at);
	Drawn(d->body, d->rig, b);
	memcpy(light, bones, sizeof(Mat) * hdr->numbones);
}
