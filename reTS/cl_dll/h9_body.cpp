/*
h9_body.cpp -- H9: your own legs and lower body in first person

cl_h9_body (1; 0 = TS's own first person)
  Looking down in first person shows the player's own model from the lower chest down: legs, hips, belly and the
  lower chest, with the head, the neck, the arms and the upper chest folded away (the view model shows the hands, the
  gun and the punches as before). It is the local player's model drawn by the same code that draws every player
  (StudioDrawPlayer), so it plays TS's own sequences untouched: the gait third person shows while standing, walking,
  running, crouching, strafing or backpedalling, dives, rolls, slides, wheels, wall jumps and jumps. The body faces
  the view's yaw and is posed looking level, so looking down does not tilt or bend it.
  A kick of any kind is TS's own first-person kick: v_melee's kick, with the legs of the player's own model. For the
  whole kick the body's hips and legs are posed from the view model's kick legs (H9Rt_Solve, h9_body_retarget.h: the
  hips where its hips are, each leg reaching for its foot with the player's own bone lengths, the knee on its side, the
  foot as its ankle is turned) and the view model's own leg mesh is left out of its draw, so only the player's real
  legs, mesh and texture, move as the first-person kick does; a crouch kick (TS's own, the kick event's view
  animation 6) sweeps instead: the legs keep the pose of the body's own duckkick against the same hips. The pose
  comes in and goes out over three frames. With a gun out (the jump kick: space towards somebody) the view model has no
  kick legs: the legs follow the bare hands' kick, read from TS's v_melee (GhostKick), and the gun stays as it is. Without that
  model the body is not drawn for such a kick. A kick is told by state, never by a
  sequence's name (H9Body_KickFrame): the local player's kick event, the view model's legs in front of the eyes, or
  the body's legs played by a sequence whose shape is a kick; it lasts the whole kick and three frames more. While the
  legs come from a sequence (a dive, a roll, a jump) any part of the body within 10 units of the eye is folded away
  for that frame, so nothing passes through the camera.
  Shown only while the server's custom hands are on (h9_customhands, ts_matchmode: the view model lies under
  models/matchmode/, and one of msscript's blades, models/msscript/, changes nothing about it); with TS's own view models nothing changes. Not shown: dead, spectating, in third person (the
  model is drawn whole then), from a camera, at intermission, in a rally car.
cl_h9_body_back (16)
  how far behind the eyes, along the view's yaw, the body stands: far enough that looking straight down shows the
  feet and not the inside of the chest. Looking down past 45 degrees it stands up to 6 units further back (22 looking
  straight down), so the top of what is kept never comes into the lower edge of the view.
cl_h9_body_front (1)
  while the legs follow a kick they are drawn as the view model is, in front of the world: a kick into a wall or a player
  keeps the foot on the screen instead of sinking into it. 0 draws them in the world like the rest of the body.
cl_h9_body_cut (14)
  the spine is cut this far under the eyes: every spine bone standing above that height in this frame's pose is folded
  with all above it onto its joint, so the neck, the shoulders and the upper chest never come under the eyes (the run's
  bounce lifts the spine 3 units). A spine bone that was folded stays folded until it stands 2.5 units under the cut,
  so the cut does not flicker with the stride. At 14 the lower chest and the belly show standing and the belly
  running.

How it is drawn. The engine never draws the local player in first person (CL_AddVisibleEntity skips the entity whose
index is his and whose player flag is set). In HUD_CreateEntities a copy of his entity is added with
CL_CreateVisibleEntity: the same index (so every lookup by index in the engine and the renderer finds his own entity:
lights, the water's ripples, followers), the player flag cleared (so the engine keeps it and its renderer hands it to
StudioDrawModel, where the client draws it with StudioDrawPlayer and his player state). The renderer knows it by that
pair, the local player's index without the player flag (RP_H9BODY, ref_gl), and keeps it out of the shadow casters
and the mirror and probe passes; the first-person shadow is cast by his whole model, head and all.

Which bones are the spine, the neck, the head and the arms, and which are a view model's legs, is read from the
skeleton's shape, never from the bones' names (they differ: "Bip01 Head" and "Bip01 L Arm" against "Bip01 Testa" and
"Bip01 SX Clavicola"): see H9Body_Skeleton.
*/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_types.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "r_studioint.h"
#include "studio_util.h"
#include "Exports.h" // CL_IsThirdPerson

#include "h9_body.h"
#include "h9_body_retarget.h"
#include "h9_rallycar.h"
#include "h9_vehcrew.h"

#include <string.h>
#include <math.h>

extern bool TS_PlayerSpectating(int idx);
extern engine_studio_api_t IEngineStudio;

static cvar_t* s_cvBody = nullptr;
static cvar_t* s_cvBack = nullptr;
static cvar_t* s_cvCut = nullptr;
static cvar_t* s_cvFront = nullptr;

static cl_entity_t s_body;      // the copy added to the frame; the renderer keeps a pointer to it until the frame is drawn
static Vector s_origin;         // the predicted origin, before the push back
static bool s_active = false;   // this frame's answer (H9Body_Active)
static bool s_customHands = false; // the last view model seen lay under models/matchmode/
static int s_viewEntity = 0;    // the entity the view was from last frame, 0 before the first

static const float kCutHold = 2.5f; // a folded spine bone unfolds once this far under the cut
static const float kNear = 10.0f;   // what comes this close to the eye is folded

static const int kKickHold = 3;        // frames a kick stays on after its last sign
static const float kKickBridge = 0.4f; // seconds the kick event alone holds (until the server's cleared gait arrives)
static const float kKickLongest = 1.5f; // seconds the kick event holds at most, its gait cleared
static const float kKickReach = 1.0f;  // a kicking foot: this many leg lengths out from the hips and over the other foot
static float s_kickEvent = -1.0f;      // client time of the local player's last kick event, -1 none
static int s_kickFrame = -1;           // the frame H9Body_KickFrame decided for
static int s_kickQuiet = 0;            // frames since the last sign of a kick
static bool s_kick = false;
static bool s_duckKick = false;        // the kick on is TS's crouch kick (the event's view animation 6): the legs sweep
static float s_rw = 0.0f;              // how far the legs are posed from the view model's kick: 0 not, 1 wholly
static const float kRtStep = 1.0f / 3.0f; // per frame: the pose comes in and goes out over three frames
static const float kRtCut = 22.0f;     // the spine's cut under the eyes while the legs follow the kick: the hips are under them

