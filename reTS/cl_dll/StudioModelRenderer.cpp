// studio_model.cpp
// routines for setting up to draw 3DStudio models

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "dlight.h"
#include "triangleapi.h"

#include <stdio.h>
#include <string.h>
#include <memory.h>

#include "studio_util.h"
#include "r_studioint.h"

#include "StudioModelRenderer.h"
#include "ts_gunanchor.h"
#include "h9_body.h" // H9: the first-person body (cl_h9_body)
#include "h9_blade_hud.h" // H9: the katana in its owner's view
#include "h9_ctxanim.h" // H9: the contextual animations (cl_h9_wrist, cl_h9_gestures)
#include "h9_flashlightpose.h" // H9: another player's right arm holding the ARP Flashlight, the torch in his fist
#include "h9_shielding.h" // H9: combat shielding
#include "h9_gestures.h" // H9: the MG42's arm gestures on players' models (cl_h9_gestures)
#include "h9_parachute_view.h" // H9 Strategy: the canopy in a side's colour
#include "h9_vehcrew.h" // H9 Strategy: the people in the vehicles' seats (cl_h9_veh_crew)
#include "h9_gore.h" // H9: what a body lacks, and the limbs (cl_h9_gore)
#include "h9_ragdoll.h" // H9: dead bodies that fall (cl_h9_ragdoll)
#include "h9_npcgait.h" // H9: a creature in a TS player model walks with its legs and holds its weapon with its upper body (cl_h9_npc_gait)
#include "h9_hands.h" // H9: the generated first-person hands (h9_customhands 1)
#include "h9_ownweapons.h" // H9: the player's own weapon models over the custom hands copies
#include "../dlls/ts_weapon_info.h" // H9: which view models are the army guns' (ArmyGunShot)
#include "h9_aimview.h" // H9: H9Aim_Calm
#include "h9_bonenames.h"
#include "h9_sentside.h"
#include "h9_sidemark.h"
#include "parsemsg.h"

Vector g_tsPlayerGunAtt[MAX_PLAYERS_HUD][4];
float g_tsPlayerGunAttTime[MAX_PLAYERS_HUD];

const float* TS_PlayerGunAtt(int idx, int n)
{
	static Vector fallback;
	if (idx >= 1 && idx < MAX_PLAYERS_HUD && n >= 0 && n < 4 && g_tsPlayerGunAttTime[idx] > 0.0f)
		return g_tsPlayerGunAtt[idx][n];
	cl_entity_t* ent = gEngfuncs.GetEntityByIndex(idx);
	fallback = ent ? Vector(ent->origin) : Vector(0, 0, 0);
	return fallback;
}
// H9 Strategy: where an army gun's muzzle is in another's hands. No p_ model has attachments, and the player models' own are for a gun of one
// length: the end of the mesh in the right hand's bone is taken instead (its bones lie along the barrel). docs\STRATEGY.txt 10.2e
static Vector s_h9Muzzle[MAX_PLAYERS_HUD];
static float s_h9MuzzleTime[MAX_PLAYERS_HUD];

const float* H9_PlayerMuzzle(int idx)
{
	const bool fresh = idx >= 1 && idx < MAX_PLAYERS_HUD && s_h9MuzzleTime[idx] > 0 && fabs(gEngfuncs.GetClientTime() - s_h9MuzzleTime[idx]) < 0.25f;
	return fresh ? (const float*)s_h9Muzzle[idx] : nullptr;
}

static bool H9_GunMuzzle(const studiohdr_t* hdr, float (*bones)[3][4], float* out)
{
	const mstudiobone_t* b = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	int hand = 0;
	while (hand < hdr->numbones && 0 != strcmp(b[hand].name, "Bip01 DX Mano"))
		hand++;
	if (hand == hdr->numbones || hdr->numbodyparts < 1)
		return false;
	const mstudiobodyparts_t* part = (const mstudiobodyparts_t*)((const byte*)hdr + hdr->bodypartindex);
	float end = -9999;
	float sum[3] = {0, 0, 0};
	int n = 0;
	for (int pass = 0; pass < 2; pass++) // how far it reaches, then the middle of what is there
		for (int p = 0; p < hdr->numbodyparts; p++) // all of them: these guns' first part is empty
		{
			const mstudiomodel_t* mesh = (const mstudiomodel_t*)((const byte*)hdr + part[p].modelindex);
			const byte* of = (const byte*)hdr + mesh->vertinfoindex;
			const Vector* v = (const Vector*)((const byte*)hdr + mesh->vertindex);
			for (int i = 0; i < mesh->numverts; i++)
			{
				if (of[i] != hand)
					continue;
				if (pass == 0 && v[i][0] > end)
					end = v[i][0];
				if (pass == 1 && v[i][0] > end - 0.5f)
				{
					for (int k = 0; k < 3; k++)
						sum[k] += v[i][k];
					n++;
				}
			}
		}
	if (n == 0)
		return false;
	for (int k = 0; k < 3; k++)
		sum[k] /= n;
	VectorTransform(sum, bones[hand], out);
	return true;
}
#include "GameStudioModelRenderer.h"
#include "h9_rallyfx.h" // H9RallyFx_NoteExhaust
#include "h9_vehicle_view.h" // H9Veh_Controller: the local crew's turret and steered wheels
#include "h9_controller_calc.h" // h9ctl::Setting: the server's SetController, shared
#include "h9_weather.h" // H9Weather_Body: the breath in the cold
#include "h9_implantfx.h" // H9 adventure: the Sandevistan's afterimages, drawn as their owner
#include "h9_sheen.h" // H9: the rarity sheen on a rolled weapon, the view model's and the one others hold (cl_h9_rarity_sheen)
#include "h9_teampaint_view.h" // H9 Strategy: vehicles and buildings in their team's own colour (cl_h9_st_teamcolors)
#include "h9_medpack_fx.h" // H9 Strategy: the medpack's live back screen in the view model (H9Medpack_ViewBody)
extern "C" int CL_IsThirdPerson(); // in_camera.cpp
#include "ms/ms_charsel.h" // MSCharSel_IsFigure: the character screen's figures

extern cvar_t* tfc_newmodels;

extern extra_player_info_t g_PlayerExtraInfo[MAX_PLAYERS_HUD + 1];

// team colors for old TFC models
#define TEAM1_COLOR 150
#define TEAM2_COLOR 250
#define TEAM3_COLOR 45
#define TEAM4_COLOR 100

int m_nPlayerGaitSequences[MAX_PLAYERS];

// Global engine <-> studio model rendering code interface
engine_studio_api_t IEngineStudio;

/////////////////////
// Implementation of CStudioModelRenderer.h

// H9: the look of the dead players' bodies (kRenderFxDeadPlayer), by entity: a new body in the same entity has another player or another time of death
struct H9BodyLook
{
	int entity;
	int player;
	float animtime;
	float seen; // when it was last drawn: the one not seen for longest makes room
	model_t* model;
	int top, bottom;
	bool noted; // the server said how the body looked (H9Corpse): that look is the body's, whoever has its slot
	int skin, body;
};
static H9BodyLook s_bodyLooks[64];

// What the server says of a body's look (H9Corpse), by entity, until the body is first drawn. The game draws a body as its slot's player, and
// by the time it first sees the body the slot may be somebody else's, or empty
struct H9CorpseNote
{
	int entity;
	char model[32];
	int top, bottom, skin, body;
	float at;
	int player; // the player whose body drew by it first (0 until then): the note is not another player's
};
static H9CorpseNote s_corpseNotes[64];
// A note stays as long as a body of roleplay may lie (it carries what its player had, minutes): it is not used up by the first draw, because
// the look kept for the body is built again whenever the body's draw key moves, and by then its slot may be nobody's
const float CORPSE_NOTE_SECONDS = 1800.0f;

static int MsgFunc_H9Corpse(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	BEGIN_READ(pbuf, iSize);
	H9CorpseNote n;
	memset(&n, 0, sizeof(n));
	n.entity = READ_SHORT();
	const char* m = READ_STRING();
	n.top = READ_BYTE();
	n.bottom = READ_BYTE();
	n.skin = READ_BYTE();
	n.body = READ_BYTE();
	n.at = gEngfuncs.GetClientTime();
	// a model's name only: letters, digits, _ and -, as the server's userinfo has it
	int k = 0;
	for (; m != NULL && m[k] != 0 && k < 31; k++)
	{
		const char c = m[k];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
		{
			k = 0;
			break;
		}
		n.model[k] = c;
	}
	n.model[k] = 0;
	if (n.entity <= 0 || n.model[0] == 0)
		return 1;
	H9CorpseNote* use = &s_corpseNotes[0];
	for (H9CorpseNote& c : s_corpseNotes)
	{
		if (c.entity == n.entity)
		{
			use = &c;
			break;
		}
		if (c.at < use->at)
			use = &c;
	}
	*use = n;
	// the body may have been drawn already, by its slot's look then: it is looked up again, with the note
	for (H9BodyLook& b : s_bodyLooks)
		if (b.entity == n.entity)
			memset(&b, 0, sizeof(b));
	return 1;
}

// from CHud::Init: the userinfo key that tells the server this game reads H9Corpse, and the message
void H9Corpse_Init()
{
	CVAR_CREATE("_h9corpse", "1", 0);
	gEngfuncs.pfnHookUserMsg("H9Corpse", MsgFunc_H9Corpse);
}
static H9BodyLook* s_bodyLook; // the body that is being drawn

// The look each player slot was last drawn with. Once its player has left, his userinfo is empty here, and the engine draws models/player.mdl for it (the man of the
// Black Mesa suit): his body, and he himself in the frames until the server's next word, keep this look instead
struct H9SlotLook
{
	model_t* model;
	int top, bottom;
};
static H9SlotLook s_slotLooks[MAX_PLAYERS_HUD + 1];

static model_t* H9SlotModel(int index)
{
	const player_info_t* info = IEngineStudio.PlayerInfo(index);
	if (index < 0 || index > MAX_PLAYERS_HUD || info == NULL)
		return IEngineStudio.SetupPlayerModel(index);
	H9SlotLook& slot = s_slotLooks[index];
	if (info->model[0] == 0 && info->name[0] == 0 && slot.model != NULL)
		return slot.model;
	model_t* model = IEngineStudio.SetupPlayerModel(index);
	slot.model = info->model[0] != 0 ? model : NULL;
	slot.top = info->topcolor;
	slot.bottom = info->bottomcolor;
	return model;
}

static H9BodyLook* H9BodyLook_Find(const cl_entity_t* ent, int player, float now)
{
	H9BodyLook* use = &s_bodyLooks[0];
	H9BodyLook was;
	memset(&was, 0, sizeof(was));
	for (H9BodyLook& b : s_bodyLooks)
	{
		if (b.entity == ent->index && b.player == player && b.animtime == ent->curstate.animtime)
		{
			b.seen = now;
			return &b;
		}
		// the same body a moment ago, whose draw key has moved: it keeps the look it had
		if (b.entity == ent->index && b.player == player && b.model != NULL && now - b.seen < 5.0f && b.seen >= was.seen)
			was = b;
		if (b.seen < use->seen)
			use = &b;
	}
	use->entity = ent->index;
	use->player = player;
	use->animtime = ent->curstate.animtime;
	use->seen = now;
	use->model = NULL;
	use->top = use->bottom = 0;
	use->noted = false;
	use->skin = use->body = 0;
	if (was.model != NULL)
	{
		use->model = was.model;
		use->top = was.top;
		use->bottom = was.bottom;
		use->skin = was.skin;
		use->body = was.body;
		use->noted = was.noted;
		return use;
	}
	H9CorpseNote* note = NULL;
	for (H9CorpseNote& n : s_corpseNotes)
		if (n.entity == ent->index && n.model[0] != 0 && (note == NULL || n.at > note->at))
			note = &n;
	if (note != NULL && now - note->at < CORPSE_NOTE_SECONDS && (note->player == 0 || note->player == player))
	{
		char path[96];
		snprintf(path, sizeof(path), "models/player/%s/%s.mdl", note->model, note->model);
		use->model = IEngineStudio.Mod_ForName(path, false);
		use->top = note->top;
		use->bottom = note->bottom;
		use->skin = note->skin;
		use->body = note->body;
		use->noted = use->model != NULL;
		if (use->noted)
			note->player = player;
	}
	return use;
}

// a new map: the models of the last one are gone
void H9BodyLook_Clear()
{
	if (H9VidInit_Resize())
		return;
	memset(s_bodyLooks, 0, sizeof(s_bodyLooks));
	memset(s_slotLooks, 0, sizeof(s_slotLooks));
	memset(s_corpseNotes, 0, sizeof(s_corpseNotes));
	s_bodyLook = NULL;
}

// H9 Strategy: the sentry kit, the satchel, the teleporter kit and the light rocket launcher in a player's hands (v_ and p_ models) wear his side's colours: a skin a side, 0 for neither.
// -1 for any other model.
int H9Board_SideOf(int slot); // vgui_ScorePanel.cpp
static int H9KitSkin(const model_t* model, const studiohdr_t* header, int slot)
{
	if (model == NULL || header == NULL || (strstr(model->name, "_sentrykit.mdl") == NULL && strstr(model->name, "_satchel.mdl") == NULL && strstr(model->name, "_teleporter.mdl") == NULL && strstr(model->name, "_lightrocket.mdl") == NULL))
		return -1;
	const int side = H9Board_SideOf(slot);
	return side < header->numskinfamilies ? side : 0;
}

// H9: an armed walker (h9_npcgait.cpp) being drawn: the sequence its upper body is in, and its spine bone; -1 none
static int s_h9NpcAim = -1, s_h9NpcSpine = -1;

