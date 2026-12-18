// ---- H9 Strategy: the medpack's heal effects, the rules (no engine calls; tests/medpack_test.cpp) ----------------------------------
// The medpack (weapon 49, dlls/ts_weapon_info.h TSW_MEDPACK) heals nobody on the client: the plugin st_medic owns every rule and
// tells the clients what happened through events/h9_stwork.sc (TS_STWORK_HEAL_START, _DONE, _STOP, _DENIED). h9_medpack_fx.cpp draws
// it; this file is the arithmetic it draws by:
//   - the channels: one per medic, from a START to its end (START's seconds), a STOP or a DONE; a channel left past its end by a lost
//     event dies on its own a moment later;
//   - the beam's points: from the medpack to the patient's chest, a gentle arc that rises in its middle, the motes riding it;
//   - the patient's green flash: up in 0.08 s, gone by 0.7 s;
//   - the number ("+25"): it rises 48 pixels over 1.6 s and fades in its last 40 %;
//   - the progress bar under the crosshair for the medic and the patient while a channel runs.
#pragma once

#include <cmath>
#include <cstdio>

namespace H9Medpack
{
constexpr int kMaxChannels = 32;     // at once: far more than a side's Medics (st_class_limits caps them at 4)
constexpr float kChannelGrace = 0.5f; // seconds a channel outlives its end before it is dropped (a DONE that never came)
constexpr float kFlashRise = 0.08f;
constexpr float kFlashLife = 0.7f;
constexpr int kFlashAlpha = 70;      // the green flash's strongest alpha (of 255)
constexpr float kNumberLife = 1.6f;
constexpr float kNumberRise = 48.0f; // pixels
constexpr float kArc = 6.0f;         // units the beam rises in its middle
constexpr float kChestUp = 12.0f;    // units above a patient's origin the beam lands
constexpr float kMoteRate = 40.0f;   // motes a second along a beam

struct Channel
{
	int medic = 0;
	int patient = 0;
	float start = 0.0f;
	float end = 0.0f;
	bool on = false;
};

struct Channels
{
	Channel list[kMaxChannels];