// the view model's legs, in the view's space, as of its last draw (H9Body_NoteViewModel)
static H9RtVm s_vm;
static bool s_vmValid = false;
static int s_vmFrame = -1000;

// a kick with a gun out: the bare hands' kick plays unseen, for the legs to follow (GhostKick)
static float s_ghostStart = -1.0f; // client time it began, -1 none
static int s_ghostSeq = -1;        // the body's sequence it began with, and that sequence's frame when last seen
static float s_ghostFrame = 0.0f;
static int s_ghostNoted = -1000;   // the frame of its last pose: s_vm is not the view model's own then

void H9Body_Init()
{
	s_cvBody = CVAR_CREATE("cl_h9_body", "1", FCVAR_ARCHIVE);           // H9: your own legs and lower body in first person, with the server's custom hands (0 TS's own)
	s_cvBack = CVAR_CREATE("cl_h9_body_back", "16", FCVAR_ARCHIVE);     // H9: how far behind the eyes the first-person body stands, in units
	s_cvCut = CVAR_CREATE("cl_h9_body_cut", "14", FCVAR_ARCHIVE);       // H9: how far under the eyes the first-person body's spine is cut, in units
	s_cvFront = CVAR_CREATE("cl_h9_body_front", "1", FCVAR_ARCHIVE);    // H9: kick legs drawn in front of walls and players, as the view model is (0 in the world)
}

void H9Body_NoteView(int viewentity)
{
	s_viewEntity = viewentity;
}

static bool StartsWith(const char* s, const char* prefix)
{
	for (; *prefix != '\0'; s++, prefix++)
	{
		char a = *s, b = *prefix;
		if (a == '\\')
			a = '/';
		if (a >= 'A' && a <= 'Z')
			a = (char)(a - 'A' + 'a');
		if (a != b)
			return false;
	}
	return true;
}

// the server's custom hands: the view model it sends lies under models/matchmode/ (no view model, or one of msscript's blades,
// which are sent with and without custom hands: the last one seen)
static bool CustomHands()
{
	cl_entity_t* vm = gEngfuncs.GetViewModel();
	if (vm != nullptr && vm->model != nullptr && vm->model->name[0] != '\0')
	{
		if (!StartsWith(vm->model->name, "models/msscript/"))
			s_customHands = StartsWith(vm->model->name, "models/matchmode/");
	}
	return s_customHands;
}

static bool Decide(cl_entity_t* local)
{
	const bool hands = CustomHands();

	if (s_cvBody == nullptr || s_cvBody->value == 0.0f || !hands)
		return false;
	if (local == nullptr || local->model == nullptr || local->model->type != mod_studio || 0 == local->player)
		return false;
	if (0 != CL_IsThirdPerson())
		return false;
	if (s_viewEntity != 0 && s_viewEntity != local->index)
		return false;
	if (gHUD.m_iIntermission || g_iUser1 != 0 || gHUD.m_Health.m_iHealth <= 0)
		return false;
	if (local->curstate.iuser1 != 0 || (local->curstate.effects & EF_NODRAW) != 0)
		return false;
	if (H9VehCrew_AtTower(local->index) != 0)
		return false; // at an MG Tower's gun his own body is the man drawn there
	if (TS_PlayerSpectating(local->index))
		return false;
	if (H9RallyCam_LocalIsCar())
		return false;
	return true;
}

void H9Body_CreateEntities()
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();

	s_active = Decide(local);
	if (!s_active)
	{
		s_kick = false;
		s_rw = 0.0f;
		return;
	}

	s_body = *local;
	s_body.player = 0;
	// a kick's legs stay on the screen in front of a wall or a player, as the view model's do (the kick decided last frame)
	if (s_kick && s_rw > 0.0f && s_cvFront && s_cvFront->value != 0.0f)
		s_body.curstate.eflags |= H9_EFLAG_BODYFRONT;
	else
		s_body.curstate.eflags &= ~H9_EFLAG_BODYFRONT;
	// the lights a player's effects make are his own entity's (the flashlight and the rest): none twice
	s_body.curstate.effects &= ~(EF_BRIGHTFIELD | EF_MUZZLEFLASH | EF_BRIGHTLIGHT | EF_DIMLIGHT | EF_LIGHT);
	VectorCopy(local->origin, s_origin);

	if (0 == gEngfuncs.CL_CreateVisibleEntity(ET_PLAYER, &s_body))
		s_active = false;
}

bool H9Body_Active()
{
	return s_active;
}

bool H9Body_IsBody(const struct cl_entity_s* ent)
{
	return s_active && ent != nullptr && ent == &s_body;
}

const float* H9Body_Origin()
{
	return s_origin;
}

float H9Body_Yaw()
{
	Vector angles;
	gEngfuncs.GetViewAngles(angles);
	return angles[YAW];
}

void H9Body_PushBack(float* origin)
{
	float back = s_cvBack != nullptr ? s_cvBack->value : 16.0f;
	if (back < 0.0f)
		back = 0.0f;
	if (back > 64.0f)
		back = 64.0f;

	// looking down past 45 degrees the body goes up to 6 units further back, so the top of what is kept stays behind
	// the lower edge of the view
	Vector angles;
	gEngfuncs.GetViewAngles(angles);
	float down = (angles[PITCH] - 45.0f) / 44.0f;
	if (down < 0.0f)
		down = 0.0f;
	if (down > 1.0f)
		down = 1.0f;
	back += 6.0f * down;

	const float yaw = angles[YAW] * (float)(M_PI / 180.0);
	origin[0] -= cosf(yaw) * back;
	origin[1] -= sinf(yaw) * back;
}

/*
====================
H9Body_Skeleton

The skeleton's rest pose (each bone's default position and rotation, the reference the model was built in, standing)
gives every bone a height. Rules that read the parts from the shape:
- the neck: the bone with three or more children, two of them limbs (a chain three bones or more down), that stands
  highest. On a biped that is the neck (the head and the two clavicles; the pelvis, with the two legs and the spine,
  stands lower), whichever language its bones are named in. It must stand in the top 40% of the model's height.
- the spine: from the neck down, its ancestors while each has the one child (up to the hips, which have three).
- where no neck is found (a skeleton of another shape) the bones above 70% of the height are folded, with everything
  under them.
- a view model's legs: a bone with two children that each run down a single chain (two bones or more), ending 24
  units or more below it and more down than across: legs hanging under a body (v_melee's, in TS's copy and in every
  custom hand set's), with the bones over it that have no other child. A mesh all of whose vertices hang on those
  bones is the legs' mesh; a mesh with any vertex elsewhere (the arms) is never touched.
====================
*/
static const int kSkelCache = 32;
static H9BodySkeleton s_skel[kSkelCache];
static int s_skelNext = 0;

