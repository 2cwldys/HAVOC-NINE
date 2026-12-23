// ---- H9 Strategy: the medpack's heal effects, the engine's part ----------------------------------------------------------------
// h9_medpack_fx.h is the outline; the channels, the beam's arc, the flash, the number and the motes' timing are h9_medpack_calc.h.
// Here: the event's sounds, the beam (R_BeamPoints, one short-lived beam a frame so it follows both ends), the motes (temporary
// sprites, additive, green), the lights, and the flash, number and bar drawn over the view.

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "event_api.h"
#include "event_args.h"
#include "r_efx.h"
#include "com_model.h"
#include "studio.h"
#include "parsemsg.h"
#include "h9_medpack_fx.h"
#include "h9_medpack_calc.h"
#include "h9_cmdui_engine.h"
#include "h9_marker_v2.h"    // Strategy: the bar and the number in its look
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_strategy_hud.h" // H9Strategy_OnMap
#include "../dlls/ts_weapon_info.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

bool EV_IsLocal(int idx);                    // ev_common.cpp
bool H9_MedpackTip(int idx, float* pos);     // ev_ts.cpp: the medpack's nozzle (the view model's in first person, the gun anchor's else)

namespace
{
using namespace H9Medpack;

Channels s_channels;
float s_flashAt = -100.0f;  // when the user, a patient, was last healed
float s_numberAt = -100.0f; // when the user last saw a heal's number, and what it was
int s_numberHp = 0;
float s_lastFrame = 0.0f;
float s_moteCarry = 0.0f;
int s_glow = 0;  // sprites/glow01.spr, loaded on first use
int s_beam = 0;  // sprites/laserbeam.spr
Status s_status; // the user's own medpack: charges, the most, the cooldown (H9StMed)

const char* const kSndChannel = "h9/medpack/channel.wav";
const float kGreen[3] = {0.3f, 1.0f, 0.55f};

float Now()
{
	return (float)gEngfuncs.GetClientTime();
}

int Sprite(int& index, const char* path)
{
	if (index == 0)
	{
		int i = 0;
		if (gEngfuncs.CL_LoadModel(path, &i) != nullptr)
			index = i;
	}
	return index;
}

int LocalIndex()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return me != nullptr ? me->index : 0;
}

// A player's chest, where a beam lands: his origin, a little up.
bool Chest(int idx, float out[3])
{
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(idx);
	if (e == nullptr || e->model == nullptr)
		return false;
	out[0] = e->origin[0];
	out[1] = e->origin[1];
	out[2] = e->origin[2] + kChestUp;
	return true;
}

// Where a medic's beam leaves: the medpack's nozzle when it is near him (it is in his hands), else his chest.
bool Source(int medic, float out[3])
{
	float chest[3];
	if (!Chest(medic, chest))
		return false;
	float tip[3];
	if (H9_MedpackTip(medic, tip))
	{
		const float dx = tip[0] - chest[0], dy = tip[1] - chest[1], dz = tip[2] - chest[2];
		if (dx * dx + dy * dy + dz * dz < 64.0f * 64.0f)
		{
			out[0] = tip[0];
			out[1] = tip[1];
			out[2] = tip[2];
			return true;
		}
	}
	out[0] = chest[0];
	out[1] = chest[1];
	out[2] = chest[2] + 8.0f;
	return true;
}

void Mote(const float at[3], const float vel[3], float scale, float life)
{
	const int spr = Sprite(s_glow, "sprites/glow01.spr");
	if (spr == 0)
		return;
	float pos[3] = {at[0], at[1], at[2]};
	TEMPENTITY* t = gEngfuncs.pEfxAPI->R_TempSprite(pos, vel, scale, spr, kRenderTransAdd, kRenderFxNone, 0.8f, life, FTENT_FADEOUT);
	if (t != nullptr)
	{
		t->entity.curstate.rendercolor.r = 80;
		t->entity.curstate.rendercolor.g = 255;
		t->entity.curstate.rendercolor.b = 140;
		t->entity.curstate.renderamt = 200;
	}
}

void Light(const float at[3], float radius, float life)
{
	dlight_t* dl = gEngfuncs.pEfxAPI->CL_AllocDlight(0);
	if (dl == nullptr)
		return;
	dl->origin[0] = at[0];
	dl->origin[1] = at[1];
	dl->origin[2] = at[2];
	dl->radius = radius;
	dl->color.r = 60;
	dl->color.g = 255;
	dl->color.b = 120;
	dl->die = Now() + life;
}

