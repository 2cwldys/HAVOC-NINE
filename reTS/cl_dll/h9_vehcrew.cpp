// H9 Strategy: the people in the vehicles' seats (h9_vehcrew.h).
#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "entity_types.h"
#include "studio_util.h"
#include "r_studioint.h"
#include "StudioModelRenderer.h"
#include "parsemsg.h"
#include "pm_shared.h"
#include "player_info.h"

#include <string.h>

#include "h9_vehcrew.h"
#include "h9_sidemark.h"
#include "h9_vehcrew_calc.h"
#include "h9_vehicle_view.h"
#include "../dlls/h9_vehicle_calc.h" // TowerGunOfModel

extern engine_studio_api_t IEngineStudio;
extern Vector v_origin;
extern "C" int CL_IsThirdPerson(); // in_camera.cpp

using namespace h9crew;

namespace
{
const int kSeats = 8, kVehicles = 64, kDrawn = 96;
const float kSaid = 1.6f; // seconds what the server said holds (it says it again every half second while somebody is in)

struct Rider
{
	int player;    // his number; 0: an AI driver, his model below
	int model;
	int skin, body;
};

struct Vehicle
{
	int ent;       // 0: a free place
	float said;    // client time of the last message
	int mask;      // the seats taken
	int lent;      // of those, a gunner who is nobody: the vehicle's own AI at the gun, in a man of his side's looks
	Rider rider[kSeats];
	int noted;     // this frame's: in view, to be given its crew
	cl_entity_t* at;
	int frame;     // the renderer's frame its bones are of
	Bone seat[kSeats], held[kSeats];
	float steer;
};
Vehicle s_veh[kVehicles];

struct Drawn
{
	cl_entity_t ent;
	Vehicle* v;
	const Place* place;
	int skin, body, top, bottom;
	int player;   // 0: an AI
	bool own;     // the player himself, from his own eyes: his head is left out
	float shown;  // client time he was last on the screen
	Vec low, high; // his hips and the top of his chest there
};
Drawn s_drawn[kDrawn];

cvar_t* s_cvCrew;
int s_noted[kVehicles], s_nNoted;
bool s_heard; // this server says who sits where

struct Entry // what is read of each model's file, kept by its header (another map's model may lie at the same place)
{
	const void* hdr;
	int length;
	char name[64];
	CrewRig rig;
};
Entry s_rigs[32];
int s_nextRig;

const CrewRig& RigOf(const void* hdr)
{
	const unsigned char* p = (const unsigned char*)hdr;
	int length;
	memcpy(&length, p + 72, 4);
	for (Entry& e : s_rigs)
		if (e.hdr == hdr && e.length == length && 0 == memcmp(e.name, p + 8, 64))
			return e.rig;
	Entry& e = s_rigs[s_nextRig];
	s_nextRig = (s_nextRig + 1) % 32;
	e.hdr = hdr;
	e.length = length;
	memcpy(e.name, p + 8, 64);
	const File f = {p, length};
	e.rig.Read(f);
	return e.rig;
}

Vehicle* Find(int ent, bool make)
{
	Vehicle* old = &s_veh[0];
	for (Vehicle& v : s_veh)
	{
		if (v.ent == ent)
			return &v;
		if (v.ent == 0 || (old->ent != 0 && v.said < old->said))
			old = &v;
	}
	if (!make)
		return nullptr;
	memset(old, 0, sizeof(*old));
	old->ent = ent;
	old->frame = -1;
	return old;
}

const Place* PlaceOf(const char* model, int seat)
{
	int n;
	const Place* p = Places(n);
	for (int i = 0; i < n; i++)
		if (p[i].seat == seat && strstr(model, p[i].vehicle) != nullptr)
			return &p[i];
	return nullptr;
}

bool Fresh(const Vehicle& v)
{
	const float age = gEngfuncs.GetClientTime() - v.said;
	return v.mask != 0 && age >= -0.1f && age < kSaid;
}

int MsgCrew(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int ent = READ_SHORT(), mask = READ_BYTE(), lent = READ_BYTE();
	s_heard = true;
	if (ent <= 0)
		return 1;
	Vehicle* v = Find(ent, true);
	v->said = gEngfuncs.GetClientTime();
	v->mask = 0;
	v->lent = lent;
	for (int i = 0; i < kSeats; i++)
	{
		if ((mask & (1 << i)) == 0)
			continue;
		Rider r = {};
		r.player = READ_BYTE();
		if (r.player == 0)
			r.model = READ_SHORT();
		r.skin = READ_BYTE();
		r.body = READ_BYTE();
		if (!READ_OK())
			break;
		v->rider[i] = r;
		v->mask |= 1 << i;
	}
	return 1;
}
} // namespace