// a bone's animated value: its default plus the sequence's value at a frame
static float AnimValue(const mstudiobone_t* pbone, const mstudioanim_t* panim, int j, int frame)
{
	float value = pbone->value[j];
	if (panim->offset[j] == 0)
		return value;

	const mstudioanimvalue_t* pv = (const mstudioanimvalue_t*)((const byte*)panim + panim->offset[j]);
	int k = frame;
	while (pv->num.total <= k)
	{
		if (pv->num.total == 0)
			return value;
		k -= pv->num.total;
		pv += pv->num.valid + 1;
	}
	const int raw = (pv->num.valid > k) ? pv[k + 1].value : pv[pv->num.valid].value;
	return value + raw * pbone->scale[j];
}

// every bone's world transform (the model's own space) in a sequence's frame, the way StudioSetupBones builds it for
// the first blend, with no controllers; false for a sequence in a file of its own. frac: how far on to the next frame
static bool PoseWorld(const studiohdr_t* hdr, int seq, int frame, float (*world)[3][4], float frac = 0.0f)
{
	if (seq < 0 || seq >= hdr->numseq)
		return false;
	const mstudioseqdesc_t* pseq = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	if (pseq->seqgroup != 0)
		return false;
	const mstudioanim_t* panim = (const mstudioanim_t*)((const byte*)hdr + pseq->animindex); // as StudioGetAnim, group 0
	const mstudiobone_t* pbones = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	const int n = hdr->numbones;

	for (int i = 0; i < n; i++)
	{
		float angles[3], pos[3];
		vec4_t q;
		float local[3][4];
		for (int j = 0; j < 3; j++)
		{
			pos[j] = AnimValue(&pbones[i], &panim[i], j, frame);
			angles[j] = AnimValue(&pbones[i], &panim[i], j + 3, frame);
		}
		AngleQuaternion(angles, q);
		if (frac > 0.0f && frame + 1 < pseq->numframes)
		{
			vec4_t q1, q2;
			for (int j = 0; j < 3; j++)
			{
				pos[j] += (AnimValue(&pbones[i], &panim[i], j, frame + 1) - pos[j]) * frac;
				angles[j] = AnimValue(&pbones[i], &panim[i], j + 3, frame + 1);
			}
			AngleQuaternion(angles, q2);
			memcpy(q1, q, sizeof(q1));
			QuaternionSlerp(q1, q2, frac, q);
		}
		if (i == pseq->motionbone)
		{
			if (pseq->motiontype & STUDIO_X)
				pos[0] = 0.0f;
			if (pseq->motiontype & STUDIO_Y)
				pos[1] = 0.0f;
			if (pseq->motiontype & STUDIO_Z)
				pos[2] = 0.0f;
		}
		QuaternionMatrix(q, local);
		local[0][3] = pos[0];
		local[1][3] = pos[1];
		local[2][3] = pos[2];
		const int p = pbones[i].parent;
		if (p >= 0 && p < i)
			ConcatTransforms(world[p], local, world[i]);
		else
			MatrixCopy(local, world[i]);
	}
	return true;
}

bool H9Body_Pose(const void* studiohdr, int seq, int frame, float (*world)[3][4])
{
	return PoseWorld((const studiohdr_t*)studiohdr, seq, frame, world);
}

// the view model's meshes that hang on the legs' bones alone
static void FindLegMeshes(const studiohdr_t* hdr, H9BodySkeleton& sk)
{
	const byte* base = (const byte*)hdr;
	const mstudiobodyparts_t* parts = (const mstudiobodyparts_t*)(base + hdr->bodypartindex);

	for (int p = 0; p < hdr->numbodyparts; p++)
	{
		const mstudiomodel_t* models = (const mstudiomodel_t*)(base + parts[p].modelindex);
		for (int m = 0; m < parts[p].nummodels; m++)
		{
			const mstudiomodel_t* model = &models[m];
			const byte* vertbone = base + model->vertinfoindex;
			const mstudiomesh_t* meshes = (const mstudiomesh_t*)(base + model->meshindex);
			for (int k = 0; k < model->nummesh; k++)
			{
				const short* t = (const short*)(base + meshes[k].triindex);
				bool any = false, legsOnly = true;
				int n;
				while ((n = *(t++)) != 0)
				{
					if (n < 0)
						n = -n;
					for (; n > 0; n--, t += 4)
					{
						const int v = t[0];
						if (v < 0 || v >= model->numverts || sk.vlegs[vertbone[v]] == 0)
							legsOnly = false;
						any = true;
					}
				}
				if (any && legsOnly && sk.numLegMesh < H9BODY_MAXLEGMESH)
				{
					sk.legMesh[sk.numLegMesh] = (int)((const byte*)&meshes[k] - base);
					sk.legMeshTri[sk.numLegMesh] = meshes[k].triindex;
					sk.legMeshEmpty[sk.numLegMesh] = (int)((const byte*)(t - 1) - base);
					sk.numLegMesh++;
				}
			}
		}
	}
}

