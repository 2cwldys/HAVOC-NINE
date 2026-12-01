/*
h9_body.cpp -- H9: your own legs and lower body in first person

cl_h9_body (1; 0 = TS's own first person)
  Looking down in first person shows the player's own model from the lower chest down: legs, hips, belly and the
  lower chest, with the head, the neck, the arms and the upper chest folded away (the view model shows the hands, the
  gun and the punches as before). It is the local player's model drawn by the same code that draws every player
  (StudioDrawPlayer), so it plays TS's own sequences untouched: the gait third person shows while standing, walking,
  running, crouching, strafing or backpedalling, every kick, dive, roll and stunt. The view model's own kick legs
  (v_melee's body) are left out of its draw while the body shows, so there is never a second pair of legs.
  The body faces the view's yaw and is posed looking level, so a kick goes out in front of the eyes, the way the view
  model's kick did, and looking down does not tilt or bend it. Any part of it that comes within 10 units of the eye is
  folded away for that frame, so nothing passes through the camera.
  Shown only while the server's custom hands are on (h9_customhands, ts_matchmode: the view model lies under
  models/matchmode/); with TS's own view models nothing changes. Not shown: dead, spectating, in third person (the
  model is drawn whole then), from a camera, at intermission, in a rally car.
cl_h9_body_back (16)
  how far behind the eyes, along the view's yaw, the body stands: far enough that looking straight down shows the
  feet and not the inside of the chest. Looking down past 45 degrees it stands up to 6 units further back (22 looking
  straight down), so the top of what is kept never comes into the lower edge of the view.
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
#include "studio_util.h"
#include "Exports.h" // CL_IsThirdPerson

#include "h9_body.h"
#include "h9_rallycar.h"

#include <string.h>
#include <math.h>

extern bool TS_PlayerSpectating(int idx);

static cvar_t* s_cvBody = nullptr;
static cvar_t* s_cvBack = nullptr;
static cvar_t* s_cvCut = nullptr;

static cl_entity_t s_body;      // the copy added to the frame; the renderer keeps a pointer to it until the frame is drawn
static Vector s_origin;         // the predicted origin, before the push back
static bool s_active = false;   // this frame's answer (H9Body_Active)
static bool s_customHands = false; // the last view model seen lay under models/matchmode/
static int s_viewEntity = 0;    // the entity the view was from last frame, 0 before the first

static const float kCutHold = 2.5f; // a folded spine bone unfolds once this far under the cut
static const float kNear = 10.0f;   // what comes this close to the eye is folded

void H9Body_Init()
{
	s_cvBody = CVAR_CREATE("cl_h9_body", "1", FCVAR_ARCHIVE);           // H9: your own legs and lower body in first person, with the server's custom hands (0 TS's own)
	s_cvBack = CVAR_CREATE("cl_h9_body_back", "16", FCVAR_ARCHIVE);     // H9: how far behind the eyes the first-person body stands, in units
	s_cvCut = CVAR_CREATE("cl_h9_body_cut", "14", FCVAR_ARCHIVE);       // H9: how far under the eyes the first-person body's spine is cut, in units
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

// the server's custom hands: the view model it sends lies under models/matchmode/ (no view model: the last one seen)
static bool CustomHands()
{
	cl_entity_t* vm = gEngfuncs.GetViewModel();
	if (vm != nullptr && vm->model != nullptr && vm->model->name[0] != '\0')
		s_customHands = StartsWith(vm->model->name, "models/matchmode/");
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
		return;

	s_body = *local;
	s_body.player = 0;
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
		if (parent[i] >= 0)
			kids[parent[i]]++;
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
		for (int a = parent[f]; a >= 0 && parent[a] >= 0 && kids[a] == 1; a = parent[a])
			sk.vlegs[a] = 1;
		sk.hasVLegs = true;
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

void H9Body_FoldUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float* eye)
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
		float cut = s_cvCut != nullptr ? s_cvCut->value : 14.0f;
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
		nearEye[i] = Dist2(at, eye) < near2 ? 1 : 0;
	}
	for (i = 0; i < n; i++)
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
