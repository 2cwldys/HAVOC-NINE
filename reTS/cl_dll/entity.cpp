// Client side entity management functions

#include <memory.h>

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "entity_types.h"
#include "studio_event.h" // def. of mstudioevent_t
#include "r_efx.h"
#include "event_api.h"
#include "pm_defs.h"
#include "pmtrace.h"
#include "ts_particles.h" // g_tsFx, TSParticles_InView
#include "pm_shared.h"
#include "Exports.h"
#include "ts_motionblur.h" // TS_UpdateMotionBlur (the TSMBlur ghost spawner)
#include "h9_implantfx.h" // H9ImplantFx_CreateEntities (the Sandevistan's afterimages)
#include "h9_healfx.h" // H9HealFx_CreateEntities (whoever is being healed)
#include "h9_medpack_fx.h" // H9Medpack_CreateEntities (Strategy's heal beams and motes)
#include "h9_chatbubble.h" // H9ChatBubble_HideEntity, H9ChatBubble_NoteEntity (the typing sprite over a player writing)
#include "h9_stplates.h" // H9StPlates_HideIcon (Strategy: the class icon is in the name plate)
#include "h9_racefx.h" // H9RaceFx_NoteEntity (a race car this frame, for its marks, spray and lights)
#include "h9_rallycar.h" // H9RallyCar_AddEntity (rally mode: a player that is a car, its tilt and wheels)
#include "h9_body.h" // H9Body_CreateEntities, H9Body_IsBody (the first-person body, cl_h9_body)
#include "h9_gore.h" // H9Gore_CreateEntities, H9Gore_IsLimb, H9Gore_NotePlayer (cl_h9_gore)
#include "h9_ragdoll.h" // H9Ragdoll_Step (cl_h9_ragdoll)
#include "h9_npcgait.h" // H9NpcGait_NoteEntity (cl_h9_npc_gait)
#include "ms/ms_charsel.h" // MSCharSel_CreateEntities (the character screen's figures)
#include "ts_attachments.h" // TS_Spots_NoteEntity (the flashlight cones)
#include "h9_parachute_view.h" // H9Para_CreateEntities
#include "h9_vehcrew.h" // H9VehCrew_CreateEntities (the people in Strategy's vehicles)
#include "h9_vehicle_view.h" // H9Veh_NoteEntity (a Strategy vehicle's exhaust and dust)

#include "particleman.h"
extern IParticleMan* g_pParticleMan;

void Game_AddObjects();

extern Vector v_origin;

bool g_iAlive = true;

// A container of the inventory plugin (ARP_Inventory.sma, BX_GLOWFX): a soft light over it that swells and sinks slowly. It fades out with the distance, so
// a ship full of crates leaves the engine's lights to others.
static void H9ContainerGlow(cl_entity_t* ent)
{
	constexpr int GLOW_FX = 40;
	constexpr int GLOW_KEY = 9000; // its lights' numbers, away from the players'
	constexpr float NEAR_ = 600.0f, FAR_ = 900.0f;
	if (ent->curstate.renderfx != GLOW_FX)
		return;
	ent->curstate.renderfx = 0;
	const float d = (ent->origin - v_origin).Length();
	if (d >= FAR_)
		return;
	dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(GLOW_KEY + ent->index);
	if (!dl)
		return;
	const float now = gEngfuncs.GetClientTime();
	const float part = (0.5f + 0.12f * sinf(now * 1.7f + ent->index)) * (d <= NEAR_ ? 1.0f : (FAR_ - d) / (FAR_ - NEAR_));
	dl->origin = ent->origin + Vector(0, 0, 44);
	dl->radius = 150.0f;
	dl->color.r = static_cast<byte>(ent->curstate.rendercolor.r * part);
	dl->color.g = static_cast<byte>(ent->curstate.rendercolor.g * part);
	dl->color.b = static_cast<byte>(ent->curstate.rendercolor.b * part);
	dl->die = now + 0.1f;
}