// H9: a model under a ragdoll (h9_ragdoll.cpp) is checked against the view by a box that holds both its own box and the ragdoll's, so a
// body that lies away from its entity is not left out, and none is left out that would be drawn without a ragdoll. The engine's check
// (R_StudioComputeBBox) puts the model's box through the draw's rotation matrix: for the check alone that matrix is one that puts the
// box on the larger one (H9Ragdoll_ViewBox), and it is put back exactly as it was right after. The model, the entity, the view and the
// view model are not touched
static int H9RagdollCheckBBox(cl_entity_t* ent, int player, bool corpse, model_t* model, const studiohdr_t* header, float (*rot)[3][4])
{
	float check[3][4];
	const int how = H9Ragdoll_ViewBox(ent, player, corpse, model, header, *rot, check);
	if (how < 0)
		return IEngineStudio.StudioCheckBBox();
	if (how == 0)
		return 1;
	float was[3][4];
	memcpy(was, *rot, sizeof(was));
	memcpy(*rot, check, sizeof(check));
	const int seen = IEngineStudio.StudioCheckBBox();
	memcpy(*rot, was, sizeof(was));
	return seen;
}

/*
====================
Init

====================
*/
void CStudioModelRenderer::Init()
{
	// Set up some variables shared with engine
	m_pCvarHiModels = IEngineStudio.GetCvar("cl_himodels");
	m_pCvarDeveloper = IEngineStudio.GetCvar("developer");
	m_pCvarDrawEntities = IEngineStudio.GetCvar("r_drawentities");

	m_pChromeSprite = IEngineStudio.GetChromeSprite();

	IEngineStudio.GetModelCounters(&m_pStudioModelCount, &m_pModelsDrawn);

	// Get pointers to engine data structures
	m_pbonetransform = (float(*)[MAXSTUDIOBONES][3][4])IEngineStudio.StudioGetBoneTransform();
	m_plighttransform = (float(*)[MAXSTUDIOBONES][3][4])IEngineStudio.StudioGetLightTransform();
	m_paliastransform = (float(*)[3][4])IEngineStudio.StudioGetAliasTransform();
	m_protationmatrix = (float(*)[3][4])IEngineStudio.StudioGetRotationMatrix();
}

/*
====================
CStudioModelRenderer

====================
*/
CStudioModelRenderer::CStudioModelRenderer()
{
	m_fDoInterp = true;
	m_fGaitEstimation = true;
	m_pCurrentEntity = NULL;
	m_pCvarHiModels = NULL;
	m_pCvarDeveloper = NULL;
	m_pCvarDrawEntities = NULL;
	m_pChromeSprite = NULL;
	m_pStudioModelCount = NULL;
	m_pModelsDrawn = NULL;
	m_protationmatrix = NULL;
	m_paliastransform = NULL;
	m_pbonetransform = NULL;
	m_plighttransform = NULL;
	m_pStudioHeader = NULL;
	m_pBodyPart = NULL;
	m_pSubModel = NULL;
	m_pPlayerInfo = NULL;
	m_pRenderModel = NULL;
}

/*
====================
~CStudioModelRenderer

====================
*/
CStudioModelRenderer::~CStudioModelRenderer()
{
}

/*
====================
StudioCalcBoneAdj

====================
*/
void CStudioModelRenderer::StudioCalcBoneAdj(float dadt, float* adj, const byte* pcontroller1, const byte* pcontroller2, byte mouthopen)
{
	int i, j;
	float value;
	mstudiobonecontroller_t* pbonecontroller;

	pbonecontroller = (mstudiobonecontroller_t*)((byte*)m_pStudioHeader + m_pStudioHeader->bonecontrollerindex);

	for (j = 0; j < m_pStudioHeader->numbonecontrollers; j++)
	{
		i = pbonecontroller[j].index;
		if (i <= 3)
		{
			// check for 360% wrapping
			if ((pbonecontroller[j].type & STUDIO_RLOOP) != 0)
			{
				if (abs(pcontroller1[i] - pcontroller2[i]) > 128)
				{
					int a, b;
					a = (pcontroller1[j] + 128) % 256;
					b = (pcontroller2[j] + 128) % 256;
					value = ((a * dadt) + (b * (1 - dadt)) - 128) * (360.0 / 256.0) + pbonecontroller[j].start;
				}
				else
				{
					value = ((pcontroller1[i] * dadt + (pcontroller2[i]) * (1.0 - dadt))) * (360.0 / 256.0) + pbonecontroller[j].start;
				}
			}
			else
			{
				value = (pcontroller1[i] * dadt + pcontroller2[i] * (1.0 - dadt)) / 255.0;
				if (value < 0)
					value = 0;
				if (value > 1.0)
					value = 1.0;
				value = (1.0 - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
			}
			// H9 Strategy: the local crew's own vehicle: its turret as the seat that lays it sees it and its driver's steered wheels, given
			// in degrees and put through the server's own setting (CBaseAnimating::SetBoneController) unrounded, so they are finer than
			// the entity's byte and do not wait for it (h9_vehicle_view.cpp)
			float h9Degrees;
			if (H9Veh_Controller(m_pCurrentEntity, i, &h9Degrees))
			{
				const float start = pbonecontroller[j].start, end = pbonecontroller[j].end;
				const float setting = h9ctl::Setting(h9Degrees, start, end, pbonecontroller[j].type);
				if ((pbonecontroller[j].type & STUDIO_RLOOP) != 0)
					value = setting * (360.0 / 256.0) + start;
				else
					value = (1.0 - setting / 255.0) * start + (setting / 255.0) * end;
			}
			// Con_DPrintf( "%d %d %f : %f\n", m_pCurrentEntity->curstate.controller[j], m_pCurrentEntity->latched.prevcontroller[j], value, dadt );
		}
		else
		{
			value = mouthopen / 64.0;
			if (value > 1.0)
				value = 1.0;
			value = (1.0 - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
			// Con_DPrintf("%d %f\n", mouthopen, value );
		}
		switch (pbonecontroller[j].type & STUDIO_TYPES)
		{
		case STUDIO_XR:
		case STUDIO_YR:
		case STUDIO_ZR:
			adj[j] = value * (M_PI / 180.0);
			break;
		case STUDIO_X:
		case STUDIO_Y:
		case STUDIO_Z:
			adj[j] = value;
			break;
		}
	}
}


/*
====================
StudioCalcBoneQuaterion

====================
*/
void CStudioModelRenderer::StudioCalcBoneQuaterion(int frame, float s, mstudiobone_t* pbone, mstudioanim_t* panim, float* adj, float* q)
{
	int j, k;
	vec4_t q1, q2;
	Vector angle1, angle2;
	mstudioanimvalue_t* panimvalue;

	for (j = 0; j < 3; j++)
	{
		if (panim->offset[j + 3] == 0)
		{
			angle2[j] = angle1[j] = pbone->value[j + 3]; // default;
		}
		else
		{
			panimvalue = (mstudioanimvalue_t*)((byte*)panim + panim->offset[j + 3]);
			k = frame;
			// DEBUG
			if (panimvalue->num.total < panimvalue->num.valid)
				k = 0;
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
				// DEBUG
				if (panimvalue->num.total < panimvalue->num.valid)
					k = 0;
			}
			// Bah, missing blend!
			if (panimvalue->num.valid > k)
			{
				angle1[j] = panimvalue[k + 1].value;

				if (panimvalue->num.valid > k + 1)
				{
					angle2[j] = panimvalue[k + 2].value;
				}
				else
				{
					if (panimvalue->num.total > k + 1)
						angle2[j] = angle1[j];
					else
						angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
				}
			}
			else
			{
				angle1[j] = panimvalue[panimvalue->num.valid].value;
				if (panimvalue->num.total > k + 1)
				{
					angle2[j] = angle1[j];
				}
				else
				{
					angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
				}
			}
			angle1[j] = pbone->value[j + 3] + angle1[j] * pbone->scale[j + 3];
			angle2[j] = pbone->value[j + 3] + angle2[j] * pbone->scale[j + 3];
		}

		if (pbone->bonecontroller[j + 3] != -1)
		{
			angle1[j] += adj[pbone->bonecontroller[j + 3]];
			angle2[j] += adj[pbone->bonecontroller[j + 3]];
		}
	}

	if (!VectorCompare(angle1, angle2))
	{
		AngleQuaternion(angle1, q1);
		AngleQuaternion(angle2, q2);
		QuaternionSlerp(q1, q2, s, q);
	}
	else
	{
		AngleQuaternion(angle1, q);
	}
}

/*
====================
StudioCalcBonePosition

====================
*/
void CStudioModelRenderer::StudioCalcBonePosition(int frame, float s, mstudiobone_t* pbone, mstudioanim_t* panim, float* adj, float* pos)
{
	int j, k;
	mstudioanimvalue_t* panimvalue;

	for (j = 0; j < 3; j++)
	{
		pos[j] = pbone->value[j]; // default;
		if (panim->offset[j] != 0)
		{
			panimvalue = (mstudioanimvalue_t*)((byte*)panim + panim->offset[j]);
			/*
			if (i == 0 && j == 0)
				Con_DPrintf("%d  %d:%d  %f\n", frame, panimvalue->num.valid, panimvalue->num.total, s );
			*/

			k = frame;
			// DEBUG
			if (panimvalue->num.total < panimvalue->num.valid)
				k = 0;
			// find span of values that includes the frame we want
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
				// DEBUG
				if (panimvalue->num.total < panimvalue->num.valid)
					k = 0;
			}
			// if we're inside the span
			if (panimvalue->num.valid > k)
			{
				// and there's more data in the span
				if (panimvalue->num.valid > k + 1)
				{
					pos[j] += (panimvalue[k + 1].value * (1.0 - s) + s * panimvalue[k + 2].value) * pbone->scale[j];
				}
				else
				{
					pos[j] += panimvalue[k + 1].value * pbone->scale[j];
				}
			}
			else
			{
				// are we at the end of the repeating values section and there's another section with data?
				if (panimvalue->num.total <= k + 1)
				{
					pos[j] += (panimvalue[panimvalue->num.valid].value * (1.0 - s) + s * panimvalue[panimvalue->num.valid + 2].value) * pbone->scale[j];
				}
				else
				{
					pos[j] += panimvalue[panimvalue->num.valid].value * pbone->scale[j];
				}
			}
		}
		if (pbone->bonecontroller[j] != -1 && adj)
		{
			pos[j] += adj[pbone->bonecontroller[j]];
		}
	}
}

/*
====================
StudioSlerpBones

====================
*/
void CStudioModelRenderer::StudioSlerpBones(vec4_t q1[], float pos1[][3], vec4_t q2[], float pos2[][3], float s)
{
	int i;
	vec4_t q3;
	float s1;

	if (s < 0)
		s = 0;
	else if (s > 1.0)
		s = 1.0;

	s1 = 1.0 - s;

	for (i = 0; i < m_pStudioHeader->numbones; i++)
	{
		QuaternionSlerp(q1[i], q2[i], s, q3);
		q1[i][0] = q3[0];
		q1[i][1] = q3[1];
		q1[i][2] = q3[2];
		q1[i][3] = q3[3];
		pos1[i][0] = pos1[i][0] * s1 + pos2[i][0] * s;
		pos1[i][1] = pos1[i][1] * s1 + pos2[i][1] * s;
		pos1[i][2] = pos1[i][2] * s1 + pos2[i][2] * s;
	}
}

/*
====================
StudioGetAnim

====================
*/
mstudioanim_t* CStudioModelRenderer::StudioGetAnim(model_t* m_pSubModel, mstudioseqdesc_t* pseqdesc)
{
	mstudioseqgroup_t* pseqgroup;
	cache_user_t* paSequences;

	pseqgroup = (mstudioseqgroup_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqgroupindex) + pseqdesc->seqgroup;

	if (pseqdesc->seqgroup == 0)
	{
		return (mstudioanim_t*)((byte*)m_pStudioHeader + pseqdesc->animindex);
	}

	paSequences = (cache_user_t*)m_pSubModel->submodels;

	if (paSequences == NULL)
	{
		paSequences = (cache_user_t*)IEngineStudio.Mem_Calloc(16, sizeof(cache_user_t)); // UNDONE: leak!
		m_pSubModel->submodels = (dmodel_t*)paSequences;
	}

	if (!IEngineStudio.Cache_Check((struct cache_user_s*)&(paSequences[pseqdesc->seqgroup])))
	{
		gEngfuncs.Con_DPrintf("loading %s\n", pseqgroup->name);
		IEngineStudio.LoadCacheFile(pseqgroup->name, (struct cache_user_s*)&paSequences[pseqdesc->seqgroup]);
	}
	return (mstudioanim_t*)((byte*)paSequences[pseqdesc->seqgroup].data + pseqdesc->animindex);
}

/*
====================
StudioPlayerBlend

====================
*/
void CStudioModelRenderer::StudioPlayerBlend(mstudioseqdesc_t* pseqdesc, int* pBlend, float* pPitch)
{
	// calc up/down pointing
	*pBlend = (*pPitch * 3);
	if (*pBlend < pseqdesc->blendstart[0])
	{
		*pPitch -= pseqdesc->blendstart[0] / 3.0;
		*pBlend = 0;
	}
	else if (*pBlend > pseqdesc->blendend[0])
	{
		*pPitch -= pseqdesc->blendend[0] / 3.0;
		*pBlend = 255;
	}
	else
	{
		if (pseqdesc->blendend[0] - pseqdesc->blendstart[0] < 0.1) // catch qc error
			*pBlend = 127;
		else
			*pBlend = 255 * (*pBlend - pseqdesc->blendstart[0]) / (pseqdesc->blendend[0] - pseqdesc->blendstart[0]);
		*pPitch = 0;
	}
}