void H9VehCrew_Init()
{
	s_cvCrew = CVAR_CREATE("cl_h9_veh_crew", "1", FCVAR_ARCHIVE); // Strategy's vehicles: 1 the people in the seats are drawn, 0 not
	gEngfuncs.pfnHookUserMsg("H9VehCrew", MsgCrew);
}

void H9VehCrew_VidInit()
{
	memset(s_veh, 0, sizeof(s_veh));
	for (Vehicle& v : s_veh)
		v.frame = -1;
	memset(s_drawn, 0, sizeof(s_drawn));
	memset(s_rigs, 0, sizeof(s_rigs));
	s_nNoted = 0;
	s_heard = false;
}

int H9VehCrew_AtTower(int player) // the MG Tower's gun or the Anti-Tank Gun's (h9_vehicle_calc.h TowerGun)
{
	if (player <= 0 || s_cvCrew == nullptr || s_cvCrew->value == 0)
		return 0;
	for (const Vehicle& v : s_veh)
	{
		if (v.ent <= 0 || (v.mask & 1) == 0 || (v.lent & 1) != 0 || v.rider[0].player != player || !Fresh(v))
			continue;
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(v.ent);
		if (e != nullptr && e->model != nullptr && h9veh::TowerGunOfModel(e->model->name) != nullptr)
			return v.ent;
	}
	return 0;
}

int H9VehCrew_Rider(int vehicle, int seat)
{
	const Vehicle* v = seat >= 0 && seat < kSeats && vehicle > 0 ? Find(vehicle, false) : nullptr;
	if (v == nullptr || !Fresh(*v) || (v->mask & (1 << seat)) == 0)
		return 0;
	return v->rider[seat].player > 0 && (v->lent & (1 << seat)) == 0 ? v->rider[seat].player : -1;
}

bool H9VehCrew_AimText(const float* eye, const float* dir, float seen, int hitEnt, char* out, int cap, bool* enemy)
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me == nullptr)
		return false;
	const float now = gEngfuncs.GetClientTime();
	const Vec from = V(eye), way = V(dir);
	const Drawn* best = nullptr;
	float bestAt = seen + 70.0f; // the trace may have ended on his own vehicle's box
	for (const Drawn& d : s_drawn)
	{
		if (d.player <= 0 || d.v == nullptr || d.shown < 0 || fabsf(now - d.shown) > 0.1f)
			continue;
		for (int i = 0; i < 4; i++) // down his body
		{
			const Vec p = d.low + (d.high - d.low) * (i / 3.0f) - from;
			const float at = Dot(p, way);
			const Vec off = p - way * at;
			if (at > 8.0f && at < bestAt && Dot(off, off) < 11.0f * 11.0f)
				bestAt = at, best = &d;
		}
	}
	if (best != nullptr && best->player <= MAX_PLAYERS_HUD && g_PlayerInfoList[best->player].name != nullptr)
	{
		snprintf(out, cap, "%s", g_PlayerInfoList[best->player].name);
		*enemy = !H9Factions_SameTeam(best->player, me->index);
		return true;
	}
	const Vehicle* v = hitEnt > 0 ? Find(hitEnt, false) : nullptr;
	const char* title = v != nullptr && Fresh(*v) && seen < 3000.0f ? H9Veh_TitleOf(hitEnt) : nullptr;
	if (title == nullptr || H9Veh_SeatOf(hitEnt) >= 0)
		return false;
	int n = snprintf(out, cap, "%s:", title), named = 0, more = 0;
	bool ours = false;
	for (int i = 0; i < kSeats && n < cap; i++)
	{
		const int who = H9VehCrew_Rider(hitEnt, i);
		if (who == 0)
			continue;
		if (who > 0 && !H9Factions_SameTeam(who, me->index))
			return false; // the other side's: nothing is told
		ours = ours || who > 0;
		if (named == 3)
		{
			more++;
			continue;
		}
		const char* name = who > 0 && who <= MAX_PLAYERS_HUD ? g_PlayerInfoList[who].name : nullptr;
		n += snprintf(out + n, cap - n, "%s %s (%s)", named > 0 ? "," : "", name != nullptr ? name : "AI", H9Veh_SeatNameOf(hitEnt, i));
		named++;
	}
	if (more > 0 && n < cap)
		snprintf(out + n, cap - n, ", %d more", more);
	*enemy = false;
	return ours;
}