// The burst at a patient as a heal lands: motes rising round him and a light.
void Burst(int patient)
{
	float c[3];
	if (!Chest(patient, c))
		return;
	for (int i = 0; i < 14; i++)
	{
		const float a = (float)i / 14.0f * 6.2831853f;
		const float at[3] = {c[0] + cosf(a) * 14.0f, c[1] + sinf(a) * 14.0f, c[2] - 14.0f + gEngfuncs.pfnRandomFloat(0.0f, 18.0f)};
		const float vel[3] = {cosf(a) * 10.0f, sinf(a) * 10.0f, gEngfuncs.pfnRandomFloat(30.0f, 60.0f)};
		Mote(at, vel, gEngfuncs.pfnRandomFloat(0.08f, 0.14f), gEngfuncs.pfnRandomFloat(0.5f, 0.9f));
	}
	Light(c, 90.0f, 0.5f);
}
} // namespace

static int MsgStatus(const char* pszName, int iSize, void* pbuf)
{
	ReadStatus((const unsigned char*)pbuf, iSize, Now(), s_status);
	return 1;
}

void H9Medpack_Init()
{
	gEngfuncs.pfnHookUserMsg("H9StMed", MsgStatus);
}

void H9Medpack_ViewBody(cl_entity_t* ent, model_t* model, void* studioHeader)
{
	if (ent == nullptr || model == nullptr || studioHeader == nullptr)
		return;
	const size_t n = strlen(model->name);
	const char* tail = "v_medpack.mdl";
	const size_t t = strlen(tail);
	if (n < t || strcmp(model->name + n - t, tail) != 0)
		return;
	const studiohdr_t* hdr = (const studiohdr_t*)studioHeader;
	const mstudiobodyparts_t* parts = (const mstudiobodyparts_t*)((const byte*)hdr + hdr->bodypartindex);
	for (int i = 0; i < hdr->numbodyparts; i++)
		if (strcmp(parts[i].name, "medpack_status") == 0)
		{
			ent->curstate.body = BodyWith(ent->curstate.body, parts[i].base, parts[i].nummodels, StatusModel(s_status, Now()));
			return;
		}
}

void H9Medpack_VidInit()
{
	s_glow = s_beam = 0;
	if (H9VidInit_Resize())
		return;
	s_channels.Clear();
	s_status = Status(); // a new map: nothing heard yet
	s_flashAt = s_numberAt = -100.0f;
	s_numberHp = 0;
	s_glow = s_beam = 0; // the models are the next map's
	s_lastFrame = 0.0f;
	s_moteCarry = 0.0f;
}

void H9Medpack_Event(event_args_t* args)
{
	const int medic = args->entindex;
	const int patient = args->iparam1;
	const float now = Now();
	const int me = LocalIndex();
	switch (args->iparam2)
	{
	case TS_STWORK_HEAL_START:
		s_channels.Start(medic, patient, now, args->fparam1);
		gEngfuncs.pEventAPI->EV_PlaySound(medic, args->origin, CHAN_WEAPON, kSndChannel, 0.7f, ATTN_NORM, 0, PITCH_NORM);
		gEngfuncs.pEventAPI->EV_PlaySound(medic, args->origin, CHAN_ITEM, "h9/medpack/open.wav", 0.55f, ATTN_STATIC, 0, PITCH_NORM);
		break;
	case TS_STWORK_HEAL_DONE:
	{
		s_channels.End(medic);
		gEngfuncs.pEventAPI->EV_StopSound(medic, CHAN_WEAPON, kSndChannel);
		gEngfuncs.pEventAPI->EV_PlaySound(patient > 0 ? patient : medic, args->origin, CHAN_ITEM, "h9/medpack/done.wav", 0.8f, ATTN_NORM,
			0, PITCH_NORM);
		Burst(patient > 0 ? patient : medic);
		const int hp = (int)lroundf(args->fparam1);
		if (me != 0 && patient == me)
			s_flashAt = now;
		if (me != 0 && (patient == me || medic == me) && hp > 0)
		{
			s_numberAt = now;
			s_numberHp = hp;
		}
		break;
	}
	case TS_STWORK_HEAL_STOP:
		s_channels.End(medic);
		gEngfuncs.pEventAPI->EV_StopSound(medic, CHAN_WEAPON, kSndChannel);
		break;
	case TS_STWORK_HEAL_DENIED:
		if (EV_IsLocal(medic))
			gEngfuncs.pEventAPI->EV_PlaySound(medic, args->origin, CHAN_ITEM, "h9/medpack/denied.wav", 0.7f, ATTN_STATIC, 0, PITCH_NORM);
		break;
	default:
		break;
	}
}

