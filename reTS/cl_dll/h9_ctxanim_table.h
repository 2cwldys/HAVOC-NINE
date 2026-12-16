// H9: what each contextual animation looks and sounds like: one row a kind, in the order of common/h9_ctxanim_kinds.h.
// h9_ctxanim_pose.h says what the numbers do; docs/CONTEXT_ANIMATIONS.txt how to add a row and look at it without the game.
#pragma once

#include "h9_ctxanim_kinds.h"
#include "h9_ctxanim_pose.h"

namespace h9ca
{
struct Kind
{
	const char* name;
	float up, down;       // seconds the hand takes to come up and to go down
	ViewPose view;
	PlayerPose player;
	int glow[3];          // the light on the wrist, 0 0 0 for none; the player's theme colour moves it (h9_theme.h)
	float viewGlow;       // its size in first person and on a player, units
	float playerGlow;
	bool beam;            // a faint light from the wrist to the window
	const char* soundUp;  // as the hand comes up and as it goes down; NULL for none
	const char* soundDown;
	float ownVolume;      // to the player himself
	float volume;         // to the others, from where he stands, silent 1000 / attenuation units away
	float attenuation;
};

static const Kind kKinds[H9CA_COUNT] = {
	{},
	{
		"wrist", 0.34f, 0.28f,
		{
			{12.5f, 3.6f, -7.0f}, {0.50f, -0.74f, 0.40f}, {-0.80f, -0.10f, 0.60f}, 0.0f, {72, 98, 62},
			{{0.75f, -0.45f, -0.45f}, {0.45f, 0.35f, -0.85f}, {0.10f, 0.90f, -0.45f}},
			{4, 11, -26}, {11, 5.5f, -17},
			{-1.0f, -1.2f, -2.6f}, 9, -9,
		},
		{
			{0.50f, -0.34f, -0.05f}, {0.10f, 0.80f, -0.60f}, 14, {62, 78, 50}, 245,
			{{0.75f, -0.45f, -0.45f}, {0.45f, 0.35f, -0.85f}, {0.10f, 0.90f, -0.45f}},
			16, 6,
		},
		{150, 70, 225}, 3.0f, 5.5f, true,
		"h9/ctx/wrist_up.wav", "h9/ctx/wrist_down.wav", 0.4f, 0.25f, 2.5f,
	},
	{
		// the key J's grenade: the left hand comes up at the left with the grenade in the fist, the palm to the front as it leaves, and
		// goes down; the weapon stays raised, only swaying a little. The player's own view only (h9_quickthrow.cpp), so the player pose
		// is the wrist's and never shown; no light, no sound (the pin is the server's)
		"throw", 0.16f, 0.24f,
		{
			{15.0f, 7.5f, -4.5f}, {0.55f, -0.20f, 0.80f}, {-0.85f, 0.25f, 0.30f}, 10.0f, {72, 98, 62},
			{{0.75f, -0.45f, -0.45f}, {0.45f, 0.35f, -0.85f}, {0.10f, 0.90f, -0.45f}},
			{4, 11, -26}, {8, 12, -24},
			{-0.3f, -0.4f, -0.9f}, 3, -3,
		},
		{
			{0.50f, -0.34f, -0.05f}, {0.10f, 0.80f, -0.60f}, 14, {62, 78, 50}, 245,
			{{0.75f, -0.45f, -0.45f}, {0.45f, 0.35f, -0.85f}, {0.10f, 0.90f, -0.45f}},
			16, 6,
		},
		{0, 0, 0}, 0.0f, 0.0f, false,
		nullptr, nullptr, 0.0f, 0.0f, 1.0f,
	},
	{
		// a shove (h9_shovemod): both hands driven out at the chest, the palms to the front, and back, once (the event starts it, it
		// goes back by itself when it is out). In first person the left palm drives straight out from low in the middle of the picture
		// (from rise to wrist), the forearm from the bottom left; the weapon is punched by h9_shovepose_calc.h (ViewPunch), not here. The player pose is the left arm's; the right does its mirror with an empty hand, and pushes what it holds
		// forward; the body drives into it (h9_shovepose_calc.h: the wind-up in the first part of "up", the hips, the lean, the
		// shoulders). No light, no sound (the plugin's shove.wav)
		"shove", 0.18f, 0.22f,
		{
			{27.0f, 2.0f, -6.5f}, {0.88f, -0.30f, 0.36f}, {-0.90f, 0.10f, 0.40f}, -60.0f, {8, 10, 6},
			{{0.55f, -0.80f, -0.20f}, {0.75f, -0.65f, -0.10f}, {0.85f, -0.50f, 0.0f}},
			{4, 11, -26}, {9, 2, -11},
			{0.0f, 0.0f, 0.0f}, 0, 0,
		},
		{
			{0.94f, -0.12f, -0.24f}, {0.0f, 0.50f, -1.0f}, -70, {8, 10, 6}, 0,
			{{0.55f, -0.80f, -0.20f}, {0.75f, -0.65f, -0.10f}, {0.85f, -0.50f, 0.0f}},
			0, 0,
		},
		{0, 0, 0}, 0.0f, 0.0f, false,
		nullptr, nullptr, 0.0f, 0.0f, 1.0f,
	},
	{
		// a press (h9_shovemod: a lift button or a door used): a lighter shove, one hand out a little and back, once. In first person the
		// left hand pokes forward, lower and half as far as the shove's, the weapon nearly still; on the player model the right palm when that hand is empty, else the left (h9_shovepose_calc.h)
		"press", 0.09f, 0.14f,
		{
			{18.0f, 3.0f, -9.0f}, {0.92f, -0.25f, 0.30f}, {-0.90f, 0.10f, 0.40f}, -40.0f, {10, 14, 10},
			{{0.55f, -0.80f, -0.20f}, {0.75f, -0.65f, -0.10f}, {0.85f, -0.50f, 0.0f}},
			{4, 11, -26}, {10, 3, -13},
			{0.6f, 0.0f, 0.2f}, 0, 0,
		},
		{
			{0.76f, -0.05f, -0.08f}, {0.0f, 0.50f, -1.0f}, -45, {10, 14, 10}, 0,
			{{0.55f, -0.80f, -0.20f}, {0.75f, -0.65f, -0.10f}, {0.85f, -0.50f, 0.0f}},
			0, 0,
		},
		{0, 0, 0}, 0.0f, 0.0f, false,
		nullptr, nullptr, 0.0f, 0.0f, 1.0f,
	},
};
} // namespace h9ca