/*
====================
StudioSetUpTransform

====================
*/
void CStudioModelRenderer::StudioSetUpTransform(bool trivial_accept)
{
	int i;
	Vector angles;
	Vector modelpos;

	// tweek model origin
	//for (i = 0; i < 3; i++)
	//	modelpos[i] = m_pCurrentEntity->origin[i];

	VectorCopy(m_pCurrentEntity->origin, modelpos);

	// TODO: should really be stored with the entity instead of being reconstructed
	// TODO: should use a look-up table
	// TODO: could cache lazily, stored in the entity
	angles[ROLL] = m_pCurrentEntity->curstate.angles[ROLL];
	angles[PITCH] = m_pCurrentEntity->curstate.angles[PITCH];
	angles[YAW] = m_pCurrentEntity->curstate.angles[YAW];

	//Con_DPrintf("Angles %4.2f prev %4.2f for %i\n", angles[PITCH], m_pCurrentEntity->index);
	//Con_DPrintf("movetype %d %d\n", m_pCurrentEntity->movetype, m_pCurrentEntity->aiment );
	if (m_pCurrentEntity->curstate.movetype == MOVETYPE_STEP)
	{
		float f = 0;
		float d;

		// don't do it if the goalstarttime hasn't updated in a while.

		// NOTE:  Because we need to interpolate multiplayer characters, the interpolation time limit
		//  was increased to 1.0 s., which is 2x the max lag we are accounting for.

		if ((m_clTime < m_pCurrentEntity->curstate.animtime + 1.0f) &&
			(m_pCurrentEntity->curstate.animtime != m_pCurrentEntity->latched.prevanimtime))
		{
			f = (m_clTime - m_pCurrentEntity->curstate.animtime) / (m_pCurrentEntity->curstate.animtime - m_pCurrentEntity->latched.prevanimtime);
			//Con_DPrintf("%4.2f %.2f %.2f\n", f, m_pCurrentEntity->curstate.animtime, m_clTime);
		}

		if (m_fDoInterp)
		{
			// ugly hack to interpolate angle, position. current is reached 0.1 seconds after being set
			f = f - 1.0;
		}
		else
		{
			f = 0;
		}

		const auto pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pCurrentEntity->curstate.sequence;

		if ((pseqdesc->motiontype & STUDIO_LX) != 0 || (m_pCurrentEntity->curstate.eflags & EFLAG_SLERP) != 0)
		{
			for (i = 0; i < 3; i++)
			{
				modelpos[i] += (m_pCurrentEntity->origin[i] - m_pCurrentEntity->latched.prevorigin[i]) * f;
			}
		}

		// NOTE:  Because multiplayer lag can be relatively large, we don't want to cap
		//  f at 1.5 anymore.
		//if (f > -1.0 && f < 1.5) {}

		//			Con_DPrintf("%.0f %.0f\n",m_pCurrentEntity->msg_angles[0][YAW], m_pCurrentEntity->msg_angles[1][YAW] );
		for (i = 0; i < 3; i++)
		{
			float ang1, ang2;

			ang1 = m_pCurrentEntity->angles[i];
			ang2 = m_pCurrentEntity->latched.prevangles[i];

			d = ang1 - ang2;
			if (d > 180)
			{
				d -= 360;
			}
			else if (d < -180)
			{
				d += 360;
			}

			angles[i] += d * f;
		}
		//Con_DPrintf("%.3f \n", f );
	}
	else if (m_pCurrentEntity->curstate.movetype != MOVETYPE_NONE)
	{
		VectorCopy(m_pCurrentEntity->angles, angles);
	}

	//Con_DPrintf("%.0f %0.f %0.f\n", modelpos[0], modelpos[1], modelpos[2] );
	//Con_DPrintf("%.0f %0.f %0.f\n", angles[0], angles[1], angles[2] );

	angles[PITCH] = -angles[PITCH];
	AngleMatrix(angles, (*m_protationmatrix));

	if (0 == IEngineStudio.IsHardware())
	{
		static float viewmatrix[3][4];

		VectorCopy(m_vRight, viewmatrix[0]);
		VectorCopy(m_vUp, viewmatrix[1]);
		VectorInverse(viewmatrix[1]);
		VectorCopy(m_vNormal, viewmatrix[2]);

		(*m_protationmatrix)[0][3] = modelpos[0] - m_vRenderOrigin[0];
		(*m_protationmatrix)[1][3] = modelpos[1] - m_vRenderOrigin[1];
		(*m_protationmatrix)[2][3] = modelpos[2] - m_vRenderOrigin[2];

		ConcatTransforms(viewmatrix, (*m_protationmatrix), (*m_paliastransform));

		// do the scaling up of x and y to screen coordinates as part of the transform
		// for the unclipped case (it would mess up clipping in the clipped case).
		// Also scale down z, so 1/z is scaled 31 bits for free, and scale down x and y
		// correspondingly so the projected x and y come out right
		// FIXME: make this work for clipped case too?
		if (trivial_accept)
		{
			for (i = 0; i < 4; i++)
			{
				(*m_paliastransform)[0][i] *= m_fSoftwareXScale *
											  (1.0 / (ZISCALE * 0x10000));
				(*m_paliastransform)[1][i] *= m_fSoftwareYScale *
											  (1.0 / (ZISCALE * 0x10000));
				(*m_paliastransform)[2][i] *= 1.0 / (ZISCALE * 0x10000);
			}
		}
	}

	(*m_protationmatrix)[0][3] = modelpos[0];
	(*m_protationmatrix)[1][3] = modelpos[1];
	(*m_protationmatrix)[2][3] = modelpos[2];

	// H9: a burst head's gib is drawn at its scale (h9_gore.cpp, cl_h9_gore_gibscale)
	float h9GibScale;
	if (H9Gore_GibScale(m_pCurrentEntity, &h9GibScale))
		for (i = 0; i < 3; i++)
			for (int k = 0; k < 3; k++)
				(*m_protationmatrix)[i][k] *= h9GibScale;
}


/*
====================
StudioEstimateInterpolant

====================
*/
float CStudioModelRenderer::StudioEstimateInterpolant()
{
	float dadt = 1.0;

	if (m_fDoInterp && (m_pCurrentEntity->curstate.animtime >= m_pCurrentEntity->latched.prevanimtime + 0.01))
	{
		dadt = (m_clTime - m_pCurrentEntity->curstate.animtime) / 0.1;
		if (dadt > 2.0)
		{
			dadt = 2.0;
		}
	}
	return dadt;
}

/*
====================
StudioCalcRotations

====================
*/
void CStudioModelRenderer::StudioCalcRotations(float pos[][3], vec4_t* q, mstudioseqdesc_t* pseqdesc, mstudioanim_t* panim, float f)
{
	int i;
	int frame;
	mstudiobone_t* pbone;

	float s;
	float adj[MAXSTUDIOCONTROLLERS];
	float dadt;

	if (f > pseqdesc->numframes - 1)
	{
		f = 0; // bah, fix this bug with changing sequences too fast
	}
	// BUG ( somewhere else ) but this code should validate this data.
	// This could cause a crash if the frame # is negative, so we'll go ahead
	//  and clamp it here
	else if (f < -0.01)
	{
		f = -0.01;
	}

	frame = (int)f;

	// Con_DPrintf("%d %.4f %.4f %.4f %.4f %d\n", m_pCurrentEntity->curstate.sequence, m_clTime, m_pCurrentEntity->animtime, m_pCurrentEntity->frame, f, frame );

	// Con_DPrintf( "%f %f %f\n", m_pCurrentEntity->angles[ROLL], m_pCurrentEntity->angles[PITCH], m_pCurrentEntity->angles[YAW] );

	// Con_DPrintf("frame %d %d\n", frame1, frame2 );


	dadt = StudioEstimateInterpolant();
	s = (f - frame);

	// add in programtic controllers
	pbone = (mstudiobone_t*)((byte*)m_pStudioHeader + m_pStudioHeader->boneindex);

	StudioCalcBoneAdj(dadt, adj, m_pCurrentEntity->curstate.controller, m_pCurrentEntity->latched.prevcontroller, m_pCurrentEntity->mouth.mouthopen);

	for (i = 0; i < m_pStudioHeader->numbones; i++, pbone++, panim++)
	{
		StudioCalcBoneQuaterion(frame, s, pbone, panim, adj, q[i]);

		StudioCalcBonePosition(frame, s, pbone, panim, adj, pos[i]);
		// if (0 && i == 0)
		//	Con_DPrintf("%d %d %d %d\n", m_pCurrentEntity->curstate.sequence, frame, j, k );
	}

	if ((pseqdesc->motiontype & STUDIO_X) != 0)
	{
		pos[pseqdesc->motionbone][0] = 0.0;
	}
	if ((pseqdesc->motiontype & STUDIO_Y) != 0)
	{
		pos[pseqdesc->motionbone][1] = 0.0;
	}
	if ((pseqdesc->motiontype & STUDIO_Z) != 0)
	{
		pos[pseqdesc->motionbone][2] = 0.0;
	}

	s = 0 * ((1.0 - (f - (int)(f))) / (pseqdesc->numframes)) * m_pCurrentEntity->curstate.framerate;

	if ((pseqdesc->motiontype & STUDIO_LX) != 0)
	{
		pos[pseqdesc->motionbone][0] += s * pseqdesc->linearmovement[0];
	}
	if ((pseqdesc->motiontype & STUDIO_LY) != 0)
	{
		pos[pseqdesc->motionbone][1] += s * pseqdesc->linearmovement[1];
	}
	if ((pseqdesc->motiontype & STUDIO_LZ) != 0)
	{
		pos[pseqdesc->motionbone][2] += s * pseqdesc->linearmovement[2];
	}
}

/*
====================
Studio_FxTransform

====================
*/
void CStudioModelRenderer::StudioFxTransform(cl_entity_t* ent, float transform[3][4])
{
	switch (ent->curstate.renderfx)
	{
	case kRenderFxDistort:
	case kRenderFxHologram:
		if (gEngfuncs.pfnRandomLong(0, 49) == 0)
		{
			int axis = gEngfuncs.pfnRandomLong(0, 1);
			if (axis == 1) // Choose between x & z
				axis = 2;
			VectorScale(transform[axis], gEngfuncs.pfnRandomFloat(1, 1.484), transform[axis]);
		}
		else if (gEngfuncs.pfnRandomLong(0, 49) == 0)
		{
			float offset;
			int axis = gEngfuncs.pfnRandomLong(0, 1);
			if (axis == 1) // Choose between x & z
				axis = 2;
			offset = gEngfuncs.pfnRandomFloat(-10, 10);
			transform[gEngfuncs.pfnRandomLong(0, 2)][3] += offset;
		}
		break;
	case kRenderFxExplode:
	{
		float scale;

		scale = 1.0 + (m_clTime - ent->curstate.animtime) * 10.0;
		if (scale > 2) // Don't blow up more than 200%
			scale = 2;
		transform[0][1] *= scale;
		transform[1][1] *= scale;
		transform[2][1] *= scale;
	}
	break;
	}
}

/*
====================
StudioEstimateFrame

====================
*/
float CStudioModelRenderer::StudioEstimateFrame(mstudioseqdesc_t* pseqdesc)
{
	double dfdt, f;

	if (m_fDoInterp)
	{
		if (m_clTime < m_pCurrentEntity->curstate.animtime)
		{
			dfdt = 0;
		}
		else
		{
			dfdt = (m_clTime - m_pCurrentEntity->curstate.animtime) * m_pCurrentEntity->curstate.framerate * pseqdesc->fps;
		}
	}
	else
	{
		dfdt = 0;
	}

	if (pseqdesc->numframes <= 1)
	{
		f = 0;
	}
	else
	{
		f = (m_pCurrentEntity->curstate.frame * (pseqdesc->numframes - 1)) / 256.0;
	}

	f += dfdt;

	if ((pseqdesc->flags & STUDIO_LOOPING) != 0)
	{
		if (pseqdesc->numframes > 1)
		{
			f -= (int)(f / (pseqdesc->numframes - 1)) * (pseqdesc->numframes - 1);
		}
		if (f < 0)
		{
			f += (pseqdesc->numframes - 1);
		}
	}
	else
	{
		if (f >= pseqdesc->numframes - 1.001)
		{
			f = pseqdesc->numframes - 1.001;
		}
		if (f < 0.0)
		{
			f = 0.0;
		}
	}
	return f;
}

// H9 Strategy: a shot's sequence on an army gun's view model (its stock file, a hands copy or the player's own). Such a shot starts at its
// first frame, with no 0.2 s blend from the idle, or the first shot's kick would be half gone before it is seen.
static bool ArmyGunShot(const model_t* model, const char* label)
{
	if (model == nullptr || strstr(label, "shoot") == nullptr)
		return false;
	if (strstr(model->name, "/v_quarrel.mdl") != nullptr) // and its rocket launcher
		return true;
	const size_t len = strlen(model->name);
	for (int i = TSW_HALCYON; TS_IsArmyGun(i); i++)
	{
		const char* view = get_weapon_info((tsweapon_t)i)->pszViewModel; // models/h9/v_<gun>.mdl
		const char* file = view != nullptr ? strchr(view, '/') : nullptr;
		const size_t tail = file != nullptr ? strlen(file) : 0;
		if (tail != 0 && len >= tail && 0 == stricmp(model->name + len - tail, file))
			return true;
	}
	return false;
}

