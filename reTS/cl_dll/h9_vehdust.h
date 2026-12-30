// ---- H9 Strategy: the dust behind a driving vehicle ----------------------------------------------------------------------------------------
// Behind both rear wheels, or both tracks, of every vehicle in view: snow white, sand and dirt in the ground texture's own colour, a low spray
// off wet ground, nothing off concrete or metal unless snow or sand lies on it. cl_h9_veh_dust 0 none, 1 less, 2 all; cl_h9_veh_fx 0 turns it
// off with the rest. The arithmetic is h9_vehdust_calc.h. docs\STRATEGY.txt 8.12.
#pragma once

void H9VehDust_Init(); // cl_h9_veh_dust
// The smoke a gun drives out of its muzzle: `count` puffs along dir and, with a muzzle brake, to both sides, growing to `size` (a scale).
void H9VehDust_Muzzle(const float* at, const float* dir, int count, float size, bool brake);
// One puff of smoke in the air, left where it is and taken by the wind: its full size (a scale), opacity 0..1, seconds, rise, colour.
void H9VehDust_Smoke(const float* at, float scale, float alpha, float life, float rise, const unsigned char rgb[3]);

// How bright the ground straight under this point is, 0 to 255: its texture's mean colour in the light that stands there. False: not known. Only between
// EV_PushPMStates and EV_PopPMStates.
bool H9VehDust_GroundLum(const float* point, float& lum);

struct H9VehWheel
{
	float next = 0;  // when it lifts the next puff
	int ground = -1; // what it runs on, asked again every quarter second
	float ask = 0;
	unsigned char tint[3] = {0, 0, 0};
};

// A frame of one rear wheel at a point of the world. back: the way it leaves things behind (level, of length 1); speed: units a second; turn:
// degrees a second on its place; mass: tons; own: the vehicle he sits in.
void H9VehDust_Wheel(H9VehWheel& w, const float* point, const float* back, float speed, float turn, bool tracked, float mass, bool own);
