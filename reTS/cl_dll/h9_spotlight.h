/***
*  h9_spotlight.h — which flashlight cone a player gives the new renderer, alone (no engine, no game).
*
*  With h9_newrenderer 1 and h9_nr_flashlights on, ref_gl.dll draws flashlights as real cones with shadows
*  (engine-h9-flashlight.patch). client.dll hands it one spot a player each frame (ts_attachments.cpp):
*    - the gun's flashlight (ActItems attach bit 4) from the muzzle, the view model's attachment 0 in first
*      person, the world gun's attachment 0 for others, along the way the player looks;
*    - else the hand light (EF_DIMLIGHT, impulse 100 without a gun flashlight) from the eye, a little ahead;
*    - never both: the gun's wins.
*  A player with neither gives none. tests/spotlight_test.cpp checks these rules.
***/
#pragma once

#include <math.h>

namespace h9spot
{
enum Kind
{
	kNone = 0,
	kGun = 1,  // the gun's flashlight attachment
	kHand = 2, // a hand light, the engine's EF_DIMLIGHT
};

constexpr int kFlashBit = 4; // ActItems: the active gun's flashlight is on (ts_attachments.cpp TS_ATT_FLASH)
constexpr int kDimLight = 8; // EF_DIMLIGHT (common/const.h)

constexpr float kGunCone = 22.0f;    // the cone's half angle, degrees
constexpr float kGunRange = 1024.0f; // how far it reaches
constexpr float kHandCone = 30.0f;   // a hand light is wider and shorter
constexpr float kHandRange = 768.0f;
constexpr float kGunAhead = 16.0f;   // without a muzzle: this far ahead of the eye
constexpr float kHandAhead = 8.0f;

struct Spot
{
	int key;   // one a player: its entity index
	int owner; // the player holding it: its model casts no shadow in its own beam
	float origin[3];
	float dir[3]; // unit
	float cone;
	float range;
	float colour[3];
};

inline int KindOf(int attach, int effects)
{
	if ((attach & kFlashBit) != 0)
		return kGun;
	if ((effects & kDimLight) != 0)
		return kHand;
	return kNone;
}

// A player's spot: false for none. muzzle may be null (no gun model in view), eye is where the player sees
// from, fwd the way the player looks (any length but 0).
inline bool Make(int owner, int attach, int effects, const float* muzzle, const float eye[3], const float fwd[3], Spot& out)
{
	const int kind = KindOf(attach, effects);
	if (kind == kNone)
		return false;
	const float len = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
	if (!(len > 1.0e-4f))
		return false;

	out.key = owner;
	out.owner = owner;
	for (int j = 0; j < 3; j++)
		out.dir[j] = fwd[j] / len;

	const bool fromMuzzle = kind == kGun && muzzle != nullptr;
	const float* from = fromMuzzle ? muzzle : eye;
	const float ahead = fromMuzzle ? 0.0f : (kind == kGun ? kGunAhead : kHandAhead);
	for (int j = 0; j < 3; j++)
		out.origin[j] = from[j] + out.dir[j] * ahead;

	if (kind == kGun)
	{
		out.cone = kGunCone;
		out.range = kGunRange;
		out.colour[0] = 1.0f; // a warm white
		out.colour[1] = 0.93f;
		out.colour[2] = 0.8f;
	}
	else
	{
		out.cone = kHandCone;
		out.range = kHandRange;
		out.colour[0] = 0.95f;
		out.colour[1] = 0.85f;
		out.colour[2] = 0.68f;
	}
	return true;
}
} // namespace h9spot