/*
====================
StudioSetupBones

====================
*/
void CStudioModelRenderer::StudioSetupBones()
{
	int i;
	double f;

	mstudiobone_t* pbones;
	mstudioseqdesc_t* pseqdesc;
	mstudioanim_t* panim;

	static float pos[MAXSTUDIOBONES][3];
	static vec4_t q[MAXSTUDIOBONES];
	float bonematrix[3][4];

	static float pos2[MAXSTUDIOBONES][3];
	static vec4_t q2[MAXSTUDIOBONES];
	static float pos3[MAXSTUDIOBONES][3];
	static vec4_t q3[MAXSTUDIOBONES];
	static float pos4[MAXSTUDIOBONES][3];
	static vec4_t q4[MAXSTUDIOBONES];

	if (m_pCurrentEntity->curstate.sequence >= m_pStudioHeader->numseq)
	{
		m_pCurrentEntity->curstate.sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pCurrentEntity->curstate.sequence;

	// always want new gait sequences to start on frame zero
	/*	if ( m_pPlayerInfo )
	{
		int playerNum = m_pCurrentEntity->index - 1;

		// new jump gaitsequence?  start from frame zero
		if ( m_nPlayerGaitSequences[ playerNum ] != m_pPlayerInfo->gaitsequence )
		{
	//		m_pPlayerInfo->gaitframe = 0.0;
			gEngfuncs.Con_Printf( "Setting gaitframe to 0\n" );
		}

		m_nPlayerGaitSequences[ playerNum ] = m_pPlayerInfo->gaitsequence;
//		gEngfuncs.Con_Printf( "index: %d     gaitsequence: %d\n",playerNum, m_pPlayerInfo->gaitsequence);
	}
*/
	f = StudioEstimateFrame(pseqdesc);

	if (m_pCurrentEntity->latched.prevframe > f)
	{
		//Con_DPrintf("%f %f\n", m_pCurrentEntity->prevframe, f );
	}

	panim = StudioGetAnim(m_pRenderModel, pseqdesc);
	StudioCalcRotations(pos, q, pseqdesc, panim, f);

	if (pseqdesc->numblends > 1)
	{
		float s;
		float dadt;

		panim += m_pStudioHeader->numbones;
		StudioCalcRotations(pos2, q2, pseqdesc, panim, f);

		dadt = StudioEstimateInterpolant();
		s = (m_pCurrentEntity->curstate.blending[0] * dadt + m_pCurrentEntity->latched.prevblending[0] * (1.0 - dadt)) / 255.0;

		StudioSlerpBones(q, pos, q2, pos2, s);

		if (pseqdesc->numblends == 4)
		{
			panim += m_pStudioHeader->numbones;
			StudioCalcRotations(pos3, q3, pseqdesc, panim, f);

			panim += m_pStudioHeader->numbones;
			StudioCalcRotations(pos4, q4, pseqdesc, panim, f);

			s = (m_pCurrentEntity->curstate.blending[0] * dadt + m_pCurrentEntity->latched.prevblending[0] * (1.0 - dadt)) / 255.0;
			StudioSlerpBones(q3, pos3, q4, pos4, s);

			s = (m_pCurrentEntity->curstate.blending[1] * dadt + m_pCurrentEntity->latched.prevblending[1] * (1.0 - dadt)) / 255.0;
			StudioSlerpBones(q, pos, q3, pos3, s);
		}
	}

	// H9 Strategy: an army gun's shot while its owner aims shows a part of its movement only, or the gun would stand in front of the target
	// until it comes down (h9_aim.h calm). What is left out goes toward the first idle's first frame.
	if (m_pCurrentEntity == gEngfuncs.GetViewModel() && H9Aim_Calm() > 0 && ArmyGunShot(m_pRenderModel, pseqdesc->label))
	{
		mstudioseqdesc_t* idle = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex);
		StudioCalcRotations(pos2, q2, idle, StudioGetAnim(m_pRenderModel, idle), 0);
		StudioSlerpBones(q, pos, q2, pos2, H9Aim_Calm());
	}

	// ENGINE-COMPAT SHIM (cont.81): xash's CL_CompareTimestamps treats animtime deltas
	// <= 1ms as "unchanged", and its sequence-change latch only runs when animtime changed —
	// so on a high-fps listen server the latch RANDOMLY misses a swap and the 0.2s pose
	// blend can't engage (GoldSrc's 100fps server cap means the original always latches).
	// Re-latch client-side when the engine missed it. Presentation only — no wire/behavior
	// change; the mod-DLL side is decompile-verified byte-equivalent to the original.
	if (m_pCurrentEntity->player || m_bH9Body)
	{
		static int s_lastSeq[64];
		static bool s_init;
		if (!s_init)
		{
			for (int i = 0; i < 64; i++)
				s_lastSeq[i] = -1;
			s_init = true;
		}
		int idx = m_pCurrentEntity->index & 63;
		if (s_lastSeq[idx] >= 0 && m_pCurrentEntity->curstate.sequence != s_lastSeq[idx])
		{
			// the engine latched iff prevsequence points at what we saw last AND the stamp is fresh
			if (m_pCurrentEntity->latched.prevsequence != s_lastSeq[idx] ||
				m_pCurrentEntity->latched.sequencetime + 0.2 <= m_clTime)
			{
				m_pCurrentEntity->latched.prevsequence = s_lastSeq[idx];
				m_pCurrentEntity->latched.sequencetime = m_clTime - 0.001;
			}
		}
		s_lastSeq[idx] = m_pCurrentEntity->curstate.sequence;
	}

	if (m_fDoInterp &&
		0 != m_pCurrentEntity->latched.sequencetime &&
		(m_pCurrentEntity->latched.sequencetime + 0.2 > m_clTime) &&
		(m_pCurrentEntity->latched.prevsequence < m_pStudioHeader->numseq) &&
		!(m_pCurrentEntity == gEngfuncs.GetViewModel() && ArmyGunShot(m_pRenderModel, pseqdesc->label)))
	{
		// blend from last sequence
		static float pos1b[MAXSTUDIOBONES][3];
		static vec4_t q1b[MAXSTUDIOBONES];
		float s;

		if (m_pCurrentEntity->latched.prevsequence >= m_pStudioHeader->numseq)
		{
			m_pCurrentEntity->latched.prevsequence = 0;
		}

		pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pCurrentEntity->latched.prevsequence;
		panim = StudioGetAnim(m_pRenderModel, pseqdesc);
		// clip prevframe
		StudioCalcRotations(pos1b, q1b, pseqdesc, panim, m_pCurrentEntity->latched.prevframe);

		if (pseqdesc->numblends > 1)
		{
			panim += m_pStudioHeader->numbones;
			StudioCalcRotations(pos2, q2, pseqdesc, panim, m_pCurrentEntity->latched.prevframe);

			s = (m_pCurrentEntity->latched.prevseqblending[0]) / 255.0;
			StudioSlerpBones(q1b, pos1b, q2, pos2, s);

			if (pseqdesc->numblends == 4)
			{
				panim += m_pStudioHeader->numbones;
				StudioCalcRotations(pos3, q3, pseqdesc, panim, m_pCurrentEntity->latched.prevframe);

				panim += m_pStudioHeader->numbones;
				StudioCalcRotations(pos4, q4, pseqdesc, panim, m_pCurrentEntity->latched.prevframe);

				s = (m_pCurrentEntity->latched.prevseqblending[0]) / 255.0;
				StudioSlerpBones(q3, pos3, q4, pos4, s);

				s = (m_pCurrentEntity->latched.prevseqblending[1]) / 255.0;
				StudioSlerpBones(q1b, pos1b, q3, pos3, s);
			}
		}

		s = 1.0 - (m_clTime - m_pCurrentEntity->latched.sequencetime) / 0.2;
		StudioSlerpBones(q, pos, q1b, pos1b, s);
	}
	else
	{
		//Con_DPrintf("prevframe = %4.2f\n", f);
		m_pCurrentEntity->latched.prevframe = f;
	}

	pbones = (mstudiobone_t*)((byte*)m_pStudioHeader + m_pStudioHeader->boneindex);

	// bounds checking
	if (m_pPlayerInfo)
	{
		if (m_pPlayerInfo->gaitsequence >= m_pStudioHeader->numseq)
		{
			m_pPlayerInfo->gaitsequence = 0;
		}
	}

	// calc gait animation
	if (m_pPlayerInfo && m_pPlayerInfo->gaitsequence != 0)
	{
		if (m_pPlayerInfo->gaitsequence >= m_pStudioHeader->numseq)
		{
			m_pPlayerInfo->gaitsequence = 0;
		}

		pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pPlayerInfo->gaitsequence;

		panim = StudioGetAnim(m_pRenderModel, pseqdesc);
		StudioCalcRotations(pos2, q2, pseqdesc, panim, m_pPlayerInfo->gaitframe);

		// TS: snapshot the ORIGINAL torso root orientation BEFORE the loop overwrites q[0]
		// with the gait root — the split re-base measures the yaw delta against it.
		vec4_t q_torso_root;
		memcpy(q_torso_root, q[0], sizeof(vec4_t));

		for (i = 0; i < m_pStudioHeader->numbones; i++)
		{
			auto bone = &pbones[i];

			// TS: the player skeletons are ITALIAN-boned ("Bip01 Dorso" = Spine). The original
			// client.dll (StudioSetupBones, FUN_10031080) copies the gait pose into every bone up
			// to the first "Bip01 Dorso"/"Bip01 Spine", then RE-BASES that split bone's yaw and
			// STOPS — it does NOT just leave the torso pose there. The re-base cancels the gait yaw
			// that the parent chain injected, so the upper body follows the torso (aim) facing
			// instead of the legs' movement direction. Without it, the spine bone kept its
			// torso-authored local pose atop a gait-rotated parent → the whole upper body was
			// double-rotated → the visible spine kink while moving with melee.
			if (0 == strcmp(bone->name, "Bip01 Spine") || 0 == strcmp(bone->name, "Bip01 Dorso"))
			{
				float angRoot[3], angCur[3], angBone[3];

				QuaternionAngles(q_torso_root, angRoot); // yaw of the ORIGINAL torso root
				QuaternionAngles(q[0], angCur);          // yaw of the CURRENT root == gait root (copied at i==0)
				float yawDelta = angRoot[2] - angCur[2]; // torso_yaw - gait_yaw   (index 2 = yaw)

				QuaternionAngles(q[i], angBone);         // the spine bone's torso-authored pose
				angBone[0] += yawDelta;                  // inject the yaw delta into the spine's local roll (index 0)
				AngleQuaternion(angBone, q[i]);          // write the re-based spine quat back

				break;                                   // bones after the spine keep their torso pose
			}

			memcpy(pos[i], pos2[i], sizeof(pos[i]));
			memcpy(q[i], q2[i], sizeof(q[i]));
		}
	}

	// H9: an armed walker (h9_npcgait.cpp, cl_h9_npc_gait): the legs keep the walk, the upper body is the weapon's aim pose, its frame
	// running on at its own speed and its blend from blending[0], split at the spine as a player's gait is above
	if (s_h9NpcAim >= 0 && s_h9NpcAim < m_pStudioHeader->numseq && m_pPlayerInfo == NULL)
	{
		mstudioseqdesc_t* aimdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + s_h9NpcAim;
		mstudioanim_t* aimanim = StudioGetAnim(m_pRenderModel, aimdesc);
		const float aimframe = aimdesc->numframes > 1 && aimdesc->fps > 0 ? (float)fmod(m_clTime * aimdesc->fps, (double)(aimdesc->numframes - 1)) : 0.0f;
		StudioCalcRotations(pos2, q2, aimdesc, aimanim, aimframe);
		if (aimdesc->numblends > 1)
		{
			aimanim += m_pStudioHeader->numbones;
			StudioCalcRotations(pos3, q3, aimdesc, aimanim, aimframe);
			const float dadt = StudioEstimateInterpolant();
			const float s = (m_pCurrentEntity->curstate.blending[0] * dadt + m_pCurrentEntity->latched.prevblending[0] * (1.0 - dadt)) / 255.0;
			StudioSlerpBones(q2, pos2, q3, pos3, s);
		}
		h9npcgait::Split(
			m_pStudioHeader->numbones, s_h9NpcSpine, pos, q, pos2, q2, [](float* quat, float* angles) { QuaternionAngles(quat, angles); },
			[](float* angles, float* quat) { AngleQuaternion(angles, quat); });
	}

	// H9 Strategy: the gunship's gun under its nose, two bones turned by their names (h9_vehicle_view.cpp)
	float h9Yaw, h9Pitch;
	if (m_pPlayerInfo == NULL && H9Veh_ChinGun(m_pCurrentEntity, m_pRenderModel->name, StudioEstimateInterpolant(), &h9Yaw, &h9Pitch))
	{
		for (i = 0; i < m_pStudioHeader->numbones; i++)
		{
			const bool yaw = 0 == strcmp(pbones[i].name, "chin_yaw");
			if (!yaw && 0 != strcmp(pbones[i].name, "chin_pitch"))
				continue;
			float turn[3];
			QuaternionAngles(q[i], turn); // roll, pitch, yaw
			turn[yaw ? 2 : 1] += (yaw ? h9Yaw : -h9Pitch) * (float)(M_PI / 180.0);
			AngleQuaternion(turn, q[i]);
		}
	}

	// H9 rally: the local car's suspension (HL Rally, StudioModelRenderer.cpp:896-915): four bones found by their names get the trace's offset along z
	if (m_carShockOn)
	{
		static const char* const names[4] = {"SHOCK-RghFron", "SHOCK-LefFron", "SHOCK-LefBack", "SHOCK-RghBack"}; // = rallycam::kShockBone
		for (i = 0; i < m_pStudioHeader->numbones; i++)
			for (int k = 0; k < 4; k++)
				if (0 == stricmp(pbones[i].name, names[k]))
					pos[i][2] += m_carShock[k];
	}

	for (i = 0; i < m_pStudioHeader->numbones; i++)
	{
		const int parent = pbones[i].parent;

		QuaternionMatrix(q[i], bonematrix);

		bonematrix[0][3] = pos[i][0];
		bonematrix[1][3] = pos[i][1];
		bonematrix[2][3] = pos[i][2];

		if (parent == -1)
		{
			if (0 != IEngineStudio.IsHardware())
			{
				ConcatTransforms((*m_protationmatrix), bonematrix, (*m_pbonetransform)[i]);

				// MatrixCopy should be faster...
				//ConcatTransforms ((*m_protationmatrix), bonematrix, (*m_plighttransform)[i]);
				MatrixCopy((*m_pbonetransform)[i], (*m_plighttransform)[i]);
			}
			else
			{
				ConcatTransforms((*m_paliastransform), bonematrix, (*m_pbonetransform)[i]);
				ConcatTransforms((*m_protationmatrix), bonematrix, (*m_plighttransform)[i]);
			}

			// Apply client-side effects to the transformation matrix
			StudioFxTransform(m_pCurrentEntity, (*m_pbonetransform)[i]);
		}
		else if (parent >= 0 && parent < m_pStudioHeader->numbones)
		{
			ConcatTransforms((*m_pbonetransform)[parent], bonematrix, (*m_pbonetransform)[i]);
			ConcatTransforms((*m_plighttransform)[parent], bonematrix, (*m_plighttransform)[i]);
		}
	}
}