static void BuildSkeleton(const studiohdr_t* hdr, H9BodySkeleton& sk)
{
	const int n = hdr->numbones;
	const mstudiobone_t* pbones = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	static float world[H9BODY_MAXBONES][3][4];
	int parent[H9BODY_MAXBONES];
	int kids[H9BODY_MAXBONES];
	int depth[H9BODY_MAXBONES];
	int i, j;

	memset(&sk, 0, sizeof(sk));
	sk.hdr = hdr;
	sk.length = hdr->length;
	sk.numbones = n;
	strncpy(sk.name, hdr->name, sizeof(sk.name) - 1);
	sk.shoulder = -1;
	sk.foldFrom = -1;
	sk.pelvis = -1;

	for (i = 0; i < n; i++)
	{
		float angles[3] = {pbones[i].value[3], pbones[i].value[4], pbones[i].value[5]};
		vec4_t q;
		float local[3][4];

		parent[i] = (pbones[i].parent >= 0 && pbones[i].parent < i) ? pbones[i].parent : -1;
		kids[i] = 0;
		depth[i] = 1;

		AngleQuaternion(angles, q);
		QuaternionMatrix(q, local);
		local[0][3] = pbones[i].value[0];
		local[1][3] = pbones[i].value[1];
		local[2][3] = pbones[i].value[2];

		if (parent[i] >= 0)
			ConcatTransforms(world[parent[i]], local, world[i]);
		else
			MatrixCopy(local, world[i]);
	}

	for (i = 0; i < n; i++)
	{
		if (parent[i] >= 0)
			kids[parent[i]]++;
		MatrixCopy(world[i], sk.restW[i]);
	}
	for (i = n - 1; i >= 0; i--)
		if (parent[i] >= 0 && depth[parent[i]] < depth[i] + 1)
			depth[parent[i]] = depth[i] + 1;

	float lo = world[0][2][3], hi = world[0][2][3];
	for (i = 1; i < n; i++)
	{
		if (world[i][2][3] < lo)
			lo = world[i][2][3];
		if (world[i][2][3] > hi)
			hi = world[i][2][3];
	}
	const float height = hi - lo;

	// the neck and the spine under it
	int shoulder = -1;
	for (i = 0; i < n; i++)
	{
		if (kids[i] < 3)
			continue;
		int limbs = 0;
		for (j = i + 1; j < n; j++)
			if (parent[j] == i && depth[j] >= 3)
				limbs++;
		if (limbs >= 2 && (shoulder < 0 || world[i][2][3] > world[shoulder][2][3]))
			shoulder = i;
	}

	if (height > 1.0f && shoulder >= 0 && world[shoulder][2][3] - lo >= 0.6f * height)
	{
		short chain[H9BODY_MAXSPINE];
		int count = 0;
		chain[count++] = (short)shoulder;
		for (int a = parent[shoulder]; a >= 0 && kids[a] == 1 && count < H9BODY_MAXSPINE; a = parent[a])
			chain[count++] = (short)a;
		sk.shoulder = shoulder;
		sk.numSpine = count;
		for (i = 0; i < count; i++)
			sk.spine[i] = chain[count - 1 - i];
		sk.hasUpper = true;

		// the hips and the feet: the bone the spine stands on, and the ends of its other children's chains
		sk.pelvis = parent[sk.spine[0]];
		if (sk.pelvis >= 0)
		{
			for (j = sk.pelvis + 1; j < n && sk.numFeet < 4; j++)
			{
				if (parent[j] != sk.pelvis || j == sk.spine[0])
					continue;
				int tip = j;
				while (kids[tip] == 1)
				{
					int next = -1;
					for (int k = tip + 1; k < n; k++)
						if (parent[k] == tip)
						{
							next = k;
							break;
						}
					if (next < 0)
						break;
					tip = next;
				}
				sk.feet[sk.numFeet++] = (short)tip;
			}
			for (i = 0; i < sk.numFeet; i++)
				if (world[sk.pelvis][2][3] - world[sk.feet[i]][2][3] > sk.legLength)
					sk.legLength = world[sk.pelvis][2][3] - world[sk.feet[i]][2][3];

			// the legs: the first three bones of the two chains under the hips that are not the spine, the left one
			// (the larger y of the rest pose) first
			int found = 0;
			short chains[4][3];
			for (j = sk.pelvis + 1; j < n; j++)
			{
				if (parent[j] != sk.pelvis || j == sk.spine[0] || found >= 4)
					continue;
				int ch[3], len = 1, tip = j;
				ch[0] = j;
				while (kids[tip] == 1 && len < 3)
				{
					int next = -1;
					for (int k = tip + 1; k < n; k++)
						if (parent[k] == tip)
						{
							next = k;
							break;
						}
					if (next < 0)
						break;
					tip = next;
					ch[len++] = next;
				}
				if (len == 3)
				{
					chains[found][0] = (short)ch[0];
					chains[found][1] = (short)ch[1];
					chains[found][2] = (short)ch[2];
					found++;
				}
			}
			// the left leg is the one at the larger y in the animated stance (a model animates facing x, y its left);
			// the bind pose cannot tell: its two thighs stand level in y
			static float stance[H9BODY_MAXBONES][3][4];
			if (found == 2 && PoseWorld(hdr, 0, 0, stance))
			{
				const int left = stance[chains[0][0]][1][3] >= stance[chains[1][0]][1][3] ? 0 : 1;
				for (j = 0; j < 3; j++)
				{
					sk.plLeg[0][j] = chains[left][j];
					sk.plLeg[1][j] = chains[1 - left][j];
				}
				const H9V3 lt = H9v(world[sk.plLeg[0][0]][0][3], world[sk.plLeg[0][0]][1][3], world[sk.plLeg[0][0]][2][3]);
				const H9V3 rt = H9v(world[sk.plLeg[1][0]][0][3], world[sk.plLeg[1][0]][1][3], world[sk.plLeg[1][0]][2][3]);
				const H9V3 rl = H9unit(H9sub(lt, rt));
				sk.plRestLeft[0] = rl.x;
				sk.plRestLeft[1] = rl.y;
				sk.plRestLeft[2] = rl.z;
				sk.plLegsOk = H9len(H9sub(lt, rt)) > 1.0f;
			}
		}
	}
	else if (height > 1.0f)
	{
		const float top = lo + 0.7f * height;
		for (i = 0; i < n; i++)
			sk.upper[i] = (world[i][2][3] > top || (parent[i] >= 0 && sk.upper[parent[i]] != 0)) ? 1 : 0;
		for (i = 0; i < n; i++)
		{
			int a = i;
			while (a >= 0 && sk.upper[a] != 0)
				a = parent[a];
			sk.upperAnchor[i] = (short)(a >= 0 ? a : i);
			if (sk.upper[i] != 0)
				sk.hasUpper = true;
		}
	}

	// a view model's legs
	for (int f = 0; f < n; f++)
	{
		if (kids[f] != 2)
			continue;

		bool legs = true;
		for (j = f + 1; j < n && legs; j++)
		{
			if (parent[j] != f)
				continue;
			int tip = j, length = 1;
			while (kids[tip] == 1)
			{
				int next = -1;
				for (int k = tip + 1; k < n; k++)
					if (parent[k] == tip)
					{
						next = k;
						break;
					}
				if (next < 0)
					break;
				tip = next;
				length++;
			}
			const float drop = world[f][2][3] - world[tip][2][3];
			const float dx = world[tip][0][3] - world[f][0][3];
			const float dy = world[tip][1][3] - world[f][1][3];
			if (kids[tip] != 0 || length < 2 || drop < 24.0f || drop * drop < dx * dx + dy * dy)
				legs = false;
		}
		if (!legs)
			continue;

		unsigned char sub[H9BODY_MAXBONES];
		for (i = 0; i < n; i++)
		{
			sub[i] = (i == f || (parent[i] >= 0 && sub[parent[i]] != 0)) ? 1 : 0;
			if (sub[i] != 0)
				sk.vlegs[i] = 1;
		}
		int body = -1;
		for (int a = parent[f]; a >= 0 && parent[a] >= 0 && kids[a] == 1; a = parent[a])
		{
			sk.vlegs[a] = 1;
			body = a;
		}
		sk.hasVLegs = true;

		// the legs to follow: the first three bones of the two chains, the left one first in the idle pose (the
		// first sequence's first frame: the legs hang under the body), and what the idle pose says of the ankles
		short chains[2][3];
		int found = 0;
		for (j = f + 1; j < n && found < 2; j++)
		{
			if (parent[j] != f)
				continue;
			int len = 1, tip = j;
			chains[found][0] = (short)j;
			while (kids[tip] == 1 && len < 3)
			{
				int next = -1;
				for (int k = tip + 1; k < n; k++)
					if (parent[k] == tip)
					{
						next = k;
						break;
					}
				if (next < 0)
					break;
				tip = next;
				chains[found][len++] = (short)next;
			}
			if (len == 3)
				found++;
		}
		static float idle[H9BODY_MAXBONES][3][4];
		if (found == 2 && PoseWorld(hdr, 0, 0, idle))
		{
			const int left = idle[chains[0][0]][1][3] >= idle[chains[1][0]][1][3] ? 0 : 1;
			for (int L = 0; L < 2; L++)
				for (j = 0; j < 3; j++)
					sk.vmLeg[L][j] = chains[L == 0 ? left : 1 - left][j];
			for (int L = 0; L < 2; L++)
			{
				const int knee = sk.vmLeg[L][1], ankle = sk.vmLeg[L][2];
				for (int r = 0; r < 3; r++)
				{
					sk.vmIdleKnee[L][r] = idle[knee][r][3];
					sk.vmIdleAnkle[L][r] = idle[ankle][r][3];
					for (int c = 0; c < 3; c++)
						sk.vmIdleFoot[L][r][c] = idle[ankle][r][c];
				}
			}
			sk.vmFork = f;
			sk.vmBody = body;
			sk.vmReady = true;
		}
	}

	if (sk.hasVLegs)
		FindLegMeshes(hdr, sk);
}

