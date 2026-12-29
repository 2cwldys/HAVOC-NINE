// ---- H9 Strategy: the mix, the engine's part ---------------------------------------------------------------------------------------------------
// h9_stmix.h is the outline, h9_stmix_calc.h the rules. Xash3D asks a client that has HUD_GetSoundInterface how loud each playing sound is, left
// and right, every frame and as it starts. While this is on (an h9_st_ map, cl_h9_st_mix) the answer is the engine's own reckoning times the mix's
// gain. Else the engine is given no function and does it itself, so every other mode sounds as it did. Without that interface (GoldSrc) nothing
// here runs.

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "cl_entity.h"
#include "Exports.h"

#include "h9_stmix.h"
#include "h9_stmix_calc.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap

#include <stdint.h>

// What of Xash3D's common/sound_api.h (public domain, by its own header) is used here, version 1; the parts not used are only their places.
struct sfx_s
{
	char name[64];
};
struct H9VoxWord
{
	sfx_s* sfx;
	uint16_t volume, pitch;
	uint8_t rest[4];
};
struct H9Channel
{
	char name[16];
	sfx_s* sfx;
	float origin[3];
	float distMult;
	int entchannel;
	unsigned int flags;
	short entnum, masterVol, leftVol, rightVol, pitch;
	unsigned char word;
	float inaudible;
	double sample, forcedEnd;
	void* data;
	H9VoxWord* words;
	uintptr_t engineReserved[8];
	uintptr_t gameReserved[8]; // ours; 0 as a sound starts
};
struct sound_api_s
{
	int (*GetEntitySpatialization)(H9Channel* ch); // finds where its owner is; 0: nowhere
	// the rest is not used
};
struct sound_interface_s
{
	int version;
	int (*Init)(void* globals);
	void (*Shutdown)();
	void (*UpdateSound)();
	void (*PaintChannels)(int endtime);
	void (*UpdateChannel)(int index, const H9Channel* ch, int handle);
	void (*UpdateRawChannel)(int index, void* ch);
	void (*Spatialize)(H9Channel* ch);
	void (*FreeSound)(sfx_s* sfx, int handle);
};

namespace
{
const int VERSION = 1;
const unsigned int CHAN_IS_STATIC = 1 << 1, CHAN_WORDS_DONE = 1 << 4;
const int NEVER_UNDER = 8; // the engine ends a sound quieter than this: one turned down for a moment stays

sound_api_s* s_api;
sound_interface_s* s_hooks;
cvar_t* s_cv;
h9mix::Mix s_mix;
Vector s_ear, s_right;
int s_who;       // whose view it is: his sounds have no place
float s_time;    // of the sound's clock: the game's, never back
float s_told;

int Bound(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }

void Spatialize(H9Channel* ch)
{
	const bool mine = ch->entnum == s_who;
	float left = ch->masterVol, right = left;
	if (!mine)
	{
		if ((ch->flags & CHAN_IS_STATIC) == 0 && s_api->GetEntitySpatialization(ch) == 0)
		{
			ch->leftVol = ch->rightVol = 0;
			return;
		}
		Vector to = Vector(ch->origin[0], ch->origin[1], ch->origin[2]) - s_ear;
		const float dist = to.Length();
		const float side = dist > 0 && ch->distMult > 0 ? DotProduct(s_right, to) / dist : 0;
		const float near1 = 1 - dist * ch->distMult;
		right *= near1 * (1 + side), left *= near1 * (1 - side);
	}
	// the engine's own bound first: a sound at his side is 1 + side times its volume there, and the gain is of what would have been heard
	left = left < 0 ? 0 : left > 255 ? 255 : left, right = right < 0 ? 0 : right > 255 ? 255 : right;

	const h9mix::Class c = h9mix::Sort(ch->sfx ? ch->sfx->name : nullptr, ch->entchannel, mine);
	float born;
	if (ch->gameReserved[0] == 0) // it starts now: it is heard from the next frame on, and begins with this one's gains
	{
		born = s_time;
		memcpy(&ch->gameReserved[1], &born, sizeof(born));
		ch->gameReserved[0] = 1;
	}
	else
	{
		memcpy(&born, &ch->gameReserved[1], sizeof(born));
		const float loud = left > right ? left : right;
		s_mix.Hear(c, loud > 255 ? 1 : loud / 255, s_time - born);
	}
	const float gain = s_mix.Gain(c);
	ch->leftVol = left >= NEVER_UNDER && left * gain < NEVER_UNDER ? NEVER_UNDER : Bound(floorf(left * gain + 0.5f));
	ch->rightVol = right >= NEVER_UNDER && right * gain < NEVER_UNDER ? NEVER_UNDER : Bound(floorf(right * gain + 0.5f));

	if (ch->words && (ch->flags & CHAN_WORDS_DONE) == 0 && ch->words[ch->word].volume != 100) // a sentence's word has a volume of its own
	{
		ch->leftVol = ch->leftVol * ch->words[ch->word].volume * 0.01f;
		ch->rightVol = ch->rightVol * ch->words[ch->word].volume * 0.01f;
	}
}

void Update() // before the sounds of a frame are asked for: what was heard in the last one
{
	static float s_last = 0;
	const float now = gEngfuncs.GetAbsoluteTime();
	const float dt = now > s_last && now < s_last + 0.5f ? now - s_last : 0.014f;
	s_last = now;
	s_time += dt;
	if (s_time > 3600.0f) // the clock keeps its hundredths; a sound older than its fade only sounds new to the budget for a moment
		s_time = 0;
	s_mix.Frame(dt);
	if (s_cv->value >= 2 && (now > s_told + 0.5f || now < s_told))
	{
		s_told = now;
		gEngfuncs.Con_Printf("[mix] loud %.2f of %.2f, guns x%.2f, own x%.2f, the radio %.2f\n", s_mix.level, h9mix::BUDGET, s_mix.Gain(h9mix::GUN),
			s_mix.Gain(h9mix::OWN_GUN), s_mix.duck);
	}
}
} // namespace

extern "C" int DLLEXPORT HUD_GetSoundInterface(int version, struct sound_api_s* api, struct sound_interface_s* callback)
{
	if (version != VERSION || !api || !callback)
		return 0;
	s_api = api;
	s_hooks = callback; // the engine's own copy, which it asks at every call: H9Mix_Frame fills it in and empties it
	memset(callback, 0, sizeof(*callback));
	callback->version = VERSION;
	return 1;
}

void H9Mix_Init()
{
	s_cv = CVAR_CREATE("cl_h9_st_mix", "1", FCVAR_ARCHIVE); // Strategy: the mix: loud sounds share a budget and make room for the radio; 0 the engine's, 2 tells its state
}

void H9Mix_View(const float* origin, const float* angles, int entity)
{
	Vector ahead, up;
	s_ear = Vector(origin[0], origin[1], origin[2]);
	AngleVectors(angles, ahead, s_right, up);
	s_who = entity;
}

void H9Mix_Frame()
{
	if (!s_hooks || !s_cv)
		return;
	const bool on = s_cv->value > 0 && H9Strategy_OnMap() && s_who > 0;
	if (on == (s_hooks->Spatialize != nullptr))
		return;
	s_mix.Clear();
	s_hooks->UpdateSound = on ? Update : nullptr;
	s_hooks->Spatialize = on ? Spatialize : nullptr;
}
// ---- end H9 Strategy: the mix -------------------------------------------------------------------------------------------------------------------