/*
====================
StudioSaveBones

====================
*/
void CStudioModelRenderer::StudioSaveBones()
{
	int i;

	mstudiobone_t* pbones;
	pbones = (mstudiobone_t*)((byte*)m_pStudioHeader + m_pStudioHeader->boneindex);

	m_nCachedBones = m_pStudioHeader->numbones;

	for (i = 0; i < m_pStudioHeader->numbones; i++)
	{
		strcpy(m_nCachedBoneNames[i], pbones[i].name);
		MatrixCopy((*m_pbonetransform)[i], m_rgCachedBoneTransform[i]);
		MatrixCopy((*m_plighttransform)[i], m_rgCachedLightTransform[i]);
	}
}


/*
====================
StudioMergeBones

====================
*/
void CStudioModelRenderer::StudioMergeBones(model_t* m_pSubModel)
{
	int i, j;
	double f;

	mstudiobone_t* pbones;
	mstudioseqdesc_t* pseqdesc;
	mstudioanim_t* panim;

	static float pos[MAXSTUDIOBONES][3];
	float bonematrix[3][4];
	static vec4_t q[MAXSTUDIOBONES];

	if (m_pCurrentEntity->curstate.sequence >= m_pStudioHeader->numseq)
	{
		m_pCurrentEntity->curstate.sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pCurrentEntity->curstate.sequence;

	f = StudioEstimateFrame(pseqdesc);

	if (m_pCurrentEntity->latched.prevframe > f)
	{
		//Con_DPrintf("%f %f\n", m_pCurrentEntity->prevframe, f );
	}

	panim = StudioGetAnim(m_pSubModel, pseqdesc);
	StudioCalcRotations(pos, q, pseqdesc, panim, f);

	pbones = (mstudiobone_t*)((byte*)m_pStudioHeader + m_pStudioHeader->boneindex);


	for (i = 0; i < m_pStudioHeader->numbones; i++)
	{
		// H9: a weapon's bones have the Italian names of TS's player models; a body with the English ones (MGS_Guard, Opfor, "soldier") had it
		// hang in the air where its own file puts it (h9_bonenames.h). Asked only when the body has no bone of the weapon's own name
		const char* h9Name = pbones[i].name;
		char h9Other[32];
		for (j = 0; j < m_nCachedBones && stricmp(h9Name, m_nCachedBoneNames[j]) != 0; j++)
			;
		if (j >= m_nCachedBones && h9bones::English(pbones[i].name, h9Other, sizeof(h9Other)))
			h9Name = h9Other;
		for (j = 0; j < m_nCachedBones; j++)
		{
			if (stricmp(h9Name, m_nCachedBoneNames[j]) == 0)
			{
				MatrixCopy(m_rgCachedBoneTransform[j], (*m_pbonetransform)[i]);
				MatrixCopy(m_rgCachedLightTransform[j], (*m_plighttransform)[i]);
				break;
			}
		}
		if (j >= m_nCachedBones)
		{
			QuaternionMatrix(q[i], bonematrix);

			bonematrix[0][3] = pos[i][0];
			bonematrix[1][3] = pos[i][1];
			bonematrix[2][3] = pos[i][2];

			if (pbones[i].parent == -1)
			{
				if (0 != IEngineStudio.IsHardware())
				{
					ConcatTransforms((*m_protationmatrix), bonematrix, (*m_pbonetransform)[i]);

					// MatrixCopy should be faster...
					//ConcatTransforms ((*m_protationmatrix), bonematrix, (*m_plighttransform)[i]);
					MatrixCopy((*m_pbonetransform)[i], (*m_plighttransform)[i]);
				}
				else
				{
					ConcatTransforms((*m_paliastransform), bonematrix, (*m_pbonetransform)[i]);
					ConcatTransforms((*m_protationmatrix), bonematrix, (*m_plighttransform)[i]);
				}

				// Apply client-side effects to the transformation matrix
				StudioFxTransform(m_pCurrentEntity, (*m_pbonetransform)[i]);
			}
			else
			{
				ConcatTransforms((*m_pbonetransform)[pbones[i].parent], bonematrix, (*m_pbonetransform)[i]);
				ConcatTransforms((*m_plighttransform)[pbones[i].parent], bonematrix, (*m_plighttransform)[i]);
			}
		}
	}
}


/*
====================
StudioDrawModel

====================
*/
bool CStudioModelRenderer::StudioDrawModel(int flags)
{
	alight_t lighting;
	Vector dir;

	// H9: the first-person body, a copy of the local player's entity without the player flag (h9_body.cpp); what
	// follows the local player is left out while the body is not drawn for a kick
	if (H9Body_IsBody(IEngineStudio.GetCurrentEntity()))
		return StudioDrawBody(flags);
	// H9 adventure: a figure of the character screen (ms/ms_charsel_figure.cpp)
	if (MSCharSel_IsFigure(IEngineStudio.GetCurrentEntity()))
		return StudioDrawMSFigure(flags);
	if (H9Gore_IsLimb(IEngineStudio.GetCurrentEntity()))
		return StudioDrawLimb(flags);
	if (H9VehCrew_IsCrew(IEngineStudio.GetCurrentEntity()))
		return StudioDrawCrew(flags);
	if (MSCharSel_IsUp() && IEngineStudio.GetCurrentEntity() == gEngfuncs.GetViewModel())
		return false; // no hands over the character screen
	if (IEngineStudio.GetCurrentEntity()->curstate.movetype == MOVETYPE_FOLLOW &&
		H9Body_HidesFollower(IEngineStudio.GetCurrentEntity()->curstate.aiment))
		return false;

	m_pCurrentEntity = IEngineStudio.GetCurrentEntity();
	IEngineStudio.GetTimes(&m_nFrameCount, &m_clTime, &m_clOldTime);
	IEngineStudio.GetViewInfo(m_vRenderOrigin, m_vUp, m_vRight, m_vNormal);
	IEngineStudio.GetAliasScale(&m_fSoftwareXScale, &m_fSoftwareYScale);

	// client.dll's StudioDrawModel (0x10031b3d): with the double fire rate powerup or a slow factor
	// away from 1 (outside 0.999..1.001), the view model animates at the slow factor times 3.5556 under
	// slow pause, 1.7143 under slow motion and 1.5 under double fire rate; the rate is worked out once
	// per frame, or again when the view model's animation restarts.
	{
		extern float g_flClientSlow;
		extern int g_iTSPowerups;
		static int s_rateFrame = -1;
		static float s_rateAnimtime = 0;
		static float s_rate = 1.0f;
		if (((g_iTSPowerups & 0x10) != 0 || g_flClientSlow < 0.999f || g_flClientSlow > 1.001f) &&
			m_pCurrentEntity == gEngfuncs.GetViewModel())
		{
			float rate = g_flClientSlow;
			if ((g_iTSPowerups & 8) != 0)
				rate *= 3.5555558f;
			if ((g_iTSPowerups & 1) != 0)
				rate *= 1.7142859f;
			if ((g_iTSPowerups & 0x10) != 0)
				rate *= 1.5f;
			if (s_rateFrame != m_nFrameCount || s_rateAnimtime + 0.001f < m_pCurrentEntity->curstate.animtime)
				s_rate = rate;
			m_pCurrentEntity->curstate.framerate = s_rate;
			s_rateAnimtime = m_pCurrentEntity->curstate.animtime;
			s_rateFrame = m_nFrameCount;
		}
	}

	// H9 adventure: a Sandevistan afterimage (h9_implantfx.cpp), a temporary entity drawn as its owner in the pose he had, in its green shell
	if (H9ImplantFx_IsGhost(m_pCurrentEntity))
	{
		entity_state_t ghost;
		if (!H9ImplantFx_GhostBegin(m_pCurrentEntity, m_nFrameCount, &ghost))
			return false;
		const bool save_interp = m_fDoInterp;
		m_fDoInterp = false;
		const bool result = StudioDrawPlayer(flags, &ghost);
		m_fDoInterp = save_interp;
		H9ImplantFx_GhostEnd();
		return result;
	}

	if (m_pCurrentEntity->curstate.renderfx == kRenderFxDeadPlayer)
	{
		entity_state_t deadplayer;

		bool result;
		bool save_interp;

		// TS contract (@0x70234): the dead player's INDEX rides rendercolor.r (renderamt is
		// the fade alpha 255 — the stock renderamt-as-index read returned false on it and the
		// corpse never drew: the round-8 vanishing body). Stock renderamt kept as a fallback.
		int deadIdx = m_pCurrentEntity->curstate.rendercolor.r;
		if (deadIdx <= 0 || deadIdx > gEngfuncs.GetMaxClients())
			deadIdx = m_pCurrentEntity->curstate.renderamt;
		if (deadIdx <= 0 || deadIdx > gEngfuncs.GetMaxClients())
			return false;

		// get copy of player
		deadplayer = *(IEngineStudio.GetPlayerState(deadIdx - 1));

		// clear weapon, movement state
		deadplayer.number = deadIdx;
		deadplayer.weaponmodel = 0;
		deadplayer.gaitsequence = 0;

		deadplayer.movetype = MOVETYPE_NONE;
		VectorCopy(m_pCurrentEntity->curstate.angles, deadplayer.angles);
		VectorCopy(m_pCurrentEntity->curstate.origin, deadplayer.origin);

		save_interp = m_fDoInterp;
		m_fDoInterp = false;

		// H9: the body keeps the model and colours its player had when it was first seen: he may be back in other clothes, or gone, while it still lies there
		s_bodyLook = H9BodyLook_Find(m_pCurrentEntity, deadIdx, gEngfuncs.GetClientTime());
		if (s_bodyLook != NULL && s_bodyLook->noted)
		{
			deadplayer.skin = s_bodyLook->skin;
			deadplayer.body = s_bodyLook->body;
		}

		// draw as though it were a player
		result = StudioDrawPlayer(flags, &deadplayer);

		s_bodyLook = NULL;
		m_fDoInterp = save_interp;
		return result;
	}

	m_pRenderModel = m_pCurrentEntity->model;
	// H9: the player's own weapon model over the server's custom hands copy, when his file is not the stock one (h9_ownweapons.cpp)
	if (m_pCurrentEntity == gEngfuncs.GetViewModel())
	{
		m_pRenderModel = H9OwnWeapons_ViewModel(m_pRenderModel);
		extern void H9ViewLog_ViewModel(const cl_entity_t* ent);
		H9ViewLog_ViewModel(m_pCurrentEntity); // H9: cl_h9_viewlog (h9_viewlog.cpp)
	}
	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);

	StudioSetUpTransform(false);

	// H9: a creature (h9_npcgait.cpp), and its body under a ragdoll (h9_ragdoll.cpp): never the view model or what follows
	const bool h9Creature = m_pCurrentEntity != gEngfuncs.GetViewModel() && m_pCurrentEntity->curstate.movetype != MOVETYPE_FOLLOW;
	if ((flags & STUDIO_RENDER) != 0)
	{
		const int h9Seen = h9Creature ? H9RagdollCheckBBox(m_pCurrentEntity, 0, false, m_pRenderModel, m_pStudioHeader, m_protationmatrix)
									  : IEngineStudio.StudioCheckBBox();
		// see if the bounding box lets us trivially reject, also sets
		if (0 == h9Seen)
			return false;

		(*m_pModelsDrawn)++;
		(*m_pStudioModelCount)++; // render data cache cookie

		if (m_pStudioHeader->numbodyparts == 0)
			return true;
	}

	if (m_pCurrentEntity->curstate.movetype == MOVETYPE_FOLLOW)
	{
		StudioMergeBones(m_pRenderModel);
	}
	else
	{
		// H9: a creature in a TS player model that walks with a weapon: its upper body holds it (h9_npcgait.cpp)
		s_h9NpcAim = h9Creature ? H9NpcGait_Upper(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader, &s_h9NpcSpine) : -1;
		StudioSetupBones();
		s_h9NpcAim = -1;
	}
	// H9: the view model's own legs (v_melee's kick) in front of the eyes are a kick (h9_body.cpp)
	if (m_pCurrentEntity == gEngfuncs.GetViewModel())
	{
		H9Body_NoteViewModel(m_pStudioHeader, *m_pbonetransform, m_nFrameCount, m_vRenderOrigin, m_vNormal, m_vRight, m_vUp);
		H9Blade_View(m_pStudioHeader, *m_pbonetransform, *m_plighttransform, *m_protationmatrix); // H9: the katana held where the fight has it
		// H9: a contextual animation on: the left arm leaves the weapon for it (h9_ctxanim.cpp, cl_h9_wrist)
		H9CtxAnim_View(m_pStudioHeader, *m_pbonetransform, *m_plighttransform, *m_protationmatrix);
	}
	// H9: a creature killed by a blow falls as a body (h9_ragdoll.cpp); H9Gore_Pose folds what is gone off it. Before the weather, so
	// what gathers on it and falls off it is where the body lies
	if (h9Creature)
		H9Ragdoll_Pose(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, 0, false, m_nFrameCount);
	if (h9Creature)
		H9VehCrew_NoteBones(m_pCurrentEntity, m_pStudioHeader, *m_pbonetransform, m_nFrameCount); // H9 Strategy: a vehicle: its crew sits on these
	H9Weather_Body(m_pCurrentEntity, m_pStudioHeader, *m_pbonetransform, false); // H9: a human out in the cold breathes (h9_weather.cpp)
	StudioSaveBones();

	// TS: attachments computed every draw (see StudioDrawPlayer note).
	StudioCalcAttachments();
	if (m_pCurrentEntity->index > 0)
	{
		cl_entity_t* ent = gEngfuncs.GetEntityByIndex(m_pCurrentEntity->index);
		memcpy(ent->attachment, m_pCurrentEntity->attachment, sizeof(Vector) * 4);
		H9Veh_NoteDrawn(m_pCurrentEntity, m_pStudioHeader->numattachments); // H9 Strategy: where a vehicle's exhaust is
	}
	if (m_pCurrentEntity->curstate.movetype == MOVETYPE_FOLLOW && (flags & STUDIO_RENDER) != 0)
	{
		// H9 Strategy: where an AI soldier's muzzle is
		extern bool TS_IsArmyGunModel(const model_t* m);
		extern void TS_NpcGunDrawn(int gun, const float* muzzle);
		float muzzle[3];
		if (TS_IsArmyGunModel(m_pCurrentEntity->model) && H9_GunMuzzle(m_pStudioHeader, *m_pbonetransform, muzzle))
			TS_NpcGunDrawn(m_pCurrentEntity->index, muzzle);
	}
	if ((flags & STUDIO_EVENTS) != 0)
	{
		IEngineStudio.StudioClientEvents();
	}

	if ((flags & STUDIO_RENDER) != 0)
	{
		lighting.plightvec = dir;
		H9TeamPaint_Begin(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader); // H9 Strategy: its team's paint; before H9Para_Tint, which tints what has none
		IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);

		IEngineStudio.StudioEntityLight(&lighting);
		H9Para_Tint(m_pCurrentEntity, &lighting);
		if (h9Creature)
			H9SideMark_Note(m_pCurrentEntity, m_pStudioHeader, m_pCurrentEntity->curstate.body, *m_pbonetransform, &lighting, H9SideMark_OfSoldier(m_pCurrentEntity), m_nFrameCount); // H9 Strategy: his side's mark

		// model and frame independant
		IEngineStudio.StudioSetupLighting(&lighting);

		// get remap colors

		const int h9Colours = h9sentside::Colours(m_pCurrentEntity->curstate.colormap); // H9 Strategy: a soldier's side is no colour
		m_nTopColor = h9Colours & 0xFF;
		m_nBottomColor = (h9Colours & 0xFF00) >> 8;


		IEngineStudio.StudioSetRemapColors(m_nTopColor, m_nBottomColor);

		// H9: while the first-person body shows, or its legs follow a kick, the view model's own kick legs (v_melee's
		// body) are left out of its draw: the body's legs are the ones seen (h9_body.cpp)
		const bool h9HideLegs = m_pCurrentEntity == gEngfuncs.GetViewModel() && H9Body_HidesViewLegs();
		if (h9HideLegs)
			H9Body_HideViewLegs(m_pStudioHeader, true);
		// H9: the view model's arms (and v_melee's kick legs) in the local player's own model's colours (h9_hands.cpp)
		const bool h9Hands = m_pCurrentEntity == gEngfuncs.GetViewModel();
		bool h9HandsShow = true; // false: its generated picture is not there yet
		if (h9Hands)
			h9HandsShow = H9Hands_Begin(m_pRenderModel, m_pStudioHeader);
		else // H9: what a creature's body lacks, and its wounds (h9_gore.cpp)
			H9Gore_Pose(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader, *m_pbonetransform, 0, false, m_nTopColor, m_nBottomColor);
		// H9: the rarity sheen of the weapon in the view model (h9_sheen.cpp; the renderer leaves the arms out)
		const bool h9Sheen = m_pCurrentEntity == gEngfuncs.GetViewModel() && H9Sheen_Begin(m_pCurrentEntity, H9Sheen_ViewPlayer(), m_clTime);
		// H9 Strategy: the medpack's back screen shows its charges and cooldown (a bodypart's submodel; h9_medpack_fx.cpp)
		if (m_pCurrentEntity == gEngfuncs.GetViewModel())
			H9Medpack_ViewBody(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader);
		// H9 Strategy: the sentry kit in his side's colours
		const int h9Kit = m_pCurrentEntity == gEngfuncs.GetViewModel() ? H9KitSkin(m_pRenderModel, m_pStudioHeader, H9Sheen_ViewPlayer()) : -1;
		const int h9Skin = m_pCurrentEntity->curstate.skin;
		if (h9Kit >= 0)
			m_pCurrentEntity->curstate.skin = h9Kit;
		if (h9HandsShow)
			StudioRenderModel();
		m_pCurrentEntity->curstate.skin = h9Skin;
		H9TeamPaint_End(m_pStudioHeader);
		if (h9Sheen)
			H9Sheen_End(m_pCurrentEntity);
		if (h9Hands)
		{
			H9Hands_End(m_pStudioHeader);
			H9CtxAnim_ViewGlow();
		}
		if (h9HideLegs)
			H9Body_HideViewLegs(m_pStudioHeader, false);

		// H9 rally mode: the interior's windscreen overlay, drawn again over the view model, added, on the same bones (HL Rally's rally_chrome,
		// StudioModelRenderer.cpp:2585-2627). Only for the interior the weapon's slot holds in a car.
		if (m_pCurrentEntity == gEngfuncs.GetViewModel())
		{
			model_t* chrome = H9RallyCam_InteriorChrome(m_pRenderModel);
			if (chrome != NULL)
			{
				studiohdr_t* chromeHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(chrome);
				if (chromeHeader != NULL)
				{
					IEngineStudio.GL_SetRenderMode(kRenderTransAdd);
					m_pStudioHeader = chromeHeader;
					IEngineStudio.StudioSetHeader(m_pStudioHeader);
					StudioMergeBones(chrome); // snaps to the bones of the model drawn (by name)
					StudioRenderModel();
					IEngineStudio.GL_SetRenderMode(kRenderNormal);
				}
			}
		}
	}

	return true;
}