/*
========================
HUD_AddEntity
	Return 0 to filter entity from visible list for rendering
========================
*/
int DLLEXPORT HUD_AddEntity(int type, struct cl_entity_s* ent, const char* modelname)
{
	//	RecClAddEntity(type, ent, modelname);

	// H9: the first-person body is a copy of the local player's entity, which came through here already this frame
	if (H9Body_IsBody(ent) || H9Gore_IsLimb(ent))
		return 1;

	// H9: the typing sprite ts_floatchat puts over a player writing, hidden while cl_h9_chatbubble_typing is 0; where the ones that
	// show are is noted for the box over its owner's words.
	if (H9ChatBubble_HideEntity(modelname))
		return 0;
	H9ChatBubble_NoteEntity(ent, modelname);
	if (H9ChatBubble_TakeEntity(ent, modelname)) // in the player's colour of the panels: drawn by H9ChatBubble_DrawTyping
		return 0;
	if (H9StPlates_HideIcon(ent, modelname)) // H9 Strategy: the class icon over a head, shown in his name plate (h9_stplates.cpp)
		return 0;
	H9RaceFx_NoteEntity(ent, modelname);
	H9Veh_NoteEntity(ent, modelname); // H9 Strategy: a vehicle's exhaust and dust (h9_vehicle_view.cpp)
	H9RallyCar_AddEntity(type, ent); // H9 rally mode: a player that is a car (its box says so)
	extern void TS_NpcGunSeen(const cl_entity_t* gun);
	if (type == ET_NORMAL)
		TS_NpcGunSeen(ent);          // H9 Strategy: an AI soldier's gun fired (ev_ts.cpp)
	H9NpcGait_NoteEntity(ent);       // H9: a weapon that follows a creature: it walks holding it (h9_npcgait.cpp)
	if (type == ET_PLAYER)
		TS_Spots_NoteEntity(ent);    // H9: a player's hand light, and none of the engine's while the new renderer draws cones (ts_attachments.cpp)

	switch (type)
	{
	case ET_NORMAL:
		break;
	case ET_PLAYER:
	case ET_BEAM:
	case ET_TEMPENTITY:
	case ET_FRAGMENTED:
	default:
		break;
	}
	// client.dll's HUD_AddEntity (0x100447f0) leaves out players the Spectator table marks spectating and
	// notes every other player it lets through for the teammate dots (0x1004485a).
	if (type == ET_PLAYER && ent->index >= 0 && ent->index < MAX_PLAYERS_HUD) // H9: every slot (0x22 there: the original knows 32 players)
	{
		extern bool TS_PlayerSpectating(int idx);
		extern void TSHud_PlayerSeen(int index);
		if (TS_PlayerSpectating(ent->index))
			return 0;
		if (H9VehCrew_AtTower(ent->index) != 0) // H9 Strategy: he stands at an MG Tower's gun, drawn there with his hands on it
			return 0;
		TSHud_PlayerSeen(ent->index);
		extern void TS_AttachPlayerAdded(int index);
		TS_AttachPlayerAdded(ent->index);
	}
	else if (type != ET_PLAYER)
	{
		if (type == ET_NORMAL)
			H9ContainerGlow(ent);
		// Anything else the server tags in curstate.iuser4 (0x1004486f): bit 1 is left out past 592
		// units from the eye, bit 4 past 256, bit 2 (dropped guns, thrown grenades, the flag) past 1024,
		// each distance doubled below a field of view of 40, and all three while out of view
		// (0x100570b0); unzoomed (field of view 80 and up) they fade out over their last 100, 50 and
		// 200 units, drawn TransColor with renderfx 0. Bit 8 picks a body by distance (0x10056fc0).
		const int tag = ent->curstate.iuser4;
		int farUnits = 0;
		float fadeFrom = 0, fadeTo = 0, k = 0;
		if ((tag & 1) != 0) { farUnits = 0x250; fadeFrom = 492.0f; fadeTo = 592.0f; k = 2.55f; }
		else if ((tag & 4) != 0) { farUnits = 0x100; fadeFrom = 206.0f; fadeTo = 256.0f; k = 5.1f; }
		else if ((tag & 2) != 0) { farUnits = 0x400; fadeFrom = 824.0f; fadeTo = 1024.0f; k = 1.275f; }
		if (farUnits != 0 || (tag & 8) != 0)
		{
			extern Vector TS_AimEye();
			extern bool TSParticles_InView(const float* at);
			const float d = (ent->origin - TS_AimEye()).Length();
			if (farUnits != 0)
			{
				if (!(d < (float)(gHUD.m_iFOV < 40 ? farUnits * 2 : farUnits)))
					return 0;
				if (!TSParticles_InView(ent->origin))
					return 0;
				if (d > fadeFrom && gHUD.m_iFOV >= 80)
				{
					ent->curstate.renderfx = 0;
					ent->curstate.rendermode = kRenderTransColor;
					ent->curstate.renderamt = (int)((fadeTo - d) * k);
				}
			}
			if ((tag & 8) != 0)
			{
				int body;
				if (g_tsFx.low)
					body = 0;
				else if (gHUD.m_iFOV < 80 && gHUD.m_iFOV < 14 && d < 2048.0f)
					body = 3;
				else if (gHUD.m_iFOV < 80 && gHUD.m_iFOV < 41 && d < 512.0f)
					body = 2;
				else if (d > 256.0f)
					body = 0;
				else if (d <= 128.0f)
					body = d <= 64.0f ? 3 : 2;
				else
					body = 1;
				ent->curstate.body = body;
			}
		}
	}

	// each frame every entity passes this function, so the overview hooks it to filter the overview entities
	// in spectator mode:
	// each frame every entity passes this function, so the overview hooks
	// it to filter the overview entities

	if (0 != g_iUser1)
	{
		gHUD.m_Spectator.AddOverviewEntity(type, ent, modelname);

		if ((g_iUser1 == OBS_IN_EYE || gHUD.m_Spectator.m_pip->value == INSET_IN_EYE) &&
			ent->index == g_iUser2)
			return 0; // don't draw the player we are following in eye
	}

	return 1;
}