void H9Medpack_CreateEntities()
{
	const float now = Now();
	float dt = now - s_lastFrame;
	if (dt < 0.0f || dt > 1.0f)
		dt = 0.0f;
	s_lastFrame = now;
	if (s_channels.Expire(now) == 0)
	{
		s_moteCarry = 0.0f;
		return;
	}
	const int due = MotesDue(dt, s_moteCarry);
	for (const Channel& c : s_channels.list)
	{
		if (!c.on)
			continue;
		float a[3], b[3];
		if (!Source(c.medic, a) || !Chest(c.patient, b))
			continue;
		if (c.medic == c.patient)
		{
			// a self-heal: motes circling him as they rise, no beam
			for (int i = 0; i < due; i++)
			{
				const float ang = gEngfuncs.pfnRandomFloat(0.0f, 6.2831853f);
				const float at[3] = {b[0] + cosf(ang) * 16.0f, b[1] + sinf(ang) * 16.0f, b[2] - 20.0f + gEngfuncs.pfnRandomFloat(0.0f, 30.0f)};
				const float vel[3] = {-sinf(ang) * 20.0f, cosf(ang) * 20.0f, 25.0f};
				Mote(at, vel, 0.07f, 0.5f);
			}
			continue;
		}
		// the beam: a short-lived straight beam a frame, with a faint wobble, from the nozzle to the chest
		const int beam = Sprite(s_beam, "sprites/laserbeam.spr");
		if (beam != 0)
			gEngfuncs.pEfxAPI->R_BeamPoints(a, b, beam, 0.05f, 1.6f, 0.08f, 0.45f, 20.0f, 0, 10.0f, kGreen[0], kGreen[1], kGreen[2]);
		// the motes along its arc, drifting to the patient
		for (int i = 0; i < due; i++)
		{
			const float t = gEngfuncs.pfnRandomFloat(0.0f, 1.0f);
			float at[3];
			BeamPoint(a, b, t, at);
			at[0] += gEngfuncs.pfnRandomFloat(-2.0f, 2.0f);
			at[1] += gEngfuncs.pfnRandomFloat(-2.0f, 2.0f);
			at[2] += gEngfuncs.pfnRandomFloat(-2.0f, 2.0f);
			const float vel[3] = {(b[0] - a[0]) * 0.8f, (b[1] - a[1]) * 0.8f, (b[2] - a[2]) * 0.8f + 6.0f};
			Mote(at, vel, 0.05f, 0.3f);
		}
		// a soft pulse of light on the patient
		Light(b, 48.0f + 10.0f * sinf(now * 12.0f), 0.06f);
	}
}

void H9Medpack_DrawScreen()
{
	const float now = Now();
	const int me = LocalIndex();

	// the green flash of a patient just healed
	const int a = FlashAlpha(now - s_flashAt);
	if (a > 0)
	{
		if (gEngfuncs.pfnFillRGBABlend != nullptr)
			gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 40, 255, 110, a);
		else
			FillRGBA(0, 0, ScreenWidth, ScreenHeight, 40, 255, 110, a / 2);
	}

	const int cx = ScreenWidth / 2, cy = ScreenHeight / 2;
	// the progress bar while the user heals or is healed
	const Channel* c = me != 0 ? s_channels.Of(me) : nullptr;
	if (c != nullptr && now <= c->end + kChannelGrace)
	{
		const char* label = c->medic == c->patient ? "HEALING SELF" : (c->medic == me ? "HEALING" : "BEING HEALED");
		if ((H9CmdUi_On() && H9Strategy_OnMap()) || H9MatchUi_On()) // Strategy's look (h9_marker_v2.h)
			h9st::v2::Progress(H9CmdUi_Frame(), "medic", label, Progress(*c, now), cmdui::GOOD);
		else
		{
		const int w = 140, h = 6, x = cx - w / 2, y = cy + 54;
		const int fill = (int)(w * Progress(*c, now));
		if (gEngfuncs.pfnFillRGBABlend != nullptr)
			gEngfuncs.pfnFillRGBABlend(x - 2, y - 2, w + 4, h + 4, 0, 0, 0, 120);
		FillRGBA(x, y, fill, h, 60, 255, 130, 200);
		const int lw = (int)strlen(label) * 8;
		gHUD.DrawHudString(cx - lw / 2, y - (gHUD.m_iFontHeight > 0 ? gHUD.m_iFontHeight : 14) - 4, cx + lw, label, 120, 255, 160);
		}
	}

	// the number of a heal just given or taken
	float rise = 0.0f, bright = 0.0f;
	char text[16];
	if (Number(now - s_numberAt, rise, bright) && NumberText(s_numberHp, text, sizeof(text)))
	{
		const int tw = (int)strlen(text) * 9;
		if ((H9CmdUi_On() && H9Strategy_OnMap()) || H9MatchUi_On())
		{
			H9CmdUi_Frame().Text((float)cx, cy + 24 - rise, text, cmdui::F_MONO, 26, cmdui::GOOD, (int)(255 * bright), cmdui::AL_CENTRE, 0, true);
			return;
		}
		const int r = (int)(90 * bright), g = (int)(255 * bright), b = (int)(140 * bright);
		gHUD.DrawHudString(cx - tw / 2, cy + 24 - (int)rise, cx + tw, text, r, g, b);
	}
}
// ---- end H9 Strategy: the medpack's heal effects, the engine's part ---------------------------------------------------------------