/*
====================
StudioEstimateGait

====================
*/
void CStudioModelRenderer::StudioEstimateGait(entity_state_t* pplayer)
{
	float dt;
	Vector est_velocity;

	dt = (m_clTime - m_clOldTime);
	if (dt < 0)
		dt = 0;
	else if (dt > 1.0)
		dt = 1;

	if (dt == 0 || m_pPlayerInfo->renderframe == m_nFrameCount)
	{
		m_flGaitMovement = 0;
		return;
	}

	// VectorAdd( pplayer->velocity, pplayer->prediction_error, est_velocity );
	if (m_fGaitEstimation)
	{
		VectorSubtract(m_pCurrentEntity->origin, m_pPlayerInfo->prevgaitorigin, est_velocity);
		VectorCopy(m_pCurrentEntity->origin, m_pPlayerInfo->prevgaitorigin);
		m_flGaitMovement = Length(est_velocity);
		if (dt <= 0 || m_flGaitMovement / dt < 5)
		{
			m_flGaitMovement = 0;
			est_velocity[0] = 0;
			est_velocity[1] = 0;
		}
	}
	else
	{
		VectorCopy(pplayer->velocity, est_velocity);
		m_flGaitMovement = Length(est_velocity) * dt;
	}

	if (est_velocity[1] == 0 && est_velocity[0] == 0)
	{
		float flYawDiff = m_pCurrentEntity->angles[YAW] - m_pPlayerInfo->gaityaw;
		flYawDiff = flYawDiff - (int)(flYawDiff / 360) * 360;
		if (flYawDiff > 180)
			flYawDiff -= 360;
		if (flYawDiff < -180)
			flYawDiff += 360;

		if (dt < 0.25)
			flYawDiff *= dt * 4;
		else
			flYawDiff *= dt;

		m_pPlayerInfo->gaityaw += flYawDiff;
		m_pPlayerInfo->gaityaw = m_pPlayerInfo->gaityaw - (int)(m_pPlayerInfo->gaityaw / 360) * 360;

		m_flGaitMovement = 0;
	}
	else
	{
		m_pPlayerInfo->gaityaw = (atan2(est_velocity[1], est_velocity[0]) * 180 / M_PI);
		if (m_pPlayerInfo->gaityaw > 180)
			m_pPlayerInfo->gaityaw = 180;
		if (m_pPlayerInfo->gaityaw < -180)
			m_pPlayerInfo->gaityaw = -180;
	}
}

/*
====================
StudioProcessGait

====================
*/
void CStudioModelRenderer::StudioProcessGait(entity_state_t* pplayer)
{
	mstudioseqdesc_t* pseqdesc;
	float dt;
	int iBlend;
	float flYaw; // view direction relative to movement

	if (m_pCurrentEntity->curstate.sequence >= m_pStudioHeader->numseq)
	{
		m_pCurrentEntity->curstate.sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + m_pCurrentEntity->curstate.sequence;

	StudioPlayerBlend(pseqdesc, &iBlend, &m_pCurrentEntity->angles[PITCH]);

	m_pCurrentEntity->latched.prevangles[PITCH] = m_pCurrentEntity->angles[PITCH];
	m_pCurrentEntity->curstate.blending[0] = iBlend;
	m_pCurrentEntity->latched.prevblending[0] = m_pCurrentEntity->curstate.blending[0];
	m_pCurrentEntity->latched.prevseqblending[0] = m_pCurrentEntity->curstate.blending[0];

	// Con_DPrintf("%f %d\n", m_pCurrentEntity->angles[PITCH], m_pCurrentEntity->blending[0] );

	dt = (m_clTime - m_clOldTime);
	if (dt < 0)
		dt = 0;
	else if (dt > 1.0)
		dt = 1;
	// H9: a player drawn twice in a frame (the first-person body and its shadow pass, a mirror) steps once
	if (m_pPlayerInfo->renderframe == m_nFrameCount)
		dt = 0;

	StudioEstimateGait(pplayer);

	// Con_DPrintf("%f %f\n", m_pCurrentEntity->angles[YAW], m_pPlayerInfo->gaityaw );

	// calc side to side turning
	flYaw = m_pCurrentEntity->angles[YAW] - m_pPlayerInfo->gaityaw;
	flYaw = flYaw - (int)(flYaw / 360) * 360;
	if (flYaw < -180)
		flYaw = flYaw + 360;
	if (flYaw > 180)
		flYaw = flYaw - 360;

	if (flYaw > 120)
	{
		m_pPlayerInfo->gaityaw = m_pPlayerInfo->gaityaw - 180;
		m_flGaitMovement = -m_flGaitMovement;
		flYaw = flYaw - 180;
	}
	else if (flYaw < -120)
	{
		m_pPlayerInfo->gaityaw = m_pPlayerInfo->gaityaw + 180;
		m_flGaitMovement = -m_flGaitMovement;
		flYaw = flYaw + 180;
	}

	// adjust torso
	m_pCurrentEntity->curstate.controller[0] = ((flYaw / 4.0) + 30) / (60.0 / 255.0);
	m_pCurrentEntity->curstate.controller[1] = ((flYaw / 4.0) + 30) / (60.0 / 255.0);
	m_pCurrentEntity->curstate.controller[2] = ((flYaw / 4.0) + 30) / (60.0 / 255.0);
	m_pCurrentEntity->curstate.controller[3] = ((flYaw / 4.0) + 30) / (60.0 / 255.0);
	m_pCurrentEntity->latched.prevcontroller[0] = m_pCurrentEntity->curstate.controller[0];
	m_pCurrentEntity->latched.prevcontroller[1] = m_pCurrentEntity->curstate.controller[1];
	m_pCurrentEntity->latched.prevcontroller[2] = m_pCurrentEntity->curstate.controller[2];
	m_pCurrentEntity->latched.prevcontroller[3] = m_pCurrentEntity->curstate.controller[3];

	m_pCurrentEntity->angles[YAW] = m_pPlayerInfo->gaityaw;
	if (m_pCurrentEntity->angles[YAW] < -0)
		m_pCurrentEntity->angles[YAW] += 360;
	m_pCurrentEntity->latched.prevangles[YAW] = m_pCurrentEntity->angles[YAW];

	if (pplayer->gaitsequence >= m_pStudioHeader->numseq)
	{
		pplayer->gaitsequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)m_pStudioHeader + m_pStudioHeader->seqindex) + pplayer->gaitsequence;

	// calc gait frame
	if (pseqdesc->linearmovement[0] > 0)
	{
		m_pPlayerInfo->gaitframe += (m_flGaitMovement / pseqdesc->linearmovement[0]) * pseqdesc->numframes;
	}
	else
	{
		m_pPlayerInfo->gaitframe += pseqdesc->fps * dt;
	}

	// do modulo
	m_pPlayerInfo->gaitframe = m_pPlayerInfo->gaitframe - (int)(m_pPlayerInfo->gaitframe / pseqdesc->numframes) * pseqdesc->numframes;
	if (m_pPlayerInfo->gaitframe < 0)
		m_pPlayerInfo->gaitframe += pseqdesc->numframes;
}