/*
=========================
HUD_TxferLocalOverrides

The server sends us our origin with extra precision as part of the clientdata structure, not during the normal
playerstate update in entity_state_t.  In order for these overrides to eventually get to the appropriate playerstate
structure, we need to copy them into the state structure at this point.
=========================
*/
extern float g_flTSOwnHealth; // ts_hud.cpp
float g_tsLocalFov = 0.0f; // the LIVE local fov from clientdata (pev->fov travels here, NOT via
                           // the SetFOV msg — gHUD.m_iFOV never sees the TS scope zoom)

void DLLEXPORT HUD_TxferLocalOverrides(struct entity_state_s* state, const struct clientdata_s* client)
{
	g_tsLocalFov = client->fov;
	g_flTSOwnHealth = client->health; // H9: ts_hud.h
	//	RecClTxferLocalOverrides(state, client);

	VectorCopy(client->origin, state->origin);

	// Spectator
	state->iuser1 = client->iuser1;
	state->iuser2 = client->iuser2;

	// Duck prevention
	state->iuser3 = client->iuser3;

	// Fire prevention
	H9Gore_NoteOwnState(state->number, state->iuser4, client->iuser4, client->health); // H9: what his body lacks, before his stunt bits overwrite it
	state->iuser4 = client->iuser4;
}

/*
=========================
HUD_ProcessPlayerState

We have received entity_state_t for this player over the network.  We need to copy appropriate fields to the
playerstate structure
=========================
*/
void DLLEXPORT HUD_ProcessPlayerState(struct entity_state_s* dst, const struct entity_state_s* src)
{
	//	RecClProcessPlayerState(dst, src);

	// H9: over 100 the server says no more than that he lives (dlls/client.cpp H9_HEALTH_UNTOLD, for the engine's lag compensation). The engine has just
	// copied the packet's word into his entity: 0 there, "not told", for all who read it (the name plates, the overview).
	if (src->health > 100)
	{
		if (cl_entity_t* const who = gEngfuncs.GetEntityByIndex(src->number))
			who->curstate.health = 0;
	}

	// Copy in network data
	VectorCopy(src->origin, dst->origin);
	VectorCopy(src->angles, dst->angles);

	VectorCopy(src->velocity, dst->velocity);

	dst->frame = src->frame;
	dst->modelindex = src->modelindex;
	dst->skin = src->skin;
	dst->effects = src->effects;
	dst->weaponmodel = src->weaponmodel;
	dst->movetype = src->movetype;
	dst->sequence = src->sequence;
	dst->animtime = src->animtime;

	dst->solid = src->solid;
	H9Gore_NotePlayer(src->number, src->iuser4, src->solid);

	dst->rendermode = src->rendermode;
	dst->renderamt = src->renderamt;
	dst->rendercolor.r = src->rendercolor.r;
	dst->rendercolor.g = src->rendercolor.g;
	dst->rendercolor.b = src->rendercolor.b;
	dst->renderfx = src->renderfx;

	dst->framerate = src->framerate;
	dst->body = src->body;

	memcpy(&dst->controller[0], &src->controller[0], 4 * sizeof(byte));
	memcpy(&dst->blending[0], &src->blending[0], 2 * sizeof(byte));

	VectorCopy(src->basevelocity, dst->basevelocity);

	dst->friction = src->friction;
	dst->gravity = src->gravity;
	dst->gaitsequence = src->gaitsequence;
	dst->spectator = src->spectator;
	dst->usehull = src->usehull;
	dst->playerclass = src->playerclass;
	dst->team = src->team;
	dst->colormap = src->colormap;


	// Save off some data so other areas of the Client DLL can get to it
	cl_entity_t* player = gEngfuncs.GetLocalPlayer(); // Get the local player's index
	if (dst->number == player->index)
	{
		g_iPlayerClass = dst->playerclass;
		g_iTeamNumber = dst->team;

		g_iUser1 = src->iuser1;
		g_iUser2 = src->iuser2;
		g_iUser3 = src->iuser3;
	}
}

