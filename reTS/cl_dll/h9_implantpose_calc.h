// H9: the implant gestures' rules alone, with no engine (tested by tests/implantpose_test.cpp): when the client learns that an
// implant was used, which gesture that implant's body slot makes, and how long a gesture is wanted up. h9_implantpose.cpp asks
// the engine for the rest; h9_implantpose_table.h says what each gesture looks like.
//
// A USE is read from the server's MSImp messages (ms/implanthud_calc.h), as nothing else tells the client: between one SHOW and
// the next, a meter of the same slot whose effect starts (or starts again), or whose cooldown restarts, was just used. A slot
// first seen (the map's first SHOW, an implant just installed) is no use; nor a change while the meter is blocked or the load is
// in overload (the overload locks every active and may restart their cooldowns). MSImp FX on (the Sandevistan) and MSImpGhost
// on (anyone's Sandevistan, with his entindex) are uses too. The same gesture again within DEBOUNCE seconds is the same use told
// twice (FX and SHOW of one press), and changes nothing.
#pragma once

#include "ms/implanthud_calc.h"

namespace h9ip
{
const float DEBOUNCE = 0.5f;  // seconds a gesture started is not started again by the same use told twice
const float JUMP = 0.5f;      // seconds a cooldown or an effect must grow by, past where the last SHOW said it would be, to be a use
const int SLOTS = msimp::SLOTS;

enum
{
	GESTURE_NONE = 0,
	GESTURE_TEMPLE,
	GESTURE_PALM,
	GESTURE_FIST,
	GESTURE_CHEST,
	GESTURE_COUNT
};

// The gesture of an implant in a body slot: os, optics, arms, legs, nervous, circulatory, skeleton (implants.md section 8)
inline int GestureOfSlot(int slot)
{
	static const int kBySlot[SLOTS] = {
		GESTURE_TEMPLE, // os: Sandevistan, Berserk, a hacking deck (Chrono Core)
		GESTURE_TEMPLE, // optics: Scanner Eye, thermal sight
		GESTURE_FIST,   // arms
		GESTURE_PALM,   // legs
		GESTURE_PALM,   // nervous system
		GESTURE_CHEST,  // circulatory: blood pump, second heart
		GESTURE_CHEST,  // skeleton and skin
	};
	return slot >= 0 && slot < SLOTS ? kBySlot[slot] : GESTURE_NONE;
}

// The gesture of an effect told by FX or MSImpGhost (h9_implantfx_calc.h's FX_*): 1 the Sandevistan, an os implant. Any other
// (Kerenzikov's, a nervous system's, triggered by a dive and not by the hand) makes none.
inline int GestureOfEffect(int effect)
{
	return effect == 1 ? GestureOfSlot(0) : GESTURE_NONE;
}

// The slot of the implant used between two SHOWs (before as it was decoded, after just decoded at now), or -1 for none.
// The first one used, in the meters' order, when two were.
inline int UsedSlot(const msimp::State& before, const msimp::State& after, float now)
{
	if (!before.shown || !after.shown || (after.loadFlags & msimp::LOAD_OVERLOAD) != 0)
		return -1;
	float elapsed = now - before.at;
	if (elapsed < 0.0f)
		elapsed = 0.0f;
	for (int i = 0; i < after.n && i < msimp::METERS; i++)
	{
		const msimp::Meter& m = after.m[i];
		if ((m.flags & msimp::FLAG_BLOCKED) != 0)
			continue;
		const msimp::Meter* was = nullptr;
		for (int k = 0; k < before.n && k < msimp::METERS; k++)
			if (before.m[k].slot == m.slot)
				was = &before.m[k];
		if (was == nullptr)
			continue; // first seen: installed, or the first SHOW of this map
		float wasActive = (was->flags & msimp::FLAG_ACTIVE) != 0 ? was->active - elapsed : 0.0f;
		float wasLeft = was->left - elapsed;
		wasActive = wasActive < 0.0f ? 0.0f : wasActive;
		wasLeft = wasLeft < 0.0f ? 0.0f : wasLeft;
		const bool effect = (m.flags & msimp::FLAG_ACTIVE) != 0 && m.active > wasActive + JUMP;
		const bool cooldown = m.total > 0.0f && m.left > wasLeft + JUMP;
		if (effect || cooldown)
			return m.slot;
	}
	return -1;
}

// One player's gesture: which and when it began
struct Run
{
	int gesture; // GESTURE_*, NONE for none
	float start;
	void Clear()
	{
		gesture = GESTURE_NONE;
		start = -1000.0f;
	}
	// A use at now. False when it is the same use told again (the same gesture begun under DEBOUNCE seconds ago).
	bool Start(int g, float now)
	{
		if (g <= GESTURE_NONE || g >= GESTURE_COUNT)
			return false;
		if (g == gesture && now >= start && now - start < DEBOUNCE)
			return false;
		gesture = g;
		start = now;
		return true;
	}
	// The gesture wanted up at now, wanted seconds after it began (the row's want), NONE once over or with the clock gone back (a
	// new map)
	int Wanted(float now, float wanted) const
	{
		if (gesture == GESTURE_NONE || now < start || now - start >= wanted)
			return GESTURE_NONE;
		return gesture;
	}
};

// cl_h9_implantpose_test's argument: a slot number 0 to 6, or a gesture's name; GESTURE_NONE for neither
inline int GestureOfArg(const char* a)
{
	if (a == nullptr || a[0] == '\0')
		return GESTURE_TEMPLE;
	static const char* const kNames[GESTURE_COUNT] = {"", "temple", "palm", "fist", "chest"};
	for (int g = 1; g < GESTURE_COUNT; g++)
		if (0 == strcmp(a, kNames[g]))
			return g;
	if (a[0] >= '0' && a[0] <= '6' && a[1] == '\0')
		return GestureOfSlot(a[0] - '0');
	return GESTURE_NONE;
}
} // namespace h9ip
