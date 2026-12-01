/*
h9_body.cpp -- H9: your own legs and lower body in first person

cl_h9_body (1; 0 = TS's own first person)
  Looking down in first person shows the player's own model from the belly down: legs, hips and belly, with the head,
  the neck and both arms folded away (the view model already shows the hands and the gun). It is the local player's
  model drawn by the same code that draws every player (StudioDrawPlayer), so it plays what third person shows: the
  sequence and the gait the server sends, walking and running stepping with the predicted movement, every kick, dive,
  roll and stunt as the body's own.
  Shown only while the server's custom hands are on (h9_customhands, ts_matchmode: the view model lies under
  models/matchmode/); with TS's own view models nothing changes. While it is shown, the view model's own kicking legs
  (v_melee's body) are folded away, so the legs seen are the player model's alone.
  Not shown: dead, spectating, in third person (the model is drawn whole then), from a camera, at intermission, in a
  rally car.
cl_h9_body_back (16)
  how far behind the eyes, along the view's yaw, the body stands: far enough that looking straight down shows the
  feet and not the inside of the chest.

How it is drawn. The engine never draws the local player in first person (CL_AddVisibleEntity skips the entity whose
index is his and whose player flag is set). In HUD_CreateEntities a copy of his entity is added with
CL_CreateVisibleEntity: the same index (so every lookup by index in the engine and the renderer finds his own entity:
lights, the water's ripples, followers), the player flag cleared (so the engine keeps it and its renderer hands it to
StudioDrawModel, where the client draws it with StudioDrawPlayer and his player state). The renderer knows it by that
pair, the local player's index without the player flag (RP_H9BODY, ref_gl), and keeps it out of the shadow casters
and the mirror and probe passes; the first-person shadow is cast by his whole model, head and all.

Which bones are the head, the neck and the arms is read from the skeleton's shape, never from the bones' names (they
differ: "Bip01 Head" and "Bip01 L Arm" against "Bip01 Testa" and "Bip01 SX Clavicola"): see H9Body_Skeleton.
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

static cl_entity_t s_body;      // the copy added to the frame; the renderer keeps a pointer to it until the frame is drawn
static Vector s_origin;         // the predicted origin, before the push back
static bool s_active = false;   // this frame's answer (H9Body_Active)
static bool s_customHands = false; // the last view model seen lay under models/matchmode/
static int s_viewEntity = 0;    // the entity the view was from last frame, 0 before the first

void H9Body_Init()
{
	s_cvBody = CVAR_CREATE("cl_h9_body", "1", FCVAR_ARCHIVE);           // H9: your own legs and lower body in first person, with the server's custom hands (0 TS's own)
	s_cvBack = CVAR_CREATE("cl_h9_body_back", "16", FCVAR_ARCHIVE);     // H9: how far behind the eyes the first-person body stands, in units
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

void H9Body_PushBack(float* origin)
{
	float back = s_cvBack != nullptr ? s_cvBack->value : 16.0f;
	if (back < 0.0f)
		back = 0.0f;
	if (back > 64.0f)
		back = 64.0f;

	Vector angles;
	gEngfuncs.GetViewAngles(angles);
	const float yaw = angles[YAW] * (float)(M_PI / 180.0);
	origin[0] -= cosf(yaw) * back;
	origin[1] -= sinf(yaw) * back;
}

/*
====================
H9Body_Skeleton

The skeleton's rest pose (each bone's default position and rotation, the reference the model was built in, standing)
gives every bone a height. Two rules read the parts from the shape:
- the upper body: the bone with three or more children, two of them limbs (a chain three bones or more down), that
  stands highest. On a biped that is the neck (the head and the two clavicles; the pelvis, with the two legs and the
  spine, stands lower), whichever language its bones are named in. It must stand in the top 40% of the model's
  height; otherwise (a skeleton of another shape) the bones above 70% of the height are taken, with everything under
  them.
- a view model's legs: a bone with two children that each run down a single chain (two bones or more), ending 24
  units or more below it and more down than across: legs hanging under a body (v_melee's, in TS's copy and in every
  custom hand set's).
====================
*/
static const int kSkelCache = 32;
static H9BodySkeleton s_skel[kSkelCache];
static int s_skelNext = 0;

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

	// the upper body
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
		sk.shoulder = shoulder;
		sk.shapeRule = true;
		for (i = 0; i < n; i++)
		{
			sk.upper[i] = (i == shoulder || (parent[i] >= 0 && sk.upper[parent[i]] != 0)) ? 1 : 0;
			sk.upperAnchor[i] = (short)shoulder;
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
		}
	}
	for (i = 0; i < n; i++)
		if (sk.upper[i] != 0)
			sk.hasUpper = true;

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
			sub[i] = (i == f || (parent[i] >= 0 && sub[parent[i]] != 0)) ? 1 : 0;
		int a = parent[f];
		while (a >= 0 && parent[a] >= 0 && kids[a] == 1)
		{
			sub[a] = 1;
			a = parent[a];
		}
		const int anchor = a >= 0 ? a : f;
		for (i = 0; i < n; i++)
			if (sub[i] != 0)
			{
				sk.vlegs[i] = 1;
				sk.vlegsAnchor[i] = (short)anchor;
				sk.hasVLegs = true;
			}
	}
}

const H9BodySkeleton* H9Body_Skeleton(const void* studiohdr)
{
	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	if (hdr == nullptr || hdr->numbones <= 0 || hdr->numbones > H9BODY_MAXBONES)
		return nullptr;

	for (int i = 0; i < kSkelCache; i++)
	{
		const H9BodySkeleton& sk = s_skel[i];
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

void H9Body_CollapseUpper(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4])
{
	const H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk != nullptr && sk->hasUpper)
		Collapse(sk->numbones, sk->upper, sk->upperAnchor, bones, light);
}

void H9Body_CollapseViewLegs(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4])
{
	const H9BodySkeleton* sk = H9Body_Skeleton(studiohdr);
	if (sk != nullptr && sk->hasVLegs)
		Collapse(sk->numbones, sk->vlegs, sk->vlegsAnchor, bones, light);
}
