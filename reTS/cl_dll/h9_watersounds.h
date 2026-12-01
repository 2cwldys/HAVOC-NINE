// H9: sounds of rounds and blasts meeting water, and of incoming fire (h9_watersounds.cpp)
#pragma once

void H9Snd_Init();

// a round's path from src to where it hit (EV_TSBulletHit): a splash where it enters water
void H9Snd_BulletHit(int idx, const float* src, const float* hit);

// a shot's path from the gun along dir to hit (TS_FireCore, once a trace): the near-miss whizz in the air,
// the whizz under water, the crack of incoming fire. True when it played the near-miss in place of TS's own whizz.
bool H9Snd_ShotPath(int idx, const float* src, const float* hit, const float* dir);

// a grenade's blast (TSP_Explosion): in or near water, a big splash and a muffled boom at the surface
void H9Snd_Explosion(const float* origin);

// once a frame (HUD_Frame): bubbles behind grenades sinking in water (cl_h9_watertrails)
void H9Snd_Frame();