/*
=========================
HUD_TxferPredictionData

Because we can predict an arbitrary number of frames before the server responds with an update, we need to be able to copy client side prediction data in
 from the state that the server ack'd receiving, which can be anywhere along the predicted frame path ( i.e., we could predict 20 frames into the future and the server ack's
 up through 10 of those frames, so we need to copy persistent client-side only state from the 10th predicted frame to the slot the server
 update is occupying.
=========================
*/
void DLLEXPORT HUD_TxferPredictionData(struct entity_state_s* ps, const struct entity_state_s* pps, struct clientdata_s* pcd, const struct clientdata_s* ppcd, struct weapon_data_s* wd, const struct weapon_data_s* pwd)
{
	//	RecClTxferPredictionData(ps, pps, pcd, ppcd, wd, pwd);

	ps->oldbuttons = pps->oldbuttons;
	ps->flFallVelocity = pps->flFallVelocity;
	ps->iStepLeft = pps->iStepLeft;
	ps->playerclass = pps->playerclass;

	pcd->viewmodel = ppcd->viewmodel;
	pcd->m_iId = ppcd->m_iId;
	pcd->ammo_shells = ppcd->ammo_shells;
	pcd->ammo_nails = ppcd->ammo_nails;
	pcd->ammo_cells = ppcd->ammo_cells;
	pcd->ammo_rockets = ppcd->ammo_rockets;
	pcd->m_flNextAttack = ppcd->m_flNextAttack;
	pcd->fov = ppcd->fov;
	pcd->weaponanim = ppcd->weaponanim;
	pcd->tfstate = ppcd->tfstate;
	pcd->maxspeed = ppcd->maxspeed;

	pcd->deadflag = ppcd->deadflag;

	// Spectating or not dead == get control over view angles.
	g_iAlive = (0 != ppcd->iuser1 || (pcd->deadflag == DEAD_NO));

	// Spectator
	pcd->iuser1 = ppcd->iuser1;
	pcd->iuser2 = ppcd->iuser2;

	// Duck prevention
	pcd->iuser3 = ppcd->iuser3;

	if (0 != gEngfuncs.IsSpectateOnly())
	{
		// in specator mode we tell the engine who we want to spectate and how
		// iuser3 is not used for duck prevention (since the spectator can't duck at all)
		pcd->iuser1 = g_iUser1; // observer mode
		pcd->iuser2 = g_iUser2; // first target
		pcd->iuser3 = g_iUser3; // second target
	}

	// Fire prevention
	pcd->iuser4 = ppcd->iuser4;

	pcd->fuser2 = ppcd->fuser2;
	pcd->fuser3 = ppcd->fuser3;

	VectorCopy(ppcd->vuser1, pcd->vuser1);
	VectorCopy(ppcd->vuser2, pcd->vuser2);
	VectorCopy(ppcd->vuser3, pcd->vuser3);
	VectorCopy(ppcd->vuser4, pcd->vuser4);

	memcpy(wd, pwd, MAX_WEAPONS * sizeof(weapon_data_t));
}

#if defined(BEAM_TEST)
// Note can't index beam[ 0 ] in Beam callback, so don't use that index
// Room for 1 beam ( 0 can't be used )
static cl_entity_t beams[2];

void BeamEndModel()
{
	cl_entity_t *player, *model;
	int modelindex;
	struct model_s* mod;

	// Load it up with some bogus data
	player = gEngfuncs.GetLocalPlayer();
	if (!player)
		return;

	mod = gEngfuncs.CL_LoadModel("models/sentry3.mdl", &modelindex);
	if (!mod)
		return;

	// Slot 1
	model = &beams[1];

	*model = *player;
	model->player = 0;
	model->model = mod;
	model->curstate.modelindex = modelindex;

	// Move it out a bit
	model->origin[0] = player->origin[0] - 100;
	model->origin[1] = player->origin[1];

	model->attachment[0] = model->origin;
	model->attachment[1] = model->origin;
	model->attachment[2] = model->origin;
	model->attachment[3] = model->origin;

	gEngfuncs.CL_CreateVisibleEntity(ET_NORMAL, model);
}

void Beams()
{
	static float lasttime;
	float curtime;
	struct model_s* mod;
	int index;

	BeamEndModel();

	curtime = gEngfuncs.GetClientTime();
	float end[3];

	if ((curtime - lasttime) < 10.0)
		return;

	mod = gEngfuncs.CL_LoadModel("sprites/laserbeam.spr", &index);
	if (!mod)
		return;

	lasttime = curtime;

	end[0] = v_origin.x + 100;
	end[1] = v_origin.y + 100;
	end[2] = v_origin.z;

	BEAM* p1;
	p1 = gEngfuncs.pEfxAPI->R_BeamEntPoint(-1, end, index,
		10.0, 2.0, 0.3, 1.0, 5.0, 0.0, 1.0, 1.0, 1.0, 1.0);
}
#endif

