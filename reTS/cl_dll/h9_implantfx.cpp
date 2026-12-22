// ---- H9 implant effects: the engine's part ------------------------------------------------------------------------------------------
// h9_implantfx.h is the outline; the messages, the easing, the pitch, the trail and the afterimages' timing are h9_implantfx_calc.h.
// Here: the hooks, the tint and the trail drawn over the view, and the afterimages as temporary entities drawn by the studio renderer
// as their owner (as TS's slow-motion ghosts are, ts_motionblur.cpp), in a green glow shell.

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "studio.h"
#include "r_studioint.h"
#include "r_efx.h"
#include "triangleapi.h"
#include "player_info.h"
#include "h9_chatbubble.h" // H9_IsCloaked
#include "h9_screencopy.h"
#include "h9_implantfx.h"
#include "h9_implantfx_calc.h"
#include "ms/implanthud.h" // MSImplantHud_SetFxHandler: MSImp op 3 comes through it
#include "h9_implantpose.h" // H9ImplantPose_Ghost: the player's left-hand gesture as his effect starts

#include <math.h>
#include <stdio.h>
#include <string.h>

extern engine_studio_api_t IEngineStudio;
extern float g_flClientSlow;	   // ts_powerup_hud.cpp: TS's own eased slow factor (1 normal)
extern "C" int CL_IsThirdPerson(); // in_camera.cpp