/*
====================
StudioDrawPlayer

====================
*/
bool CStudioModelRenderer::StudioDrawPlayer(int flags, entity_state_t* pplayer)
{
	alight_t lighting;
	Vector dir;

	m_pCurrentEntity = IEngineStudio.GetCurrentEntity();
	IEngineStudio.GetTimes(&m_nFrameCount, &m_clTime, &m_clOldTime);
	IEngineStudio.GetViewInfo(m_vRenderOrigin, m_vUp, m_vRight, m_vNormal);
	IEngineStudio.GetAliasScale(&m_fSoftwareXScale, &m_fSoftwareYScale);

	m_nPlayerIndex = pplayer->number - 1;

	if (m_nPlayerIndex < 0 || m_nPlayerIndex >= gEngfuncs.GetMaxClients())
		return false;

	// H9 rally mode: a player whose box is a car's is drawn as the car (no human, no weapon); if the car's model cannot be had he is
	// drawn as a human as before.
	// (the state the engine hands over for a player is not always the one with his box: the local player's is the predicted one,
	// which HUD_ProcessPlayerState fills without mins and maxs, so the entity's own state and the local player's mode are asked too)
	cl_entity_t* h9Local = gEngfuncs.GetLocalPlayer();
	const bool h9LocalCar = h9Local != NULL && m_pCurrentEntity != NULL && h9Local->index == m_pCurrentEntity->index && H9RallyCam_LocalIsCar();
	if (h9LocalCar || H9RallyCar_IsCarState(pplayer) || H9RallyCar_IsCarEntity(m_pCurrentEntity))
	{
		H9RallyCarDraw car;
		if (H9RallyCar_Pose(m_pCurrentEntity, pplayer, car))
			return StudioDrawCar(flags, pplayer, car);
	}

	// TS DEATH CAM: the LOCAL player's body is built from PREDICTION (the live view angles),
	// so a server-side angle pin can't stop the dead body swiveling with the mouse — freeze
	// the drawn angles CLIENT-side at the death pose until the observer snap (round 8).
	{
		static Vector s_vDeadAngles;
		static bool s_bDeadLatch;
		cl_entity_t* local = gEngfuncs.GetLocalPlayer();
		extern int g_iUser1;
		if (local && pplayer->number == local->index)
		{
			if (gHUD.m_Health.m_iHealth <= 0 && g_iUser1 == 0)
			{
				if (!s_bDeadLatch)
				{
					s_vDeadAngles = m_pCurrentEntity->angles;
					s_bDeadLatch = true;
				}
				m_pCurrentEntity->angles = s_vDeadAngles;
				m_pCurrentEntity->curstate.angles = s_vDeadAngles;
				m_pCurrentEntity->latched.prevangles = s_vDeadAngles;
				pplayer->angles = s_vDeadAngles;
				pplayer->gaitsequence = 0;
			}
			else
				s_bDeadLatch = false;
		}
	}


	if (s_bodyLook != NULL && s_bodyLook->model != NULL)
		m_pRenderModel = s_bodyLook->model;
	else
		m_pRenderModel = H9SlotModel(m_nPlayerIndex); // H9: one who has left keeps his look


	if (m_pRenderModel == NULL)
		return false;

	if (s_bodyLook != NULL && s_bodyLook->model == NULL)
	{
		const H9SlotLook& slot = s_slotLooks[m_nPlayerIndex];
		s_bodyLook->model = m_pRenderModel;
		s_bodyLook->top = slot.top;
		s_bodyLook->bottom = slot.bottom;
	}

	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);

	// H9 first-person body: the gait is worked out from the predicted origin, the model is drawn pushed back from the
	// eyes (cl_h9_body_back), facing the view's yaw (so a kick goes out in front of the eyes) and looking level (so
	// looking down neither tilts it nor bends its spine under the eyes)
	if (m_bH9Body)
	{
		VectorCopy(H9Body_Origin(), m_pCurrentEntity->origin);
		m_pCurrentEntity->angles[PITCH] = 0;
		m_pCurrentEntity->angles[YAW] = H9Body_Yaw();
	}

	if (0 != pplayer->gaitsequence)
	{
		Vector orig_angles;
		m_pPlayerInfo = IEngineStudio.PlayerInfo(m_nPlayerIndex);

		VectorCopy(m_pCurrentEntity->angles, orig_angles);

		StudioProcessGait(pplayer);

		m_pPlayerInfo->gaitsequence = pplayer->gaitsequence;
		m_pPlayerInfo = NULL;

		if (m_bH9Body)
			H9Body_PushBack(m_pCurrentEntity->origin);
		StudioSetUpTransform(false);
		VectorCopy(orig_angles, m_pCurrentEntity->angles);
	}
	else
	{
		m_pCurrentEntity->curstate.controller[0] = 127;
		m_pCurrentEntity->curstate.controller[1] = 127;
		m_pCurrentEntity->curstate.controller[2] = 127;
		m_pCurrentEntity->curstate.controller[3] = 127;
		m_pCurrentEntity->latched.prevcontroller[0] = m_pCurrentEntity->curstate.controller[0];
		m_pCurrentEntity->latched.prevcontroller[1] = m_pCurrentEntity->curstate.controller[1];
		m_pCurrentEntity->latched.prevcontroller[2] = m_pCurrentEntity->curstate.controller[2];
		m_pCurrentEntity->latched.prevcontroller[3] = m_pCurrentEntity->curstate.controller[3];

		m_pPlayerInfo = IEngineStudio.PlayerInfo(m_nPlayerIndex);
		m_pPlayerInfo->gaitsequence = 0;

		if (m_bH9Body)
		{
			// a kick or a stunt plays the legs from the sequence: the gait waits where he stands and faces, so it takes
			// up again from there with no jump
			VectorCopy(m_pCurrentEntity->origin, m_pPlayerInfo->prevgaitorigin);
			m_pPlayerInfo->gaityaw = m_pCurrentEntity->angles[YAW];
			H9Body_PushBack(m_pCurrentEntity->origin);
		}
		StudioSetUpTransform(false);
	}

	if ((flags & STUDIO_RENDER) != 0)
	{
		// H9: a body under a ragdoll is checked by a box that holds the ragdoll's too (h9_ragdoll.cpp); never the first-person body
		const int h9Seen = !m_bH9Body ? H9RagdollCheckBBox(m_pCurrentEntity, m_nPlayerIndex + 1, s_bodyLook != NULL, m_pRenderModel, m_pStudioHeader,
											m_protationmatrix)
									  : IEngineStudio.StudioCheckBBox();
		// see if the bounding box lets us trivially reject, also sets
		if (0 == h9Seen)
		{
			// H9: the body out of view has still stepped the gait this frame; the self-shadow pass does not again
			if (m_bH9Body)
				IEngineStudio.PlayerInfo(m_nPlayerIndex)->renderframe = m_nFrameCount;
			m_pPlayerInfo = NULL; // H9: the next model drawn (the view model among them) is set up as no player's
			return false;
		}

		(*m_pModelsDrawn)++;
		(*m_pStudioModelCount)++; // render data cache cookie

		if (m_pStudioHeader->numbodyparts == 0)
		{
			m_pPlayerInfo = NULL;
			return true;
		}
	}

	m_pPlayerInfo = IEngineStudio.PlayerInfo(m_nPlayerIndex);
	StudioSetupBones();
	const bool h9Ctx = !m_bH9Body && s_bodyLook == NULL; // a living player's own model: the contextual animations may move it
	// H9 first-person body: through a kick the hips and legs are posed from the view model's kick legs; the head, the
	// neck, the arms, the spine over the cut and, while a sequence plays the legs, whatever comes near the eye fold
	// away, found by the skeleton's shape (h9_body.cpp, cl_h9_body_cut)
	if (m_bH9Body)
	{
		H9Shielding_Body(m_pStudioHeader, *m_pbonetransform, m_pCurrentEntity->origin); // where the wearer's own shell belongs, by the whole pose
		const bool h9Follow = H9Body_Retarget(m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_vRenderOrigin, m_vNormal, m_vRight, m_vUp);
		H9Body_FoldUpper(m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_vRenderOrigin, pplayer->gaitsequence == 0 && !h9Follow,
			h9Follow);
	}
	// H9: an arm gesture on (the MG42's reload or bipod, h9_gestures.cpp, cl_h9_gestures) added on top of the pose
	else
		H9Gestures_Apply(m_pCurrentEntity->index, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_pCurrentEntity->angles[YAW]);
	// H9: holding the ARP Flashlight, his right arm in the overhand hold and the other hanging, over whatever the model does
	// (h9_flashlightpose.cpp); before the contextual animations, so the wrist that comes up with a window still does. The look up is
	// the pitch the server sent (a third of the view's, made negative: TS_PlayerEye), not what the blend above left of it
	model_t* h9Held = (!m_bH9Body && 0 != pplayer->weaponmodel) ? IEngineStudio.GetModelByIndex(pplayer->weaponmodel) : NULL;
	const bool h9Torch = h9Held != NULL && H9FlashPose_IsTorch(h9Held->name);
	// H9: Strategy's tools (weapons 47, 48): their p_ models carry the tip (the torch's nozzle, the kit's lens) as attachments 0 and 1,
	// where the stroke's flame and the kit's light are drawn from (ev_ts.cpp EV_H9StWork reads the gun anchor)
	const bool h9StTool = h9Held != NULL && (strstr(h9Held->name, "h9/p_sapperstorch.mdl") != NULL || strstr(h9Held->name, "h9/p_buildkit.mdl") != NULL ||
		strstr(h9Held->name, "h9/p_medpack.mdl") != NULL); // and the medpack's nozzle, where its heal beam leaves (h9_medpack_fx.cpp)
	const float h9LookUp = m_pCurrentEntity->curstate.angles[PITCH] * 3.0f;
	if (h9Torch && s_bodyLook == NULL)
		H9FlashPose_Player(m_pCurrentEntity->index, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_pCurrentEntity->angles[YAW], h9LookUp);
	// H9: or a contextual animation (the wrist that comes up with an Apollo RP window, h9_ctxanim.cpp)
	if (h9Ctx)
	{
		H9CtxAnim_Player(m_pCurrentEntity->index, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_pCurrentEntity->angles[YAW]);
		H9Blade_Player(m_pCurrentEntity->index, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_pCurrentEntity->angles[YAW]); // a katana raised or on guard
		H9Shielding_Player(m_pCurrentEntity->index, m_pStudioHeader, *m_pbonetransform, m_pCurrentEntity->origin, m_pCurrentEntity->angles[YAW], pplayer->gaitsequence != 0); // where his shell belongs
	}
	// H9: a dying player's ragdoll, or his body's, over the pose; H9Gore_Pose folds what is gone off it (h9_ragdoll.cpp, cl_h9_ragdoll).
	// Never the first-person body. Before the weather, so what gathers on him and falls off him is where the body lies
	if (!m_bH9Body)
		H9Ragdoll_Pose(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader, *m_pbonetransform, *m_plighttransform, m_nPlayerIndex + 1, s_bodyLook != NULL,
			m_nFrameCount);
	if (h9Ctx)
		H9Weather_Body(m_pCurrentEntity, m_pStudioHeader, *m_pbonetransform, true); // H9: and breathes in the cold (h9_weather.cpp)
	StudioSaveBones();
	m_pPlayerInfo->renderframe = m_nFrameCount;

	m_pPlayerInfo = NULL;

	// TS: compute the player's gun attachments EVERY frame and publish them into OUR anchor
	// cache (the original's per-player table, dossier-attachments §4a). cl_entity.attachment
	// belongs to the engine (xash resets/owns it — writing it did NOT survive to event time:
	// the pelvis bug); the muzzle flare / brass / magazines / laser read the cache instead.
	StudioCalcAttachments();
	// (the first-person body's attachments stay its own: the gun anchors are the view model's in first person)
	if (!m_bH9Body && m_pCurrentEntity->index > 0 && m_pCurrentEntity->index < MAX_PLAYERS_HUD)
	{
		for (int a = 0; a < 4; a++)
			g_tsPlayerGunAtt[m_pCurrentEntity->index][a] = m_pCurrentEntity->attachment[a];
		g_tsPlayerGunAttTime[m_pCurrentEntity->index] = gEngfuncs.GetClientTime();
		cl_entity_t* ent = gEngfuncs.GetEntityByIndex(m_pCurrentEntity->index);
		memcpy(ent->attachment, m_pCurrentEntity->attachment, sizeof(Vector) * 4);
	}
	if ((flags & STUDIO_EVENTS) != 0)
	{
		IEngineStudio.StudioClientEvents();
	}

	if ((flags & STUDIO_RENDER) != 0)
	{
		if (0 != m_pCvarHiModels->value && m_pRenderModel != m_pCurrentEntity->model)
		{
			// show highest resolution multiplayer model
			m_pCurrentEntity->curstate.body = 255;
		}

		if (!(m_pCvarDeveloper->value == 0 && gEngfuncs.GetMaxClients() == 1) && (m_pRenderModel == m_pCurrentEntity->model))
		{
			m_pCurrentEntity->curstate.body = 1; // force helmet
		}

		lighting.plightvec = dir;
		IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);

		IEngineStudio.StudioEntityLight(&lighting);

		// model and frame independant
		IEngineStudio.StudioSetupLighting(&lighting);

		m_pPlayerInfo = IEngineStudio.PlayerInfo(m_nPlayerIndex);

		// get remap colors
		m_nTopColor = s_bodyLook != NULL ? s_bodyLook->top : m_pPlayerInfo->topcolor;
		m_nBottomColor = s_bodyLook != NULL ? s_bodyLook->bottom : m_pPlayerInfo->bottomcolor;


		// bounds check
		if (m_nTopColor < 0)
			m_nTopColor = 0;
		if (m_nTopColor > 360)
			m_nTopColor = 360;
		if (m_nBottomColor < 0)
			m_nBottomColor = 0;
		if (m_nBottomColor > 360)
			m_nBottomColor = 360;

		IEngineStudio.StudioSetRemapColors(m_nTopColor, m_nBottomColor);

		// H9: what a dead player or his body lacks, and the wounds and holes (h9_gore.cpp). Never on his own model while he looks out of it:
		// the first-person body, and the whole model the renderer draws again for his own shadow or the water's mirror, whose marks the
		// gore's pass would draw round the eyes. Others see them on him, and he does in third person
		const cl_entity_t* h9Me = gEngfuncs.GetLocalPlayer();
		const bool h9OwnEyes = m_bH9Body || (s_bodyLook == NULL && h9Me != NULL && m_pCurrentEntity->index == h9Me->index && !CL_IsThirdPerson());
		if (!h9OwnEyes)
			H9Gore_Pose(m_pCurrentEntity, m_pRenderModel, m_pStudioHeader, *m_pbonetransform, m_nPlayerIndex + 1, s_bodyLook != NULL, m_nTopColor, m_nBottomColor);
		if (h9Ctx && !h9OwnEyes)
			H9SideMark_Note(m_pCurrentEntity, m_pStudioHeader, m_pCurrentEntity->curstate.body, *m_pbonetransform, &lighting, H9SideMark_OfPlayer(m_nPlayerIndex + 1), m_nFrameCount); // H9 Strategy: his side's mark
		if (h9Ctx)
			H9CtxAnim_FistBegin(m_pStudioHeader);
		StudioRenderModel();
		if (h9Ctx)
			H9CtxAnim_FistEnd(m_pStudioHeader);
		m_pPlayerInfo = NULL;

		// (the first-person body holds no weapon model: the view model is the gun, the arms are folded away)
		if (0 != pplayer->weaponmodel && !m_bH9Body)
		{
			cl_entity_t saveent = *m_pCurrentEntity;

			model_t* pweaponmodel = IEngineStudio.GetModelByIndex(pplayer->weaponmodel);

			// H9: the held flashlight goes in his right hand as it was just drawn, before the weapon's bones overwrite his
			if (h9Torch)
				H9FlashPose_Grip(saveent.index, *m_pbonetransform, m_pStudioHeader->numbones);

			m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(pweaponmodel);
			IEngineStudio.StudioSetHeader(m_pStudioHeader);


			StudioMergeBones(pweaponmodel);
			extern bool TS_IsArmyGunModel(const model_t* m);
			if (saveent.index > 0 && saveent.index < MAX_PLAYERS_HUD) // H9 Strategy: his muzzle, for the flash and the tracer
				s_h9MuzzleTime[saveent.index] = TS_IsArmyGunModel(pweaponmodel) && H9_GunMuzzle(m_pStudioHeader, *m_pbonetransform, s_h9Muzzle[saveent.index]) ? gEngfuncs.GetClientTime() : 0;
			// H9: the held flashlight's one bone in his fist (or at his gun's attachment, a model with no arm posed)
			if (h9Torch)
			{
				H9FlashPose_Torch(saveent.index, saveent.attachment[0], saveent.angles[YAW], h9LookUp, (*m_pbonetransform)[0]);
				memcpy((*m_plighttransform)[0], (*m_pbonetransform)[0], sizeof((*m_plighttransform)[0]));
			}

			IEngineStudio.StudioSetupLighting(&lighting);

			// H9 Strategy: the sentry kit in his side's colours (saveent puts his own skin back)
			const int h9Kit = H9KitSkin(pweaponmodel, m_pStudioHeader, m_nPlayerIndex + 1);
			if (h9Kit >= 0)
				m_pCurrentEntity->curstate.skin = h9Kit;
			// H9: the rarity sheen of the weapon he holds (h9_sheen.cpp); saveent puts the entity back below as well
			const bool h9Sheen = H9Sheen_Begin(m_pCurrentEntity, m_nPlayerIndex + 1, m_clTime);
			StudioRenderModel();
			if (h9Sheen)
				H9Sheen_End(m_pCurrentEntity);

			StudioCalcAttachments();
			// H9: the held flashlight's light comes from its lens (attachment 0, and 1 ahead of it): the gun anchors the spot reads;
			// so do Strategy's tools' flame and light, from their tips
			if ((h9Torch || h9StTool) && saveent.index > 0 && saveent.index < MAX_PLAYERS_HUD)
				for (int a = 0; a < 2; a++)
					g_tsPlayerGunAtt[saveent.index][a] = m_pCurrentEntity->attachment[a];

			*m_pCurrentEntity = saveent;
		}
	}

	return true;
}