H9BodySkeleton* H9Body_Skeleton(const void* studiohdr)
{
	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	if (hdr == nullptr || hdr->numbones <= 0 || hdr->numbones > H9BODY_MAXBONES)
		return nullptr;

	for (int i = 0; i < kSkelCache; i++)
	{
		H9BodySkeleton& sk = s_skel[i];
		if (sk.hdr == hdr && sk.length == hdr->length && sk.numbones == hdr->numbones && 0 == strncmp(sk.name, hdr->name, sizeof(sk.name) - 1))
			return &sk;
	}

	H9BodySkeleton& sk = s_skel[s_skelNext];
	s_skelNext = (s_skelNext + 1) % kSkelCache;
	BuildSkeleton(hdr, sk);
	return &sk;
}

// The marked bones' matrices scaled down to nothing (1/65536, so a normal turned by them still has a direction) about
// their anchor: their vertices meet in one point, the triangles between them and the kept ones close the gap.
static void Collapse(int n, const unsigned char* mark, const short* anchor, float (*bones)[3][4], float (*light)[3][4])
{
	static float at[H9BODY_MAXBONES][3], atLight[H9BODY_MAXBONES][3];
	const float scale = 1.0f / 65536.0f;
	int i, r, c;

	for (i = 0; i < n; i++)
	{
		if (mark[i] == 0)
			continue;
		const int a = anchor[i];
		for (r = 0; r < 3; r++)
		{
			at[i][r] = bones[a][r][3];
			atLight[i][r] = light[a][r][3];
		}
	}
	for (i = 0; i < n; i++)
	{
		if (mark[i] == 0)
			continue;
		for (r = 0; r < 3; r++)
		{
			for (c = 0; c < 3; c++)
			{
				bones[i][r][c] *= scale;
				light[i][r][c] *= scale;
			}
			bones[i][r][3] = at[i][r];
			light[i][r][3] = atLight[i][r];
		}
	}
}

static float Dist2(const float* a, const float* b)
{
	const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
	return x * x + y * y + z * z;
}

void H9Body_FoldUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* eye, bool nearFold,
	bool follow)
{
	H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk == nullptr)
		return;

	const int n = sk->numbones;
	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	const mstudiobone_t* pbones = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	static unsigned char mark[H9BODY_MAXBONES];
	static short anchor[H9BODY_MAXBONES];
	static unsigned char nearEye[H9BODY_MAXBONES];
	int i;

	// the cut: the lowest spine bone standing over it (the neck at the least); one folded last time stays folded until
	// it stands kCutHold under the cut
	int cutRoot = -1;
	if (sk->shoulder >= 0)
	{
		float cut = follow ? kRtCut : (s_cvCut != nullptr ? s_cvCut->value : 14.0f);
		if (cut < 0.0f)
			cut = 0.0f;
		if (cut > 64.0f)
			cut = 64.0f;
		const float line = eye[2] - cut;

		int k = sk->numSpine - 1;
		for (i = 0; i < sk->numSpine - 1; i++)
			if (bones[sk->spine[i]][2][3] > line)
			{
				k = i;
				break;
			}
		if (sk->foldFrom >= 0 && sk->foldFrom < k && bones[sk->spine[sk->foldFrom]][2][3] > line - kCutHold)
			k = sk->foldFrom;
		sk->foldFrom = k;
		cutRoot = sk->spine[k];
	}

	// near the eye: a bone whose joint, a child's joint or the middle between them lies within kNear of it
	const float near2 = kNear * kNear;
	for (i = 0; i < n; i++)
	{
		const float at[3] = {bones[i][0][3], bones[i][1][3], bones[i][2][3]};
		nearEye[i] = (nearFold && Dist2(at, eye) < near2) ? 1 : 0;
	}
	for (i = 0; i < n && nearFold; i++)
	{
		const int p = pbones[i].parent;
		if (p < 0 || p >= i)
			continue;
		const float at[3] = {bones[i][0][3], bones[i][1][3], bones[i][2][3]};
		const float mid[3] = {(at[0] + bones[p][0][3]) * 0.5f, (at[1] + bones[p][1][3]) * 0.5f, (at[2] + bones[p][2][3]) * 0.5f};
		if (Dist2(at, eye) < near2 || Dist2(mid, eye) < near2)
			nearEye[p] = 1;
	}

	// a folded bone takes everything under it to its own joint: the top of what is kept below it (a bone near the eye
	// whose parent is not stands outside kNear)
	for (i = 0; i < n; i++)
	{
		const int p = pbones[i].parent;
		if (p >= 0 && p < i && mark[p] != 0)
		{
			mark[i] = 1;
			anchor[i] = anchor[p];
		}
		else if (i == cutRoot || nearEye[i] != 0 || (sk->shoulder < 0 && sk->upper[i] != 0))
		{
			mark[i] = 1;
			anchor[i] = (sk->shoulder < 0 && sk->upper[i] != 0 && i != cutRoot && nearEye[i] == 0) ? sk->upperAnchor[i] : (short)i;
		}
		else
			mark[i] = 0;
	}
	Collapse(n, mark, anchor, bones, light);
}