namespace
{
using namespace h9ifx;

const int GHOST_TAG = 0x48394658; // curstate.iuser3 of an afterimage ("H9FX")

h9ifx::Run s_run;
h9ifx::Trailers s_trail;
cvar_t* s_cvLevel = nullptr;
bool s_bInited = false;

// the owner's gait while an afterimage is drawn as him (GhostBegin to GhostEnd)
player_info_t* s_savedFor = nullptr;
player_info_t s_saved;

float Now()
{
	return (float)gEngfuncs.GetClientTime();
}

// MSImp op 3, from ms/implanthud.cpp
void OnFx(int effect, bool on, int rate, float seconds)
{
	if (effect < 1 || effect > FX_LAST)
		return;
	if (on)
		Start(s_run, Now(), seconds, rate, effect);
	else
		Stop(s_run, Now());
}

int __MsgFunc_MSImpGhost(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Ghost g;
	if (DecodeGhost((const unsigned char*)pbuf, iSize, g))
	{
		Apply(s_trail, g, Now());
		H9ImplantPose_Ghost(g.ent, g.effect, g.on);
	}
	return 1;
}

// cl_h9_implantfx_test <seconds> <rate> [entindex]
void CmdTest()
{
	float seconds;
	int rate;
	TestArgs(gEngfuncs.Cmd_Argc() > 1 ? gEngfuncs.Cmd_Argv(1) : nullptr, gEngfuncs.Cmd_Argc() > 2 ? gEngfuncs.Cmd_Argv(2) : nullptr, seconds,
		rate);
	const float now = Now();
	Start(s_run, now, seconds, rate);
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	Ghost g;
	g.effect = FX_SANDEVISTAN;
	g.on = true;
	g.seconds = seconds;
	if (local != nullptr && local->index >= 1 && local->index < MAX_ENTS)
	{
		g.ent = local->index;
		Apply(s_trail, g, now);
	}
	int other = 0;
	if (gEngfuncs.Cmd_Argc() > 3)
	{
		other = atoi(gEngfuncs.Cmd_Argv(3));
		if (other >= 1 && other < MAX_ENTS)
		{
			g.ent = other;
			Apply(s_trail, g, now);
		}
		else
			other = 0;
	}
	gEngfuncs.Con_Printf("Sandevistan effects for %.1f s, the world at %d%% (cl_h9_implantfx %.2f). Your afterimages show in third person%s.\n",
		seconds, rate, s_cvLevel != nullptr ? s_cvLevel->value : 1.0f, other ? ", and the player's you named" : "");
}

bool IsPlayerIndex(int idx)
{
	return idx >= 1 && idx <= gEngfuncs.GetMaxClients() && idx < MAX_PLAYERS_HUD;
}

// Fading an afterimage: its additive copy and its shell grow fainter, the shell thinner
void GhostThink(struct tempent_s* te, float frametime, float currenttime)
{
	(void)frametime;
	const float fade = GhostFade(currenttime - te->entity.curstate.vuser4[0]);
	if (fade <= 0.0f)
	{
		te->entity.curstate.renderamt = 0;
		te->die = currenttime - 1.0f;
		return;
	}
	te->entity.curstate.renderamt = (int)(GHOST_AMT * fade + 0.5f);
	int r, g, b;
	GhostColor((int)te->entity.curstate.vuser3[0], fade, r, g, b);
	te->entity.curstate.rendercolor.r = (byte)r;
	te->entity.curstate.rendercolor.g = (byte)g;
	te->entity.curstate.rendercolor.b = (byte)b;
}

void SpawnGhost(int idx, cl_entity_t* ent, int effect, float now)
{
	TEMPENTITY* te = gEngfuncs.pEfxAPI->CL_TentEntAllocCustom((float*)&ent->origin, ent->model, 0, GhostThink);
	if (te == nullptr)
		return;
	entity_state_t* ps = IEngineStudio.GetPlayerState(idx - 1);
	te->entity.curstate = ps != nullptr ? *ps : ent->curstate;
	entity_state_t& cs = te->entity.curstate;

	// the pose of this moment, held: his sequence at the frame the renderer would draw now
	cs.sequence = ent->curstate.sequence;
	cs.frame = ent->curstate.frame;
	cs.framerate = 0;
	cs.animtime = now;
	model_t* model = IEngineStudio.SetupPlayerModel(idx - 1);
	studiohdr_t* hdr = model != nullptr ? (studiohdr_t*)IEngineStudio.Mod_Extradata(model) : nullptr;
	if (hdr != nullptr && ent->curstate.sequence >= 0 && ent->curstate.sequence < hdr->numseq)
	{
		const mstudioseqdesc_t* seq = (const mstudioseqdesc_t*)((const byte*)hdr + hdr->seqindex) + ent->curstate.sequence;
		cs.frame = FrozenFrame(ent->curstate.frame, ent->curstate.animtime, ent->curstate.framerate, seq->fps, seq->numframes,
			(seq->flags & STUDIO_LOOPING) != 0, now);
	}
	// the legs too: his gait sequence, frame and yaw, given to the renderer while it draws this (GhostBegin)
	player_info_t* pi = IEngineStudio.PlayerInfo(idx - 1);
	cs.iuser2 = ps != nullptr ? ps->gaitsequence : 0;
	cs.vuser4[1] = pi != nullptr ? pi->gaitframe : 0.0f;
	cs.vuser4[2] = pi != nullptr ? pi->gaityaw : ent->angles[1]; // yaw
	if (pi == nullptr)
		cs.iuser2 = 0;

	cs.number = idx;
	cs.origin = ent->origin;
	cs.angles = ent->angles;
	te->entity.angles = ent->angles;
	te->entity.origin = ent->origin;
	cs.iuser1 = idx;		// the owner
	cs.iuser3 = GHOST_TAG;	// an afterimage
	cs.iuser4 = 0;			// none of TS's stunt bits
	cs.vuser4[0] = now;		// born
	cs.vuser3[0] = (float)effect;
	cs.effects = 0;
	cs.rendermode = kRenderTransAdd;
	cs.renderfx = kRenderFxGlowShell;
	cs.renderamt = (int)GHOST_AMT;
	int r, g, b;
	GhostColor(effect, 1.0f, r, g, b);
	cs.rendercolor.r = (byte)r;
	cs.rendercolor.g = (byte)g;
	cs.rendercolor.b = (byte)b;
	te->die = now + GHOST_LIFE;
}

void Vert(float x, float y, float zoom, float a, const float tint[3])
{
	float u, v;
	TrailUV(x, y, (float)ScreenWidth, (float)ScreenHeight, zoom, u, v);
	gEngfuncs.pTriAPI->Color4f(tint[0], tint[1], tint[2], Clamp(a, 0.0f, 1.0f));
	gEngfuncs.pTriAPI->TexCoord2f(u, v);
	gEngfuncs.pTriAPI->Vertex3f(x, y, 0);
}

// One layer of the trail: the copy, larger, over a frame along the screen's edges, fading inward
void DrawLayer(const Layer& l, const float tint[3])
{
	const float W = (float)ScreenWidth, H = (float)ScreenHeight;
	const float ix = W * l.inset * 0.5f, iy = H * l.inset * 0.5f;
	// outer corners, then inner ones: TL, TR, BR, BL
	const float ox[4] = {0, W, W, 0}, oy[4] = {0, 0, H, H};
	const float jx[4] = {ix, W - ix, W - ix, ix}, jy[4] = {iy, iy, H - iy, H - iy};
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	tri->Begin(TRI_QUADS);
	for (int s = 0; s < 4; s++)
	{
		const int n = (s + 1) % 4;
		Vert(ox[s], oy[s], l.zoom, l.alpha, tint);
		Vert(ox[n], oy[n], l.zoom, l.alpha, tint);
		Vert(jx[n], jy[n], l.zoom, 0.0f, tint);
		Vert(jx[s], jy[s], l.zoom, 0.0f, tint);
	}
	tri->End();
}

} // namespace

void H9ImplantFx_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_run.Clear();
	s_trail.Clear();
	s_cvLevel = CVAR_CREATE("cl_h9_implantfx", "1", FCVAR_ARCHIVE); // how strong the implants' screen effects are for you (the Sandevistan's green tint and the trail at the screen's edges): 1 full, 0 off, between them fainter
	gEngfuncs.pfnAddCommand("cl_h9_implantfx_test", CmdTest);
	gEngfuncs.pfnHookUserMsg("MSImpGhost", __MsgFunc_MSImpGhost);
	MSImplantHud_SetFxHandler(OnFx);
}

void H9ImplantFx_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_run.Clear();
	s_trail.Clear();
	s_savedFor = nullptr;
}