/*
====================
StudioDrawBody

H9: the local player's first-person body (h9_body.cpp). The engine hands its copy of his entity to StudioDrawModel
(the player flag is cleared on it so that the engine draws it in first person); it is drawn here as the player he is,
with his player state, by StudioDrawPlayer: the same sequences, gait and blends third person shows. Through a kick
(H9Body_KickFrame) its legs follow the view model's kick legs, or with none to follow it is set up without being
drawn, so its gait keeps stepping. No studio events (the view model has his first-person ones). What the draw latched for the sequence blend (its
start, the previous sequence and frame) is given back to his entity, as drawing him in third person would have
written it there.
====================
*/
bool CStudioModelRenderer::StudioDrawBody(int flags)
{
	cl_entity_t* body = IEngineStudio.GetCurrentEntity();
	if (body->index < 1 || body->index > gEngfuncs.GetMaxClients())
		return false;

	entity_state_t* pplayer = IEngineStudio.GetPlayerState(body->index - 1);
	if (pplayer == NULL)
		return false;

	int framecount;
	double now, before;
	IEngineStudio.GetTimes(&framecount, &now, &before);
	model_t* model = IEngineStudio.SetupPlayerModel(body->index - 1);
	const void* header = model != NULL ? IEngineStudio.Mod_Extradata(model) : NULL;
	const bool kick = H9Body_KickFrame(framecount, header, body->curstate.sequence, pplayer->gaitsequence, body->curstate.frame);

	m_bH9Body = true;
	const bool drawn = StudioDrawPlayer(flags & ~(STUDIO_EVENTS | (kick ? STUDIO_RENDER : 0)), pplayer);
	m_bH9Body = false;

	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local != NULL && local->index == body->index)
	{
		local->latched.prevsequence = body->latched.prevsequence;
		local->latched.sequencetime = body->latched.sequencetime;
		local->latched.prevframe = body->latched.prevframe;
	}
	return !kick && drawn;
}

/*
====================
StudioDrawCar

H9 rally mode. The player's entity drawn as the car's model, the way StudioDrawModel draws any model: the entity is copied, given the
car's model, angles, controllers and frame for the duration of the draw, and put back after, so nothing else that reads the player's
entity (the prediction, the view, the other HUD code) sees the car's values. The wheels turn by the frame (one turn over the whole
sequence, set from the distance driven) and steer by the two controllers.
====================
*/
bool CStudioModelRenderer::StudioDrawCar(int flags, entity_state_t* pplayer, const H9RallyCarDraw& car)
{
	alight_t lighting;
	Vector dir;

	m_pPlayerInfo = NULL;
	if ((flags & STUDIO_RENDER) == 0)
		return true; // nothing of a car is needed for events or attachments

	const cl_entity_t saved = *m_pCurrentEntity;
	cl_entity_t* ent = m_pCurrentEntity;

	ent->model = car.model;
	ent->player = 0;
	VectorCopy(car.origin, ent->origin);
	for (int i = 0; i < 3; i++)
	{
		ent->angles[i] = car.angles[i];
		ent->curstate.angles[i] = car.angles[i];
		ent->latched.prevangles[i] = car.angles[i];
	}
	ent->curstate.movetype = MOVETYPE_NONE; // the angles above, as they stand
	ent->curstate.eflags &= ~EFLAG_SLERP;
	ent->curstate.sequence = 0;
	ent->curstate.framerate = 0;
	ent->curstate.frame = car.phase * 255.99f;
	ent->curstate.animtime = 0;
	ent->curstate.body = 0;
	ent->curstate.colormap = 0;
	ent->curstate.rendermode = kRenderNormal;
	ent->curstate.renderamt = 255;
	ent->curstate.renderfx = kRenderFxNone;
	for (int i = 0; i < 4; i++)
	{
		const byte c = (i < 2) ? (byte)car.steerByte : (byte)127;
		ent->curstate.controller[i] = c;
		ent->latched.prevcontroller[i] = c;
	}
	ent->curstate.blending[0] = ent->curstate.blending[1] = 0;
	ent->latched.prevblending[0] = ent->latched.prevblending[1] = 0;
	ent->latched.sequencetime = 0;
	ent->latched.prevsequence = 0;
	ent->latched.prevframe = ent->curstate.frame;

	m_pRenderModel = car.model;
	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	if (m_pStudioHeader == NULL)
	{
		*m_pCurrentEntity = saved;
		return false;
	}
	ent->curstate.skin = (car.skin >= 0 && car.skin < m_pStudioHeader->numskinfamilies) ? car.skin : 0;
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);

	StudioSetUpTransform(false);

	if (0 == IEngineStudio.StudioCheckBBox())
	{
		*m_pCurrentEntity = saved;
		return false;
	}
	(*m_pModelsDrawn)++;
	(*m_pStudioModelCount)++; // render data cache cookie

	if (m_pStudioHeader->numbodyparts != 0)
	{
		m_carShockOn = car.hasShock;
		for (int i = 0; i < 4; i++)
			m_carShock[i] = car.shock[i];
		StudioSetupBones();
		m_carShockOn = false;
		StudioSaveBones();

		lighting.plightvec = dir;
		IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);
		IEngineStudio.StudioEntityLight(&lighting);
		IEngineStudio.StudioSetupLighting(&lighting);
		IEngineStudio.StudioSetRemapColors(0, 0);

		StudioRenderModel();

		// the exhaust's place (the model's attachment 0) for the backfire's flame (h9_rallyfx.cpp), as HL Rally reads it
		cl_entity_t* h9me = gEngfuncs.GetLocalPlayer();
		if (m_pStudioHeader->numattachments > 0 && h9me != NULL && h9me->index == saved.index)
		{
			const mstudioattachment_t* att = (mstudioattachment_t*)((byte*)m_pStudioHeader + m_pStudioHeader->attachmentindex);
			float at[3];
			VectorTransform(att[0].org, (*m_pbonetransform)[att[0].bone], at);
			H9RallyFx_NoteExhaust(saved.index, at);
		}

		// The body's chrome overlay, the car being a player: HL Rally's rally_chrome (StudioModelRenderer.cpp:2390-2427). A second model, drawn after the
		// first, added (kRenderTransAdd, :2408), on the first one's bones (StudioMergeBones, :2413), with 24 of ambient so the car shines a little in the
		// dark (:2416-2419), then the render mode back to normal (:2425). HL Rally asks for models/player/<model>/<model>_chrome.mdl; this car has the one
		// model, so its overlay is models/h9/the class's brand chrome (rc_rally_<brand>_xs_chrome.mdl, else rc_rally_xs_chrome.mdl; h9_rallyfx.cpp), found by H9RallyFx_CarChrome while cl_h9_rally_chrome (rally_chrome) is on.
		model_t* h9Chrome = H9RallyFx_CarChrome(car.carClass);
		if (h9Chrome != NULL)
		{
			studiohdr_t* chromeHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(h9Chrome);
			if (chromeHeader != NULL)
			{
				gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
				m_pStudioHeader = chromeHeader;
				IEngineStudio.StudioSetHeader(m_pStudioHeader);
				StudioMergeBones(h9Chrome);
				lighting.ambientlight = 24;
				IEngineStudio.StudioSetupLighting(&lighting);
				StudioRenderModel();
				gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
			}
		}
	}

	*m_pCurrentEntity = saved;
	return true;
}

/*
====================
StudioCalcAttachments

====================
*/
void CStudioModelRenderer::StudioCalcAttachments()
{
	int i;
	mstudioattachment_t* pattachment;

	// H9: a model may have more attachments than the entity's four slots (cl_entity_t attachment[4]): Strategy's vehicles have 8 to 15,
	// the rest are the server's (seats, eyes, fx points). The SDK's exit(-1) here closed the game the first time one was drawn, and
	// easy_http_amxx.dll's teardown at that exit was what the crash report named. Only the first four are the client's: they are kept.
	const int count = m_pStudioHeader->numattachments < 4 ? m_pStudioHeader->numattachments : 4;

	// calculate attachment points
	pattachment = (mstudioattachment_t*)((byte*)m_pStudioHeader + m_pStudioHeader->attachmentindex);
	for (i = 0; i < count; i++)
	{
		VectorTransform(pattachment[i].org, (*m_plighttransform)[pattachment[i].bone], m_pCurrentEntity->attachment[i]);
	}
}

/*
====================
StudioRenderModel

====================
*/
void CStudioModelRenderer::StudioRenderModel()
{
	IEngineStudio.SetChromeOrigin();
	IEngineStudio.SetForceFaceFlags(0);

	if (m_pCurrentEntity->curstate.renderfx == kRenderFxGlowShell)
	{
		m_pCurrentEntity->curstate.renderfx = kRenderFxNone;
		StudioRenderFinal();

		if (0 == IEngineStudio.IsHardware())
		{
			gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
		}

		IEngineStudio.SetForceFaceFlags(STUDIO_NF_CHROME);

		gEngfuncs.pTriAPI->SpriteTexture(m_pChromeSprite, 0);
		m_pCurrentEntity->curstate.renderfx = kRenderFxGlowShell;

		StudioRenderFinal();
		if (0 == IEngineStudio.IsHardware())
		{
			gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
		}
	}
	else
	{
		StudioRenderFinal();
	}
}

/*
====================
StudioRenderFinal_Software

====================
*/
void CStudioModelRenderer::StudioRenderFinal_Software()
{
	int i;

	// Note, rendermode set here has effect in SW
	IEngineStudio.SetupRenderer(0);

	if (m_pCvarDrawEntities->value == 2)
	{
		IEngineStudio.StudioDrawBones();
	}
	else if (m_pCvarDrawEntities->value == 3)
	{
		IEngineStudio.StudioDrawHulls();
	}
	else
	{
		for (i = 0; i < m_pStudioHeader->numbodyparts; i++)
		{
			IEngineStudio.StudioSetupModel(i, (void**)&m_pBodyPart, (void**)&m_pSubModel);
			IEngineStudio.StudioDrawPoints();
		}
	}

	if (m_pCvarDrawEntities->value == 4)
	{
		gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
		IEngineStudio.StudioDrawHulls();
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	}

	if (m_pCvarDrawEntities->value == 5)
	{
		IEngineStudio.StudioDrawAbsBBox();
	}

	IEngineStudio.RestoreRenderer();
}

/*
====================
StudioRenderFinal_Hardware

====================
*/
void CStudioModelRenderer::StudioRenderFinal_Hardware()
{
	int i;
	int rendermode;

	rendermode = 0 != IEngineStudio.GetForceFaceFlags() ? kRenderTransAdd : m_pCurrentEntity->curstate.rendermode;
	IEngineStudio.SetupRenderer(rendermode);

	if (m_pCvarDrawEntities->value == 2)
	{
		IEngineStudio.StudioDrawBones();
	}
	else if (m_pCvarDrawEntities->value == 3)
	{
		IEngineStudio.StudioDrawHulls();
	}
	else
	{
		for (i = 0; i < m_pStudioHeader->numbodyparts; i++)
		{
			IEngineStudio.StudioSetupModel(i, (void**)&m_pBodyPart, (void**)&m_pSubModel);

			if (m_fDoInterp)
			{
				// interpolation messes up bounding boxes.
				m_pCurrentEntity->trivial_accept = 0;
			}

			IEngineStudio.GL_SetRenderMode(rendermode);
			IEngineStudio.StudioDrawPoints();
			if (!m_bH9Body) // the first-person body casts no shadow of its own (r_shadows)
				IEngineStudio.GL_StudioDrawShadow();
		}
	}

	if (m_pCvarDrawEntities->value == 4)
	{
		gEngfuncs.pTriAPI->RenderMode(kRenderTransAdd);
		IEngineStudio.StudioDrawHulls();
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	}

	IEngineStudio.RestoreRenderer();
}

/*
====================
StudioRenderFinal

====================
*/
void CStudioModelRenderer::StudioRenderFinal()
{
	if (0 != IEngineStudio.IsHardware())
	{
		StudioRenderFinal_Hardware();
	}
	else
	{
		StudioRenderFinal_Software();
	}
}