void H9Body_HideViewLegs(void* studiohdr, bool hide)
{
	H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk == nullptr)
		return;
	byte* base = (byte*)studiohdr;
	for (int i = 0; i < sk->numLegMesh; i++)
	{
		mstudiomesh_t* mesh = (mstudiomesh_t*)(base + sk->legMesh[i]);
		mesh->triindex = hide ? sk->legMeshEmpty[i] : sk->legMeshTri[i];
	}
}

/*
====================
Kicks

KickScore reads a sequence of a player model whose legs it plays (the gait cleared) frame by frame: the pose of every
bone as StudioSetupBones builds it (each bone's default value plus its animation, no controllers), then the feet
against the hips. A kick has a frame where one foot stands at the hips' height or over (within a seventh of a leg
under them), out to the side of them by a leg's length (the rest pose's hips over its feet) or more and over the other
foot by as much: one leg swung out while the other stands. On the shipped player models (144 with these sequences)
it takes circfront, latback, circback (the jump kick a player with a gun out lands), circkicklow, circspin, backkick,
airkick and airkick2 at 1.03 leg lengths and more, and none of the dives, rolls, slides, wheels, wall jumps or jumps
(0.98 at the most, a wheel). circkick, sidekick and duckkick stay under it (0.84 to 0.95); they are bare-handed
moves, told by the kick event and the view model's legs.
====================
*/
static bool KickScore(const studiohdr_t* hdr, const H9BodySkeleton& sk, int seq)
{
	if (sk.pelvis < 0 || sk.numFeet < 2 || sk.legLength < 1.0f)
		return false;
	const float reach = kKickReach * sk.legLength;

	const mstudioseqdesc_t* pseq = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + seq;
	static float world[H9BODY_MAXBONES][3][4];

	for (int frame = 0; frame < pseq->numframes; frame++)
	{
		if (!PoseWorld(hdr, seq, frame, world)) // in a sequence file of its own: told by the other signs
			return false;

		const float hx = world[sk.pelvis][0][3], hy = world[sk.pelvis][1][3], hz = world[sk.pelvis][2][3];
		for (int a = 0; a < sk.numFeet; a++)
		{
			const int up = sk.feet[a];
			const float h = world[up][2][3] - hz;
			if (h < -0.14f * sk.legLength)
				continue;
			const float dx = world[up][0][3] - hx, dy = world[up][1][3] - hy;
			if (dx * dx + dy * dy < reach * reach)
				continue;
			for (int b = 0; b < sk.numFeet; b++)
				if (b != a && world[up][2][3] - world[sk.feet[b]][2][3] >= reach)
					return true;
		}
	}
	return false;
}

static bool SequenceKicks(const void* studiohdr, int sequence)
{
	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk == nullptr || sequence < 0 || sequence >= hdr->numseq || sequence >= H9BODY_MAXSEQ)
		return false;
	if (sk->seqKick[sequence] == 0)
		sk->seqKick[sequence] = KickScore(hdr, *sk, sequence) ? 2 : 1;
	return sk->seqKick[sequence] == 2;
}

void H9Body_NoteKickEvent(int move, int anim)
{
	if (move >= 2)
	{
		s_kickEvent = gEngfuncs.GetClientTime();
		s_duckKick = anim == 6;
	}
}

// the player's legs against the view model's, as of its last draw: far from alike in length, the model is left alone
static bool LegsAlike(const H9BodySkeleton* sk)
{
	float plLeg = 0.0f, vmLeg = 0.0f;
	for (int L = 0; L < 2; L++)
	{
		H9V3 p[3];
		for (int k = 0; k < 3; k++)
		{
			const int b = sk->plLeg[L][k];
			p[k] = H9v(sk->restW[b][0][3], sk->restW[b][1][3], sk->restW[b][2][3]);
		}
		plLeg += H9len(H9sub(p[1], p[0])) + H9len(H9sub(p[2], p[1]));
		vmLeg += H9len(H9sub(s_vm.pos[L][1], s_vm.pos[L][0])) + H9len(H9sub(s_vm.pos[L][2], s_vm.pos[L][1]));
	}
	return vmLeg > 1.0f && plLeg >= 0.5f * vmLeg && plLeg <= 2.0f * vmLeg;
}