float H9ImplantFx_SoundSlow(int idx)
{
	const float env = Envelope(s_run, Now());
	if (env <= 0.0f)
		return g_flClientSlow;
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	const int me = local != nullptr ? local->index : 0;
	const bool player = IsPlayerIndex(idx);
	const int myTeam = IsPlayerIndex(me) ? g_PlayerExtraInfo[me].teamnumber : 0;
	const int theirTeam = player ? g_PlayerExtraInfo[idx].teamnumber : 0;
	return SoundSlow(g_flClientSlow, WorldSlow(env, s_run.rate), Slows(idx, me, player, myTeam, theirTeam));
}

void H9ImplantFx_DrawScreen()
{
	const float now = Now();
	const float env = Envelope(s_run, now);
	const float level = Level(s_cvLevel != nullptr ? s_cvLevel->value : 1.0f);
	if (env <= 0.0f || level <= 0.0f)
		return;

	// the trail at the edges, from a copy of the picture (OpenGL only; elsewhere nothing more than the tint)
	Layer layers[TRAIL_LAYERS];
	const int n = Trail(env, level, now, layers);
	if (n > 0 && H9ScreenCopy_Grab() && H9ScreenCopy_Bind())
	{
		triangleapi_t* tri = gEngfuncs.pTriAPI;
		const float tint[3] = {s_run.effect == FX_KERENZIKOV ? 1.0f : 0.55f, s_run.effect == FX_KERENZIKOV ? 0.8f : 1.0f, s_run.effect == FX_KERENZIKOV ? 0.45f : 0.7f};
		tri->RenderMode(kRenderTransAlpha);
		tri->CullFace(TRI_NONE);
		for (int i = n - 1; i >= 0; i--)
			DrawLayer(layers[i], tint);
		H9ScreenCopy_Unbind();
		tri->Color4f(1, 1, 1, 1);
		tri->CullFace(TRI_FRONT);
		tri->RenderMode(kRenderNormal);
	}

	// the tint (green, or amber for Kerenzikov)
	const int a = TintAlpha(env, level);
	if (a > 0)
	{
		int tr, tg, tb;
		EffectRGB(s_run.effect, tr, tg, tb);
		if (gEngfuncs.pfnFillRGBABlend != nullptr)
			gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, tr, tg, tb, a);
		else
			FillRGBA(0, 0, ScreenWidth, ScreenHeight, tr, tg, tb, a / 2); // additive: half as much
	}
}

void H9ImplantFx_CreateEntities()
{
	const float now = Now();
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	const bool third = CL_IsThirdPerson() != 0;
	const int last = gEngfuncs.GetMaxClients() < MAX_ENTS - 1 ? gEngfuncs.GetMaxClients() : MAX_ENTS - 1;
	for (int i = 1; i <= last; i++)
	{
		if (!Trailing(s_trail, i, now))
			continue;
		Trailer& t = s_trail.t[i];
		const bool mine = local != nullptr && i == local->index;
		if (mine && !third)
			continue; // in first person they would stand in the eyes
		cl_entity_t* ent = gEngfuncs.GetEntityByIndex(i);
		if (ent == nullptr || ent->model == nullptr || !ent->player)
			continue;
		if (!mine && local != nullptr && ent->curstate.messagenum != local->curstate.messagenum)
			continue; // not in this frame's view
		if ((ent->curstate.effects & EF_NODRAW) != 0 || H9_IsCloaked(ent->curstate))
			continue;
		const float dx = ent->origin[0] - t.at[0], dy = ent->origin[1] - t.at[1], dz = ent->origin[2] - t.at[2];
		if (!GhostDue(now, t.last, sqrtf(dx * dx + dy * dy + dz * dz)))
			continue;
		SpawnGhost(i, ent, t.effect, now);
		t.last = now;
		t.at[0] = ent->origin[0];
		t.at[1] = ent->origin[1];
		t.at[2] = ent->origin[2];
	}
}

bool H9ImplantFx_IsGhost(const struct cl_entity_s* ent)
{
	return ent != nullptr && ent->curstate.iuser3 == GHOST_TAG && ent->index == 0;
}

bool H9ImplantFx_GhostBegin(struct cl_entity_s* ent, int frameCount, struct entity_state_s* state)
{
	if (!H9ImplantFx_IsGhost(ent))
		return false;
	const int owner = ent->curstate.iuser1;
	if (!IsPlayerIndex(owner))
		return false;
	player_info_t* pi = IEngineStudio.PlayerInfo(owner - 1);
	if (pi == nullptr)
		return false;
	*state = ent->curstate;
	state->number = owner;
	state->gaitsequence = ent->curstate.iuser2;
	// the owner's gait as it was, and as already stepped this frame, so the renderer neither moves it nor his own
	s_saved = *pi;
	s_savedFor = pi;
	pi->gaitsequence = state->gaitsequence;
	pi->gaitframe = ent->curstate.vuser4[1];
	pi->gaityaw = ent->curstate.vuser4[2];
	pi->renderframe = frameCount;
	return true;
}

void H9ImplantFx_GhostEnd()
{
	if (s_savedFor != nullptr)
		*s_savedFor = s_saved;
	s_savedFor = nullptr;
}