/*
=========================
HUD_CreateEntities
	
Gives us a chance to add additional entities to the render this frame
=========================
*/
void DLLEXPORT HUD_CreateEntities()
{
	//	RecClCreateEntities();

#if defined(BEAM_TEST)
	Beams();
#endif

	// Add in any game specific objects
	Game_AddObjects();

	H9ChatBubble_CreateEntities(); // H9: the typing sprites this client draws in the player's colour (h9_chatbubble.cpp)

	// H9: your own legs and lower body in first person (h9_body.cpp, cl_h9_body)
	H9Body_CreateEntities();

	// H9: severed limbs (h9_gore.cpp, cl_h9_gore)
	H9Gore_CreateEntities();

	// H9: one step of the dead bodies that fall (h9_ragdoll.cpp, cl_h9_ragdoll); every draw of the frame shows that pose
	H9Ragdoll_Step();

	// H9 adventure: the character screen's figures in front of the view (ms/ms_charsel.cpp)
	MSCharSel_CreateEntities();

	// TS slow-motion ghost trails — the original calls its blur spawner from here
	// (HUD_CreateEntities export @0x1bce0 → FUN_10034e80 → FUN_10029780).
	TS_UpdateMotionBlur();

	// H9 adventure: the Sandevistan's afterimages of the players the server says run it (h9_implantfx.cpp, MSImpGhost)
	H9ImplantFx_CreateEntities();
	H9Para_CreateEntities(); // H9 Strategy: the parachutes over those who hang under one (h9_parachute_view.cpp)
	H9VehCrew_CreateEntities(); // H9 Strategy: the people in the vehicles' seats (h9_vehcrew.cpp, cl_h9_veh_crew)
	H9HealFx_CreateEntities(); // H9: the light and the crosses about whoever is being healed (h9_healfx.cpp)
	H9Medpack_CreateEntities(); // H9 Strategy: the medpack's heal beams and motes (h9_medpack_fx.cpp)

	GetClientVoiceMgr()->CreateEntities();
}


/*
=========================
HUD_StudioEvent

The entity's studio model description indicated an event was
fired during this frame, handle the event by it's tag ( e.g., muzzleflash, sound )
=========================
*/
void DLLEXPORT HUD_StudioEvent(const struct mstudioevent_s* event, const struct cl_entity_s* entity)
{
	//	RecClStudioEvent(event, entity);

	// TS: the weapon FIRE EVENTS draw the muzzle flare sprite at the fired barrel
	// (EV_TSFire/EV_TSFireLinked -> EV_TSMuzzleFlare, like the original's fire core). The
	// viewmodels ALSO embed 5001/5011/5021/5031 muzzle events on their shoot sequences — letting
	// the engine R_MuzzleFlash render those DOUBLED the flash (and on the akimbos betrayed the
	// per-gun positions). Suppressed: the event handlers own the flashes.
	bool iMuzzleFlash = false;


	switch (event->event)
	{
	case 5001:
		if (iMuzzleFlash)
			gEngfuncs.pEfxAPI->R_MuzzleFlash((float*)&entity->attachment[0], atoi(event->options));
		break;
	case 5011:
		if (iMuzzleFlash)
			gEngfuncs.pEfxAPI->R_MuzzleFlash((float*)&entity->attachment[1], atoi(event->options));
		break;
	case 5021:
		if (iMuzzleFlash)
			gEngfuncs.pEfxAPI->R_MuzzleFlash((float*)&entity->attachment[2], atoi(event->options));
		break;
	case 5031:
		if (iMuzzleFlash)
			gEngfuncs.pEfxAPI->R_MuzzleFlash((float*)&entity->attachment[3], atoi(event->options));
		break;
	case 5002:
		gEngfuncs.pEfxAPI->R_SparkEffect((float*)&entity->attachment[0], atoi(event->options), -100, 100);
		break;
	// Client side sound
	case 5004:
		gEngfuncs.pfnPlaySoundByNameAtLocation((char*)event->options, 1.0, (float*)&entity->attachment[0]);
		break;
	default:
		break;
	}
}

/*
=================
CL_UpdateTEnts

Simulation and cleanup of temporary entities
=================
*/
float g_flClientGravity = 800.0f; // client.dll DAT_100963ec (initial 800)