// The bare hands' kick while a kick is on and the view model shows no legs of its own: TS's v_melee, its sequence "kick", posed
// in the view's space and handed on as the view model's legs would be. At its end it stays on its last frame, the legs back down
static void GhostKick(int framecount, const void* body, int sequence, float frame)
{
	if (!s_kick && s_rw <= 0.0f)
	{
		s_ghostStart = -1.0f;
		return;
	}
	if (s_vmValid && framecount - s_vmFrame <= 2 && s_ghostNoted != s_vmFrame)
	{
		s_ghostStart = -1.0f; // the view model has legs
		return;
	}

	if (IEngineStudio.Mod_ForName == nullptr || IEngineStudio.Mod_Extradata == nullptr)
		return;
	model_t* model = IEngineStudio.Mod_ForName("models/v_melee.mdl", 0);
	const studiohdr_t* hdr = (model != nullptr && model->type == mod_studio) ? (const studiohdr_t*)IEngineStudio.Mod_Extradata(model) : nullptr;
	if (hdr == nullptr || hdr->numbones < 1 || hdr->numbones > H9BODY_MAXBONES)
		return;
	const mstudioseqdesc_t* seqs = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex);
	int seq = -1;
	for (int i = 0; i < hdr->numseq && seq < 0; i++)
		if (stricmp(seqs[i].label, "kick") == 0)
			seq = i;
	if (seq < 0 || seqs[seq].numframes < 2)
		return;

	const float now = gEngfuncs.GetClientTime();
	if (s_ghostStart < 0.0f || now < s_ghostStart || (s_kick && (sequence != s_ghostSeq || frame < s_ghostFrame - 64.0f) && SequenceKicks(body, sequence)))
		s_ghostStart = now; // a new kick
	s_ghostSeq = sequence;
	s_ghostFrame = frame;

	float at = (now - s_ghostStart) * (seqs[seq].fps > 1.0f ? seqs[seq].fps : 30.0f);
	if (at > (float)(seqs[seq].numframes - 1))
		at = (float)(seqs[seq].numframes - 1);
	static float world[H9BODY_MAXBONES][3][4];
	if (!PoseWorld(hdr, seq, (int)at, world, at - (float)(int)at))
		return;

	static const float org[3] = {0, 0, 0}, forward[3] = {1, 0, 0}, right[3] = {0, -1, 0}, up[3] = {0, 0, 1};
	const bool kick = s_kick; // how long the kick lasts is the body's to say
	const int quiet = s_kickQuiet;
	H9Body_NoteViewModel(hdr, world, framecount, org, forward, right, up);
	s_kick = kick;
	s_kickQuiet = quiet;
	if (s_vmFrame == framecount)
		s_ghostNoted = framecount;
}

bool H9Body_KickFrame(int framecount, const void* studiohdr, int sequence, int gaitsequence, float frame)
{
	if (framecount == s_kickFrame)
		return s_kick && s_rw <= 0.0f;
	s_kickFrame = framecount;

	const bool cleared = gaitsequence == 0;
	bool sign = false;

	if (s_kickEvent >= 0.0f)
	{
		const float since = gEngfuncs.GetClientTime() - s_kickEvent;
		if (since < 0.0f || since >= kKickLongest || (since >= kKickBridge && !cleared))
			s_kickEvent = -1.0f; // a new map's clock, or the kick it began is over
		else
			sign = true;
	}
	if (cleared && SequenceKicks(studiohdr, sequence))
		sign = true;

	if (sign)
	{
		s_kick = true;
		s_kickQuiet = 0;
	}
	else if (s_kick && ++s_kickQuiet >= kKickHold)
		s_kick = false;
	if (!s_kick)
		s_duckKick = false;

	GhostKick(framecount, studiohdr, sequence, frame);

	// the legs follow the view model's kick while one is on and the view model has legs to follow; the pose comes in
	// and goes out over three frames
	const H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	const bool follow = sk != nullptr && sk->plLegsOk && s_vmValid && framecount - s_vmFrame <= 2 && LegsAlike(sk);
	if (s_kick && follow)
	{
		s_rw += kRtStep;
		if (s_rw > 1.0f)
			s_rw = 1.0f;
	}
	else if (s_rw > 0.0f)
	{
		s_rw = follow ? s_rw - kRtStep : 0.0f;
		if (s_rw < 0.0f)
			s_rw = 0.0f;
	}
	return s_kick && s_rw <= 0.0f;
}

bool H9Body_HidesViewLegs()
{
	return s_active && (!s_kick || s_rw > 0.0f);
}

bool H9Body_HidesFollower(int aiment)
{
	return s_active && s_kick && s_rw <= 0.0f && aiment == s_body.index;
}

void H9Body_NoteViewModel(const void* studiohdr, float (*bones)[3][4], int framecount, const float* org,
	const float* forward, const float* right, const float* up)
{
	const H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk == nullptr || !sk->hasVLegs)
		return;

	// the legs in front of the eyes are a kick
	for (int i = 0; i < sk->numbones; i++)
	{
		if (sk->vlegs[i] == 0)
			continue;
		const float d[3] = {bones[i][0][3] - org[0], bones[i][1][3] - org[1], bones[i][2][3] - org[2]};
		const float f = d[0] * forward[0] + d[1] * forward[1] + d[2] * forward[2];
		const float r = d[0] * right[0] + d[1] * right[1] + d[2] * right[2];
		const float u = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
		// in front of the eyes, within 45 degrees up or down and about 56 to the side
		if (f > 1.0f && fabsf(u) < f && fabsf(r) < 1.5f * f)
		{
			s_kick = true;
			s_kickQuiet = 0;
			break;
		}
	}

	// the legs in the view's space, for the body's to follow (x forward, y left, z up, the eyes the origin)
	if (!sk->vmReady)
		return;
	const H9V3 F = H9v(forward[0], forward[1], forward[2]), Lf = H9v(-right[0], -right[1], -right[2]), U = H9v(up[0], up[1], up[2]);
	const H9V3 O = H9v(org[0], org[1], org[2]);
	const H9V3 axes[3] = {F, Lf, U};
	#define H9_VS(b) H9v(H9dot(H9sub(H9v(bones[b][0][3], bones[b][1][3], bones[b][2][3]), O), F), \
		H9dot(H9sub(H9v(bones[b][0][3], bones[b][1][3], bones[b][2][3]), O), Lf), \
		H9dot(H9sub(H9v(bones[b][0][3], bones[b][1][3], bones[b][2][3]), O), U))
	s_vm.fork = H9_VS(sk->vmFork);
	s_vm.hasBody = sk->vmBody >= 0;
	if (s_vm.hasBody)
		s_vm.body = H9_VS(sk->vmBody);
	for (int L = 0; L < 2; L++)
	{
		for (int k = 0; k < 3; k++)
			s_vm.pos[L][k] = H9_VS(sk->vmLeg[L][k]);
		const int foot = sk->vmLeg[L][2];
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 3; c++)
				s_vm.foot[L].m[r][c] = H9dot(axes[r], H9v(bones[foot][0][c], bones[foot][1][c], bones[foot][2][c]));
		s_vm.idleKnee[L] = H9v(sk->vmIdleKnee[L][0], sk->vmIdleKnee[L][1], sk->vmIdleKnee[L][2]);
		s_vm.idleAnkle[L] = H9v(sk->vmIdleAnkle[L][0], sk->vmIdleAnkle[L][1], sk->vmIdleAnkle[L][2]);
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 3; c++)
				s_vm.idleFoot[L].m[r][c] = sk->vmIdleFoot[L][r][c];
	}
	#undef H9_VS
	s_vmValid = true;
	s_vmFrame = framecount;
}