void H9VehCrew_NoteVehicle(cl_entity_t* ent, bool standIns)
{
	if (standIns && s_heard && s_cvCrew != nullptr && s_cvCrew->value != 0)
		ent->curstate.body = 0; // never the model's own figures beside or instead of the people, near or far
	Vehicle* v = Find(ent->index, false);
	if (v == nullptr || !Fresh(*v) || s_nNoted >= kVehicles)
		return;
	v->at = ent;
	s_noted[s_nNoted++] = (int)(v - s_veh);
}

void H9VehCrew_CreateEntities()
{
	const int noted = s_nNoted;
	s_nNoted = 0;
	if (s_cvCrew == nullptr || s_cvCrew->value == 0)
		return;
	int n = 0;
	for (int k = 0; k < noted; k++)
	{
		Vehicle& v = s_veh[s_noted[k]];
		if (v.at == nullptr || v.at->model == nullptr)
			continue;
		const Vector origin(v.at->origin[0], v.at->origin[1], v.at->origin[2]);
		const float away = (origin - v_origin).Length();
		for (int i = 0; i < kSeats && n < kDrawn; i++)
		{
			const Place* p = (v.mask & (1 << i)) != 0 ? PlaceOf(v.at->model->name, i) : nullptr;
			if (p == nullptr || away > p->reach)
				continue;
			const Rider& r = v.rider[i];
			const bool tower = h9veh::TowerGunOfModel(v.at->model->name) != nullptr;
			const bool own = tower ? r.player > 0 && (v.lent & 1) == 0 && r.player == gEngfuncs.GetLocalPlayer()->index && 0 == CL_IsThirdPerson() && g_iUser1 == 0 : H9Veh_LooksFrom(v.ent, i); // he sees his own hands, arms, chest and legs, not the inside of his head
			// whoever watches through this man's eyes does not see him
			if ((r.player > 0 && (v.lent & (1 << i)) == 0 && g_iUser1 == OBS_IN_EYE && g_iUser2 == r.player))
				continue;
			Drawn& d = s_drawn[n];
			d.top = d.bottom = 0;
			model_s* m = nullptr;
			if (r.player > 0 && r.player <= gEngfuncs.GetMaxClients())
			{
				m = IEngineStudio.SetupPlayerModel(r.player - 1);
				if (const player_info_t* info = IEngineStudio.PlayerInfo(r.player - 1))
					d.top = info->topcolor, d.bottom = info->bottomcolor;
			}
			else if (r.player == 0)
				m = gEngfuncs.hudGetModelByIndex(r.model);
			if (m == nullptr || m->type != mod_studio)
				continue;
			d.player = (v.lent & (1 << i)) != 0 ? 0 : r.player;
			d.own = own;
			d.shown = -1;
			d.v = &v;
			d.place = p;
			d.skin = r.skin;
			d.body = r.body;
			memset(&d.ent, 0, sizeof(d.ent));
			d.ent.model = m;
			for (int j = 0; j < 3; j++)
			{
				d.ent.origin[j] = d.ent.curstate.origin[j] = origin[j];
				d.ent.angles[j] = d.ent.curstate.angles[j] = v.at->angles[j];
			}
			d.ent.curstate.body = d.body;
			d.ent.curstate.skin = d.skin;
			d.ent.curstate.colormap = d.top | d.bottom << 8;
			d.ent.curstate.framerate = 1.0f;
			d.ent.curstate.scale = 1.0f;
			d.ent.curstate.renderamt = 255;
			d.ent.baseline = d.ent.prevstate = d.ent.curstate;
			if (gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, &d.ent) == 0)
				return;
			n++;
		}
	}
}

bool H9VehCrew_IsCrew(const cl_entity_t* ent)
{
	const char* p = (const char*)ent;
	return p >= (const char*)s_drawn && p < (const char*)(s_drawn + kDrawn);
}