	// A START from medic: his channel (the old one, if any, is replaced). False when full and he has none.
	bool Start(int medic, int patient, float now, float seconds)
	{
		if (medic <= 0 || patient <= 0)
			return false;
		Channel* slot = nullptr;
		for (Channel& c : list)
			if (c.on && c.medic == medic)
				slot = &c;
		if (slot == nullptr)
			for (Channel& c : list)
				if (!c.on)
				{
					slot = &c;
					break;
				}
		if (slot == nullptr)
			return false;
		slot->medic = medic;
		slot->patient = patient;
		slot->start = now;
		slot->end = now + (seconds > 0.0f ? seconds : 0.0f);
		slot->on = true;
		return true;
	}
	// A STOP or a DONE: the medic's channel ends now. True when he had one.
	bool End(int medic)
	{
		bool had = false;
		for (Channel& c : list)
			if (c.on && c.medic == medic)
			{
				c.on = false;
				had = true;
			}
		return had;
	}
	// Channels past their end and its grace are dropped (the DONE was lost); the number still running.
	int Expire(float now)
	{
		int n = 0;
		for (Channel& c : list)
		{
			if (c.on && now > c.end + kChannelGrace)
				c.on = false;
			n += c.on ? 1 : 0;
		}
		return n;
	}
	// The channel a player is in now, as the medic or as the patient (the first found), or null.
	const Channel* Of(int player) const
	{
		for (const Channel& c : list)
			if (c.on && (c.medic == player || c.patient == player))
				return &c;
		return nullptr;
	}
	void Clear()
	{
		for (Channel& c : list)
			c.on = false;
	}
};

// How far a channel has run, 0 to 1.
inline float Progress(const Channel& c, float now)
{
	const float span = c.end - c.start;
	if (span <= 0.0f)
		return 1.0f;
	const float t = (now - c.start) / span;
	return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
}

// A point of the beam at t (0 the medpack, 1 the patient's chest): the straight line, lifted by a sine arc.
inline void BeamPoint(const float a[3], const float b[3], float t, float out[3])
{
	for (int k = 0; k < 3; k++)
		out[k] = a[k] + (b[k] - a[k]) * t;
	out[2] += kArc * std::sin(3.14159265f * t);
}

// The patient's green flash at `since` seconds after the heal landed: its alpha, 0 when it is over.
inline int FlashAlpha(float since)
{
	if (since < 0.0f || since >= kFlashLife)
		return 0;
	const float k = since < kFlashRise ? since / kFlashRise : 1.0f - (since - kFlashRise) / (kFlashLife - kFlashRise);
	const int a = (int)std::lround(kFlashAlpha * k);
	return a < 0 ? 0 : a;
}

// The number at `since` seconds: how far it has risen (pixels) and how bright it is (0..1). False when it is over.
inline bool Number(float since, float& rise, float& bright)
{
	if (since < 0.0f || since >= kNumberLife)
		return false;
	const float t = since / kNumberLife;
	rise = kNumberRise * (1.0f - (1.0f - t) * (1.0f - t)); // eases out
	bright = t < 0.6f ? 1.0f : 1.0f - (t - 0.6f) / 0.4f;
	return true;
}

// Motes due between two frames at kMoteRate a second, carrying the fraction left over in `carry`.
inline int MotesDue(float dt, float& carry)
{
	if (dt <= 0.0f)
		return 0;
	if (dt > 0.25f)
		dt = 0.25f; // a stalled frame does not burst
	carry += dt * kMoteRate;
	const int n = (int)carry;
	carry -= (float)n;
	return n;
}

// The back panel's live status screen (the v_ model's bodypart "medpack_status", export-weapons/medpack/build/models.mjs): ten
// submodels, bars (0 to 4) + 5 while cooling down. st_medic tells the holder in the message H9StMed: byte charges, byte the most he
// carries, byte the cooldown left in tenths of a second. Bars are the charges in quarters of the most, rounded up (one charge left
// is never an empty screen); with nothing heard yet the screen is full and ready.
constexpr int kStatusModels = 10;
struct Status
{
	bool known = false;
	int charges = 0;
	int most = 0;
	float readyAt = 0.0f;
};
inline int Bars(int charges, int most)
{
	if (most <= 0 || charges <= 0)
		return 0;
	if (charges >= most)
		return 4;
	const int b = (charges * 4 + most - 1) / most;
	return b < 0 ? 0 : (b > 4 ? 4 : b);
}
inline int StatusModel(const Status& s, float now)
{
	if (!s.known)
		return 4;
	return Bars(s.charges, s.most) + (now < s.readyAt ? 5 : 0);
}
// H9StMed read from its bytes; false (and nothing changed) when it is not three bytes long.
inline bool ReadStatus(const unsigned char* buf, int size, float now, Status& s)
{
	if (buf == nullptr || size != 3)
		return false;
	s.known = true;
	s.charges = buf[0];
	s.most = buf[1];
	s.readyAt = now + buf[2] / 10.0f;
	return true;
}
// The body number that shows submodel `sub` of a bodypart of `count` submodels at `base`, the others as in `body`.
inline int BodyWith(int body, int base, int count, int sub)
{
	if (base <= 0 || count <= 0)
		return body;
	if (sub < 0)
		sub = 0;
	if (sub >= count)
		sub = count - 1;
	const int span = base * count;
	return (body / span) * span + sub * base + (body % base);
}

// The number's text: "+25 HP". The health a heal gave is whole; 0 or less writes nothing.
inline bool NumberText(int hp, char* out, int len)
{
	if (hp <= 0 || out == nullptr || len < 8)
		return false;
	std::snprintf(out, (size_t)len, "+%d HP", hp);
	return true;
}
} // namespace H9Medpack
// ---- end H9 Strategy: the medpack's heal effects, the rules ----------------------------------------------------------------------