// a rotation to a quaternion (x, y, z, w) and back, for the blend
static void M3Quat(const H9M3& m, vec4_t q)
{
	const float tr = m.m[0][0] + m.m[1][1] + m.m[2][2];
	if (tr > 0.0f)
	{
		const float s = sqrtf(tr + 1.0f) * 2.0f;
		q[3] = 0.25f * s;
		q[0] = (m.m[2][1] - m.m[1][2]) / s;
		q[1] = (m.m[0][2] - m.m[2][0]) / s;
		q[2] = (m.m[1][0] - m.m[0][1]) / s;
	}
	else if (m.m[0][0] > m.m[1][1] && m.m[0][0] > m.m[2][2])
	{
		const float s = sqrtf(1.0f + m.m[0][0] - m.m[1][1] - m.m[2][2]) * 2.0f;
		q[3] = (m.m[2][1] - m.m[1][2]) / s;
		q[0] = 0.25f * s;
		q[1] = (m.m[0][1] + m.m[1][0]) / s;
		q[2] = (m.m[0][2] + m.m[2][0]) / s;
	}
	else if (m.m[1][1] > m.m[2][2])
	{
		const float s = sqrtf(1.0f + m.m[1][1] - m.m[0][0] - m.m[2][2]) * 2.0f;
		q[3] = (m.m[0][2] - m.m[2][0]) / s;
		q[0] = (m.m[0][1] + m.m[1][0]) / s;
		q[1] = 0.25f * s;
		q[2] = (m.m[1][2] + m.m[2][1]) / s;
	}
	else
	{
		const float s = sqrtf(1.0f + m.m[2][2] - m.m[0][0] - m.m[1][1]) * 2.0f;
		q[3] = (m.m[1][0] - m.m[0][1]) / s;
		q[0] = (m.m[0][2] + m.m[2][0]) / s;
		q[1] = (m.m[1][2] + m.m[2][1]) / s;
		q[2] = 0.25f * s;
	}
}

bool H9Body_Retarget(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* org,
	const float* forward, const float* right, const float* up)
{
	if (s_rw <= 0.0f || !s_vmValid || s_kickFrame - s_vmFrame > 2)
		return false;
	const H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk == nullptr || !sk->plLegsOk || sk->pelvis < 0 || sk->numSpine < 1)
		return false;

	if (!LegsAlike(sk))
		return false;
	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	const mstudiobone_t* pbones = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	const int n = sk->numbones;

	static H9RtPlayer pl;
	static H9M3 curR[H9RT_MAXBONES], outR[H9RT_MAXBONES];
	static H9V3 curP[H9RT_MAXBONES], outP[H9RT_MAXBONES];
	static bool done[H9RT_MAXBONES];

	pl.n = n;
	pl.restLeft = H9v(sk->plRestLeft[0], sk->plRestLeft[1], sk->plRestLeft[2]);
	pl.pelvis = sk->pelvis;
	pl.spine0 = sk->spine[0];
	for (int L = 0; L < 2; L++)
		for (int k = 0; k < 3; k++)
			pl.leg[L][k] = sk->plLeg[L][k];

	const H9V3 F = H9v(forward[0], forward[1], forward[2]), Lf = H9v(-right[0], -right[1], -right[2]), U = H9v(up[0], up[1], up[2]);
	const H9V3 O = H9v(org[0], org[1], org[2]);
	const H9V3 axes[3] = {F, Lf, U};

	for (int i = 0; i < n; i++)
	{
		pl.parent[i] = (pbones[i].parent >= 0 && pbones[i].parent < i) ? pbones[i].parent : -1;
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 3; c++)
			{
				pl.restR[i].m[r][c] = sk->restW[i][r][c];
				curR[i].m[r][c] = H9dot(axes[r], H9v(bones[i][0][c], bones[i][1][c], bones[i][2][c]));
			}
		pl.restP[i] = H9v(sk->restW[i][0][3], sk->restW[i][1][3], sk->restW[i][2][3]);
		const H9V3 d = H9sub(H9v(bones[i][0][3], bones[i][1][3], bones[i][2][3]), O);
		curP[i] = H9v(H9dot(d, F), H9dot(d, Lf), H9dot(d, U));
	}

	H9Rt_Solve(pl, s_vm, curR, curP, outR, outP, done, s_duckKick);

	for (int i = 0; i < n; i++)
	{
		if (!done[i])
			continue;
		// back to the world: the view's axes as columns
		float m[3][4];
		for (int r = 0; r < 3; r++)
		{
			const float ax[3] = {F.x, F.y, F.z}, al[3] = {Lf.x, Lf.y, Lf.z}, au[3] = {U.x, U.y, U.z};
			for (int c = 0; c < 3; c++)
				m[r][c] = ax[r] * outR[i].m[0][c] + al[r] * outR[i].m[1][c] + au[r] * outR[i].m[2][c];
			m[r][3] = org[r] + ax[r] * outP[i].x + al[r] * outP[i].y + au[r] * outP[i].z;
		}
		if (s_rw < 1.0f)
		{
			// the blend with the pose the body is in: the rotation along the shortest way, the position straight
			H9M3 was;
			for (int r = 0; r < 3; r++)
				for (int c = 0; c < 3; c++)
					was.m[r][c] = bones[i][r][c];
			H9M3 now;
			for (int r = 0; r < 3; r++)
				for (int c = 0; c < 3; c++)
					now.m[r][c] = m[r][c];
			vec4_t q0, q1, q;
			M3Quat(was, q0);
			M3Quat(now, q1);
			float dotq = q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2] + q0[3] * q1[3];
			if (dotq < 0.0f)
				for (int k = 0; k < 4; k++)
					q1[k] = -q1[k];
			QuaternionSlerp(q0, q1, s_rw, q);
			float blended[3][4];
			QuaternionMatrix(q, blended);
			for (int r = 0; r < 3; r++)
			{
				for (int c = 0; c < 3; c++)
					m[r][c] = blended[r][c];
				m[r][3] = bones[i][r][3] + (m[r][3] - bones[i][r][3]) * s_rw;
			}
		}
		MatrixCopy(m, bones[i]);
		MatrixCopy(m, light[i]);
	}
	return true;
}