void DLLEXPORT HUD_TempEntUpdate(
	double frametime,			  // Simulation time
	double client_time,			  // Absolute time on client
	double cl_gravity,			  // True gravity on client
	TEMPENTITY** ppTempEntFree,	  // List of freed temporary ents
	TEMPENTITY** ppTempEntActive, // List
	int (*Callback_AddVisibleEntity)(cl_entity_t* pEntity),
	void (*Callback_TempEntPlaySound)(TEMPENTITY* pTemp, float damp))
{
	//	RecClTempEntUpdate(frametime, client_time, cl_gravity, ppTempEntFree, ppTempEntActive, Callback_AddVisibleEntity, Callback_TempEntPlaySound);

	static int gTempEntFrame = 0;
	int i;
	TEMPENTITY *pTemp, *pnext, *pprev;
	float freq, gravity, gravitySlow, life, fastFreq;

	Vector vAngles;

	gEngfuncs.GetViewAngles((float*)vAngles);

	if (g_pParticleMan)
		g_pParticleMan->SetVariables(cl_gravity, vAngles);

	// Nothing to simulate
	if (!*ppTempEntActive)
		return;

	// client.dll keeps cl_gravity for its particle pool's fall, after this same test (0x1001bd25 ->
	// DAT_100963ec)
	g_flClientGravity = (float)cl_gravity;

	// in order to have tents collide with players, we have to run the player prediction code so
	// that the client has the player list. We run this code once when we detect any COLLIDEALL
	// tent, then set this bool to true so the code doesn't get run again if there's more than
	// one COLLIDEALL ent for this update. (often are).
	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);

	// Store off the old count
	gEngfuncs.pEventAPI->EV_PushPMStates();

	// Now add in all of the players.
	gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);

	// !!!BUGBUG	-- This needs to be time based
	gTempEntFrame = (gTempEntFrame + 1) & 31;

	pTemp = *ppTempEntActive;

	// !!! Don't simulate while paused....  This is sort of a hack, revisit.
	if (frametime <= 0)
	{
		while (pTemp)
		{
			if ((pTemp->flags & FTENT_NOMODEL) == 0)
			{
				Callback_AddVisibleEntity(&pTemp->entity);
			}
			pTemp = pTemp->next;
		}
		goto finish;
	}

	pprev = NULL;
	freq = client_time * 0.01;
	fastFreq = client_time * 5.5;
	gravity = -frametime * cl_gravity;
	gravitySlow = gravity * 0.5;

	while (pTemp)
	{
		bool active;

		active = true;

		life = pTemp->die - client_time;
		pnext = pTemp->next;
		if (life < 0)
		{
			if ((pTemp->flags & FTENT_FADEOUT) != 0)
			{
				if (pTemp->entity.curstate.rendermode == kRenderNormal)
					pTemp->entity.curstate.rendermode = kRenderTransTexture;
				pTemp->entity.curstate.renderamt = pTemp->entity.baseline.renderamt * (1 + life * pTemp->fadeSpeed);
				if (pTemp->entity.curstate.renderamt <= 0)
					active = false;
			}
			else
				active = false;
		}
		if (!active) // Kill it
		{
			pTemp->next = *ppTempEntFree;
			*ppTempEntFree = pTemp;
			if (!pprev) // Deleting at head of list
				*ppTempEntActive = pnext;
			else
				pprev->next = pnext;
		}
		else
		{
			pprev = pTemp;

			VectorCopy(pTemp->entity.origin, pTemp->entity.prevstate.origin);

			if ((pTemp->flags & FTENT_SPARKSHOWER) != 0)
			{
				// Adjust speed if it's time
				// Scale is next think time
				if (client_time > pTemp->entity.baseline.scale)
				{
					// Show Sparks
					gEngfuncs.pEfxAPI->R_SparkEffect(pTemp->entity.origin, 8, -200, 200);

					// Reduce life
					pTemp->entity.baseline.framerate -= 0.1;

					if (pTemp->entity.baseline.framerate <= 0.0)
					{
						pTemp->die = client_time;
					}
					else
					{
						// So it will die no matter what
						pTemp->die = client_time + 0.5;

						// Next think
						pTemp->entity.baseline.scale = client_time + 0.1;
					}
				}
			}
			else if ((pTemp->flags & FTENT_PLYRATTACHMENT) != 0)
			{
				cl_entity_t* pClient;

				pClient = gEngfuncs.GetEntityByIndex(pTemp->clientIndex);

				VectorAdd(pClient->origin, pTemp->tentOffset, pTemp->entity.origin);
			}
			else if ((pTemp->flags & FTENT_SINEWAVE) != 0)
			{
				pTemp->x += pTemp->entity.baseline.origin[0] * frametime;
				pTemp->y += pTemp->entity.baseline.origin[1] * frametime;

				pTemp->entity.origin[0] = pTemp->x + sin(pTemp->entity.baseline.origin[2] + client_time * pTemp->entity.prevstate.frame) * (10 * pTemp->entity.curstate.framerate);
				pTemp->entity.origin[1] = pTemp->y + sin(pTemp->entity.baseline.origin[2] + fastFreq + 0.7) * (8 * pTemp->entity.curstate.framerate);
				pTemp->entity.origin[2] += pTemp->entity.baseline.origin[2] * frametime;
			}
			else if ((pTemp->flags & FTENT_SPIRAL) != 0)
			{
				float s, c;
				s = sin(pTemp->entity.baseline.origin[2] + fastFreq);
				c = cos(pTemp->entity.baseline.origin[2] + fastFreq);

				// (int)(intptr_t) — pTemp is just a per-entity phase seed; truncation is fine (64-bit safe).
				pTemp->entity.origin[0] += pTemp->entity.baseline.origin[0] * frametime + 8 * sin(client_time * 20 + (int)(intptr_t)pTemp);
				pTemp->entity.origin[1] += pTemp->entity.baseline.origin[1] * frametime + 4 * sin(client_time * 30 + (int)(intptr_t)pTemp);
				pTemp->entity.origin[2] += pTemp->entity.baseline.origin[2] * frametime;
			}

			else
			{
				for (i = 0; i < 3; i++)
					pTemp->entity.origin[i] += pTemp->entity.baseline.origin[i] * frametime;
			}

			if ((pTemp->flags & FTENT_SPRANIMATE) != 0)
			{
				pTemp->entity.curstate.frame += frametime * pTemp->entity.curstate.framerate;
				if (pTemp->entity.curstate.frame >= pTemp->frameMax)
				{
					pTemp->entity.curstate.frame = pTemp->entity.curstate.frame - (int)(pTemp->entity.curstate.frame);

					if ((pTemp->flags & FTENT_SPRANIMATELOOP) == 0)
					{
						// this animating sprite isn't set to loop, so destroy it.
						pTemp->die = client_time;
						pTemp = pnext;
						continue;
					}
				}
			}
			else if ((pTemp->flags & FTENT_SPRCYCLE) != 0)
			{
				pTemp->entity.curstate.frame += frametime * 10;
				if (pTemp->entity.curstate.frame >= pTemp->frameMax)
				{
					pTemp->entity.curstate.frame = pTemp->entity.curstate.frame - (int)(pTemp->entity.curstate.frame);
				}
			}
// Experiment
#if 0
			if ( pTemp->flags & FTENT_SCALE )
				pTemp->entity.curstate.framerate += 20.0 * (frametime / pTemp->entity.curstate.framerate);
#endif

			if ((pTemp->flags & FTENT_ROTATE) != 0)
			{
				pTemp->entity.angles[0] += pTemp->entity.baseline.angles[0] * frametime;
				pTemp->entity.angles[1] += pTemp->entity.baseline.angles[1] * frametime;
				pTemp->entity.angles[2] += pTemp->entity.baseline.angles[2] * frametime;

				VectorCopy(pTemp->entity.angles, pTemp->entity.latched.prevangles);
			}

			if ((pTemp->flags & (FTENT_COLLIDEALL | FTENT_COLLIDEWORLD)) != 0)
			{
				Vector traceNormal;
				float traceFraction = 1;

				if ((pTemp->flags & FTENT_COLLIDEALL) != 0)
				{
					pmtrace_t pmtrace;
					physent_t* pe;

					gEngfuncs.pEventAPI->EV_SetTraceHull(2);

					gEngfuncs.pEventAPI->EV_PlayerTrace(pTemp->entity.prevstate.origin, pTemp->entity.origin, PM_STUDIO_BOX, -1, &pmtrace);


					if (pmtrace.fraction != 1)
					{
						pe = gEngfuncs.pEventAPI->EV_GetPhysent(pmtrace.ent);

						if (0 == pmtrace.ent || (pe->info != pTemp->clientIndex))
						{
							traceFraction = pmtrace.fraction;
							VectorCopy(pmtrace.plane.normal, traceNormal);

							if (pTemp->hitcallback)
							{
								(*pTemp->hitcallback)(pTemp, &pmtrace);
							}
						}
					}
				}
				else if ((pTemp->flags & FTENT_COLLIDEWORLD) != 0)
				{
					pmtrace_t pmtrace;

					gEngfuncs.pEventAPI->EV_SetTraceHull(2);

					gEngfuncs.pEventAPI->EV_PlayerTrace(pTemp->entity.prevstate.origin, pTemp->entity.origin, PM_STUDIO_BOX | PM_WORLD_ONLY, -1, &pmtrace);

					if (pmtrace.fraction != 1)
					{
						traceFraction = pmtrace.fraction;
						VectorCopy(pmtrace.plane.normal, traceNormal);

						if ((pTemp->flags & FTENT_SPARKSHOWER) != 0)
						{
							// Chop spark speeds a bit more
							//
							VectorScale(pTemp->entity.baseline.origin, 0.6, pTemp->entity.baseline.origin);

							if (Length(pTemp->entity.baseline.origin) < 10)
							{
								pTemp->entity.baseline.framerate = 0.0;
							}
						}

						if (pTemp->hitcallback)
						{
							(*pTemp->hitcallback)(pTemp, &pmtrace);
						}
					}
				}

				if (traceFraction != 1) // Decent collision now, and damping works
				{
					float proj, damp;

					// Place at contact point
					VectorMA(pTemp->entity.prevstate.origin, traceFraction * frametime, pTemp->entity.baseline.origin, pTemp->entity.origin);
					// Damp velocity
					damp = pTemp->bounceFactor;
					if ((pTemp->flags & (FTENT_GRAVITY | FTENT_SLOWGRAVITY)) != 0)
					{
						damp *= 0.5;
						if (traceNormal[2] > 0.9) // Hit floor?
						{
							if (pTemp->entity.baseline.origin[2] <= 0 && pTemp->entity.baseline.origin[2] >= gravity * 3)
							{
								damp = 0; // Stop
								pTemp->flags &= ~(FTENT_ROTATE | FTENT_GRAVITY | FTENT_SLOWGRAVITY | FTENT_COLLIDEWORLD | FTENT_SMOKETRAIL);
								pTemp->entity.angles[0] = 0;
								pTemp->entity.angles[2] = 0;
							}
						}
					}

					if ((pTemp->hitSound) != 0)
					{
						Callback_TempEntPlaySound(pTemp, damp);
					}

					if ((pTemp->flags & FTENT_COLLIDEKILL) != 0)
					{
						// die on impact
						pTemp->flags &= ~FTENT_FADEOUT;
						pTemp->die = client_time;
					}
					else
					{
						// Reflect velocity
						if (damp != 0)
						{
							proj = DotProduct(pTemp->entity.baseline.origin, traceNormal);
							VectorMA(pTemp->entity.baseline.origin, -proj * 2, traceNormal, pTemp->entity.baseline.origin);
							// Reflect rotation (fake)

							pTemp->entity.angles[1] = -pTemp->entity.angles[1];
						}

						if (damp != 1)
						{

							VectorScale(pTemp->entity.baseline.origin, damp, pTemp->entity.baseline.origin);
							VectorScale(pTemp->entity.angles, 0.9, pTemp->entity.angles);
						}
					}
				}
			}


			if ((pTemp->flags & FTENT_FLICKER) != 0 && gTempEntFrame == pTemp->entity.curstate.effects)
			{
				dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0);
				VectorCopy(pTemp->entity.origin, dl->origin);
				dl->radius = 60;
				dl->color.r = 255;
				dl->color.g = 120;
				dl->color.b = 0;
				dl->die = client_time + 0.01;
			}

			if ((pTemp->flags & FTENT_SMOKETRAIL) != 0)
			{
				gEngfuncs.pEfxAPI->R_RocketTrail(pTemp->entity.prevstate.origin, pTemp->entity.origin, 1);
			}

			if ((pTemp->flags & FTENT_GRAVITY) != 0)
				pTemp->entity.baseline.origin[2] += gravity;
			else if ((pTemp->flags & FTENT_SLOWGRAVITY) != 0)
				pTemp->entity.baseline.origin[2] += gravitySlow;

			if ((pTemp->flags & FTENT_CLIENTCUSTOM) != 0)
			{
				if (pTemp->callback)
				{
					(*pTemp->callback)(pTemp, frametime, client_time);
				}
			}

			// Cull to PVS (not frustum cull, just PVS)
			if ((pTemp->flags & FTENT_NOMODEL) == 0)
			{
				if (0 == Callback_AddVisibleEntity(&pTemp->entity))
				{
					if ((pTemp->flags & FTENT_PERSIST) == 0)
					{
						pTemp->die = client_time;		// If we can't draw it this frame, just dump it.
						pTemp->flags &= ~FTENT_FADEOUT; // Don't fade out, just die
					}
				}
			}
		}
		pTemp = pnext;
	}

finish:
	// Restore state info
	gEngfuncs.pEventAPI->EV_PopPMStates();
}

/*
=================
HUD_GetUserEntity

If you specify negative numbers for beam start and end point entities, then
  the engine will call back into this function requesting a pointer to a cl_entity_t 
  object that describes the entity to attach the beam onto.

Indices must start at 1, not zero.
=================
*/
cl_entity_t DLLEXPORT* HUD_GetUserEntity(int index)
{
	//	RecClGetUserEntity(index);

#if defined(BEAM_TEST)
	// None by default, you would return a valic pointer if you create a client side
	//  beam and attach it to a client side entity.
	if (index > 0 && index <= 1)
	{
		return &beams[index];
	}
	else
	{
		return NULL;
	}
#else
	return NULL;
#endif
}