void H9VehCrew_NoteBones(const cl_entity_t* ent, const void* studiohdr, const float (*bones)[3][4], int frame)
{
	if (ent->index <= 0 || ent->model == nullptr || studiohdr == nullptr)
		return;
	Vehicle* v = Find(ent->index, false);
	if (v == nullptr || v->mask == 0)
		return;
	const studiohdr_t* h = (const studiohdr_t*)studiohdr;
	const mstudiobone_t* b = (const mstudiobone_t*)((const byte*)h + h->boneindex);
	auto bone = [&](const char* name) {
		for (int i = 0; i < h->numbones; i++)
			if (0 == strcmp(b[i].name, name))
				return i;
		return -1;
	};
	bool any = false;
	for (int i = 0; i < kSeats; i++)
	{
		const Place* p = (v->mask & (1 << i)) != 0 ? PlaceOf(ent->model->name, i) : nullptr;
		if (p == nullptr)
			continue;
		const int s = bone(p->bone), k = p->holdBone[0] != 0 ? bone(p->holdBone) : s;
		if (s < 0 || k < 0)
		{
			v->mask &= ~(1 << i); // a host's own model without that bone
			continue;
		}
		memcpy(v->seat[i], bones[s], sizeof(Bone));
		memcpy(v->held[i], bones[k], sizeof(Bone));
		any = true;
	}
	if (!any)
		return;
	v->frame = frame;
	// the front wheels: as the driver himself sees them, else the entity's own controller
	v->steer = 0;
	if (!H9Veh_Controller(ent, 2, &v->steer))
	{
		const mstudiobonecontroller_t* c = (const mstudiobonecontroller_t*)((const byte*)h + h->bonecontrollerindex);
		for (int i = 0; i < h->numbonecontrollers; i++)
			if (c[i].index == 2)
			{
				v->steer = c[i].start + (c[i].end - c[i].start) * ent->curstate.controller[2] / 255.0f;
				break;
			}
	}
}

bool CStudioModelRenderer::StudioDrawCrew(int flags)
{
	m_pCurrentEntity = IEngineStudio.GetCurrentEntity();
	Drawn& d = s_drawn[((const char*)m_pCurrentEntity - (const char*)s_drawn) / sizeof(Drawn)];
	if ((flags & STUDIO_RENDER) == 0)
		return true; // no events, no attachments
	IEngineStudio.GetTimes(&m_nFrameCount, &m_clTime, &m_clOldTime);
	const Vehicle* v = d.v;
	if (v == nullptr || d.place == nullptr || v->frame != m_nFrameCount)
		return false; // his vehicle is not on the screen
	IEngineStudio.GetViewInfo(m_vRenderOrigin, m_vUp, m_vRight, m_vNormal);
	IEngineStudio.GetAliasScale(&m_fSoftwareXScale, &m_fSoftwareYScale);
	m_pPlayerInfo = NULL;
	m_pRenderModel = m_pCurrentEntity->model;
	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	if (m_pStudioHeader == NULL || m_pStudioHeader->numbodyparts == 0)
		return false;
	const CrewRig& rig = RigOf(m_pStudioHeader);
	Bone* bones = reinterpret_cast<Bone*>(&(*m_pbonetransform)[0]);
	const OwnEye own = {V(m_vRenderOrigin), V(m_vNormal), V(m_vUp), d.place->hold == HOLD_GRIPS};
	if (!PoseCrew(rig, *d.place, v->seat[d.place->seat], v->held[d.place->seat], v->steer, bones, nullptr, d.own ? &own : nullptr))
		return false; // no legs to seat him with: a robot, a turret
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);
	memcpy(*m_protationmatrix, bones[rig.pelvis], sizeof(Bone));
	memcpy(&(*m_plighttransform)[0], bones, sizeof(Bone) * m_pStudioHeader->numbones);
	for (int i = 0; i < 3; i++) // lit where he sits
		m_pCurrentEntity->origin[i] = m_pCurrentEntity->curstate.origin[i] = bones[rig.pelvis][i][3];
	StudioSaveBones();
	d.shown = d.own ? -1.0f : gEngfuncs.GetClientTime(); // (nobody aims at himself)
	d.low = Org(bones[rig.pelvis]);
	d.high = d.low + Col(Rot(v->seat[d.place->seat]), 2) * 30.0f;

	(*m_pModelsDrawn)++;
	(*m_pStudioModelCount)++; // render data cache cookie

	alight_t lighting;
	Vector dir;
	lighting.plightvec = dir;
	IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);
	IEngineStudio.StudioEntityLight(&lighting);
	IEngineStudio.StudioSetupLighting(&lighting);
	m_nTopColor = d.top;
	m_nBottomColor = d.bottom;
	IEngineStudio.StudioSetRemapColors(m_nTopColor, m_nBottomColor);
	if (!d.own && d.player > 0)
		H9SideMark_Note(m_pCurrentEntity, m_pStudioHeader, d.body, *m_pbonetransform, &lighting, H9SideMark_OfPlayer(d.player), m_nFrameCount);
	StudioRenderModel();
	return true;
}
