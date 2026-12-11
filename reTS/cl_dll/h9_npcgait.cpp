/***
 *
 *	H9 armed walkers (cl_h9_npc_gait, h9_npcgait.h): a creature in a TS player model that walks with a weapon in its hand walks with
 *	its legs and holds the weapon with its upper body, as a TS player does.
 *
 *	  who        an entity that is no player, drawn by StudioDrawModel, whose model has TS's walk2 or run2 and whose sequence is one
 *	             of them now
 *	  armed      a p_ model of TS's weapons (ts_weapon_info.h, by its file name, silenced and mounted ones too) that follows it
 *	             (MOVETYPE_FOLLOW, aiment its number) and is among the entities drawn this frame (HUD_AddEntity). Its grip says the
 *	             pose: aim_onehanded, aim_twohanded, aim_akimbo, knife_idle or katana_idle, when the model has it
 *	  the split  StudioSetupBones: the walk for the bones before the spine, the aim pose for the rest (its blend from blending[0], its
 *	             frame running on at the sequence's own speed), h9npcgait::Split
 *	Standing, unarmed, or anything else: drawn as before. Nothing here goes to the server. ASCII only.
 *
 ****/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"

#include "h9_npcgait.h"
#include "../dlls/ts_weapon_info.h"

#include <ctype.h>
#include <string.h>
#include <vector>

using namespace h9npcgait;

namespace
{
cvar_t* s_cvOn; // cl_h9_npc_gait: 0 off, 1 on

bool On() { return s_cvOn != nullptr && s_cvOn->value != 0; }

bool SameName(const char* a, const char* b)
{
	if (a == nullptr || b == nullptr)
		return false;
	for (; *a != 0 && *b != 0; a++, b++)
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return false;
	return *a == 0 && *b == 0;
}

// a model's grip, by its file name against TS's weapons; K_NONE for anything else
struct Grip
{
	const model_t* model;
	char name[64]; // a model's place may be another model's on the next map
	int kind;
};
std::vector<Grip> s_grips;

int GripOf(const model_t* m)
{
	for (const Grip& g : s_grips)
		if (g.model == m && 0 == strncmp(g.name, m->name, sizeof(g.name) - 1))
			return g.kind;
	int kind = K_NONE;
	const char* slash = strrchr(m->name, '/');
	const char* base = slash != nullptr ? slash + 1 : m->name;
	if ((base[0] == 'p' || base[0] == 'P') && base[1] == '_')
		for (int w = 1; w < TSW_COUNT && kind == K_NONE; w++)
		{
			const s_weapon_info* wi = get_weapon_info((tsweapon_t)w);
			if (wi != nullptr && (SameName(wi->pszPlayerModel, m->name) || SameName(wi->pszPlayerModelSil, m->name) || SameName(wi->pszPlayerModelMounted, m->name)))
				kind = KindOf(wi->pszAnimExt, wi->iFireType);
		}
	if (s_grips.size() >= 512)
		s_grips.clear();
	Grip g;
	g.model = m;
	strncpy(g.name, m->name, sizeof(g.name) - 1);
	g.name[sizeof(g.name) - 1] = 0;
	g.kind = kind;
	s_grips.push_back(g);
	return kind;
}

// what follows whom, among the entities of this frame
struct Held
{
	int owner, kind;
};
Held s_held[128];
int s_heldN;
float s_heldTime = -1;

// a model's walking sequences, its weapons' poses and its spine
struct Seqs
{
	const model_t* model;
	const void* header;
	int walk, run, spine;
	int aim[K_N];
};
std::vector<Seqs> s_seqs;

const Seqs* SeqsOf(model_t* m, const studiohdr_t* hdr)
{
	for (const Seqs& s : s_seqs)
		if (s.model == m && s.header == hdr)
			return &s;
	Seqs s;
	s.model = m;
	s.header = hdr;
	s.walk = s.run = s.spine = -1;
	for (int k = 0; k < K_N; k++)
		s.aim[k] = -1;
	const mstudioseqdesc_t* d = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex);
	for (int i = 0; i < hdr->numseq; i++)
	{
		char label[33];
		memcpy(label, d[i].label, 32);
		label[32] = 0;
		if (0 == strcmp(label, "walk2"))
			s.walk = i;
		else if (0 == strcmp(label, "run2"))
			s.run = i;
		for (int k = K_ONE; k < K_N; k++)
			if (0 == strcmp(label, AimOf(k)))
				s.aim[k] = i;
	}
	const mstudiobone_t* b = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	for (int i = 0; i < hdr->numbones && s.spine < 0; i++)
	{
		char name[33];
		memcpy(name, b[i].name, 32);
		name[32] = 0;
		if (SpineBone(name))
			s.spine = i;
	}
	if (s_seqs.size() >= 256)
		s_seqs.clear();
	s_seqs.push_back(s);
	return &s_seqs.back();
}
} // namespace

void H9NpcGait_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_npc_gait", "1", FCVAR_ARCHIVE); // a creature in a TS player model that walks with a weapon holds it with its upper body (0: as the server plays it)
}

void H9NpcGait_NoteEntity(const cl_entity_t* ent)
{
	if (!On() || ent == nullptr || ent->curstate.movetype != MOVETYPE_FOLLOW || ent->curstate.aiment <= 0 || ent->model == nullptr ||
		ent->model->type != mod_studio || (ent->curstate.effects & EF_NODRAW) != 0)
		return;
	const int kind = GripOf(ent->model);
	if (kind == K_NONE)
		return;
	const float now = gEngfuncs.GetClientTime();
	if (now != s_heldTime)
	{
		s_heldN = 0;
		s_heldTime = now;
	}
	if (s_heldN < 128)
		s_held[s_heldN++] = {ent->curstate.aiment, kind};
}

int H9NpcGait_Upper(const cl_entity_t* ent, model_t* model, const void* header, int* spine)
{
	if (!On() || ent == nullptr || model == nullptr || header == nullptr || ent->player || ent->index <= gEngfuncs.GetMaxClients() ||
		s_heldN == 0 || s_heldTime != gEngfuncs.GetClientTime())
		return -1;
	int kind = K_NONE;
	for (int i = 0; i < s_heldN && kind == K_NONE; i++)
		if (s_held[i].owner == ent->index)
			kind = s_held[i].kind;
	if (kind == K_NONE)
		return -1;
	const studiohdr_t* hdr = (const studiohdr_t*)header;
	const Seqs* s = SeqsOf(model, hdr);
	const int seq = ent->curstate.sequence;
	if (seq < 0 || (seq != s->walk && seq != s->run) || s->spine <= 0 || s->aim[kind] < 0)
		return -1;
	*spine = s->spine;
	return s->aim[kind];
}
