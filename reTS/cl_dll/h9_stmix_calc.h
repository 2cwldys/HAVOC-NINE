// H9 Strategy: the mix (docs/STRATEGY.txt 10.2h), its rules without the engine. Tested by tests/stmix_test.cpp; tools/strategy/mix_scenes.py reads
// the numbers below ("const float NAME = x;" and the table, one class a line) and works out what it does to a fight.
//
// The engine adds all its sounds up and cuts off what is over full scale. Each gun's shot is as loud as a sound file can be, so two near guns
// were already cut off, eight were a roar, and the radio and a step were 13 and 23 dB under them. Here every sound gets a gain by what it is:
// its own trim, less of it while the loud ones together are over a budget, and less of it while the radio speaks.
#pragma once

#include <math.h>
#include <string.h>

namespace h9mix
{
enum Class { OTHER = 0, OWN_GUN, GUN, BLAST, FAR_FIRE, ENGINE, IMPACT, STEP, OWN_STEP, RADIO, NOTICE, AMBIENCE, FRAG, CLASSES };

struct Row
{
	float trim;  // times its volume, always
	float loud;  // how loud it counts for the budget at full volume (rms of its loudest tenth of a second)
	float fades; // seconds in which that goes down to a third; 0: it goes on
	float share; // how much of the budget's cut it takes: 1 all, 0 none (a power)
	float duck;  // times its volume while the radio speaks
};
inline const Row& Of(Class c)
{
	static const Row k[CLASSES] = {
		{1.0f, 0.15f, 0.3f, 0.6f, 0.5f},   // OTHER
		{0.85f, 0.5f, 0.12f, 0.36f, 0.35f}, // OWN_GUN
		{0.75f, 0.5f, 0.12f, 1.0f, 0.25f}, // GUN
		{1.0f, 0.4f, 0.6f, 0.8f, 0.35f},   // BLAST
		{0.8f, 0.3f, 0.5f, 1.0f, 0.4f},    // FAR_FIRE
		{0.8f, 0.25f, 0.0f, 1.0f, 0.4f},   // ENGINE
		{0.8f, 0.2f, 0.08f, 0.8f, 0.4f},   // IMPACT
		{1.8f, 0.1f, 0.08f, 0.0f, 0.8f},   // STEP
		{0.7f, 0.1f, 0.08f, 0.5f, 0.6f},   // OWN_STEP
		{1.25f, 0.0f, 0.0f, 0.0f, 1.0f},   // RADIO
		{1.0f, 0.0f, 0.0f, 0.0f, 0.7f},    // NOTICE
		{1.0f, 0.05f, 0.0f, 0.6f, 0.5f},   // AMBIENCE
		{3.0f, 0.1f, 0.1f, 0.0f, 0.9f},    // FRAG
	};
	return k[c >= 0 && c < CLASSES ? c : OTHER];
}
const float BUDGET = 0.2f;        // the rms the loud sounds may have together before they are turned down
const float RISE = 0.02f;         // seconds the budget's cut takes to come
const float FALL = 0.35f;         // and to go
const float DUCK_IN = 0.06f;      // seconds the radio takes to have the room
const float DUCK_OUT = 0.4f;      // and to give it back

// What a sound is, by its file (sound/ left out), its channel and whether it is the listener's own.
inline Class Sort(const char* file, int channel, bool mine)
{
	if (!file)
		return OTHER;
	auto starts = [file](const char* s) { return !strncmp(file, s, strlen(s)); };
	auto has = [file](const char* s) { return strstr(file, s) != nullptr; };
	if (starts("h9/strategy/radio/"))
		return RADIO;
	if (starts("h9/strategy/note_") || starts("h9/strategy/hit_") || starts("h9/strategy/zone_") || starts("h9/strategy/ticket_") || starts("h9/strategy/st_"))
		return NOTICE;
	if (starts("h9/weather/"))
		return AMBIENCE;
	if (starts("h9/far/"))
		return FAR_FIRE;
	if (starts("h9/imp/") || starts("weapons/ric") || starts("h9/crack/"))
		return IMPACT;
	if (starts("h9/frag/bounce") || starts("weapons/grenbounce"))
		return FRAG; // one landing near is a warning, and TS plays it at a quarter
	if (starts("player/pl_"))
		return mine ? OWN_STEP : STEP;
	if (starts("explo/") || starts("weapons/explode") || has("_impact.wav") || has("explode.wav") || has("collapse"))
		return BLAST;
	if (starts("turret/turret-") || starts("turret/tu_fire")) // the sentries' guns
		return GUN;
	if (starts("h9/vehicles/"))
	{
		if (has("_fire.wav") || has("mg_vehicle"))
			return GUN;
		return has("_idle") || has("_rev") || has("rotor") || has("turbine") || has("tracks") || has("gravel") || has("traverse") || has("rough") ? ENGINE : OTHER;
	}
	// a hand gun, a sentry or a tower: the weapon channel's shots; a reload's parts are on it too, and quiet
	if (channel == 1 && (has("fire") || has("shot") || has("shoot") || starts("weapons/")) && !has("reload") && !has("empty") && !has("clip"))
		return mine ? OWN_GUN : GUN;
	return OTHER;
}

inline float Toward(float now, float to, float dt, float rise, float fall)
{
	const float t = to > now ? rise : fall;
	return to + (now - to) * expf(-(dt < 0 ? 0 : dt) / t);
}

struct Mix
{
	float power = 0;  // of the loud sounds, this frame, so far
	float speaks = 0; // the radio's volume, this frame, so far
	float level = 0;  // of the loud ones, followed
	float duck = 0;   // 0 the radio is silent, 1 it has the room

	void Clear() { power = speaks = level = duck = 0; }
	// Every sound that plays tells what it is, how loud it is after its distance (0 to 1, trim not in it) and how long it has sounded.
	void Hear(Class c, float volume, float age)
	{
		const Row& r = Of(c);
		if (c == RADIO)
			speaks = volume > speaks ? volume : speaks;
		float v = volume * r.trim;
		v = (v > 1 ? 1 : v) * r.loud;
		power += v * v * (r.fades > 0 ? expf(-2 * (age < 0 ? 0 : age) / r.fades) : 1);
	}
	// Once a frame, after all were heard.
	void Frame(float dt)
	{
		level = Toward(level, sqrtf(power), dt, RISE, FALL);
		duck = Toward(duck, speaks > 0.02f ? 1.0f : 0.0f, dt, DUCK_IN, DUCK_OUT);
		power = speaks = 0;
	}
	float Gain(Class c) const
	{
		const Row& r = Of(c);
		const float cut = level > BUDGET ? powf(BUDGET / level, r.share) : 1;
		return r.trim * cut * (1 + (r.duck - 1) * duck);
	}
};
}
