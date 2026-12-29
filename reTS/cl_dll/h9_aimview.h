// ---- H9 Strategy: aiming with the army guns, the client's side (docs\STRATEGY.txt 10.2f; common/h9_aim.h has the rules) --------------------
// Whether he aims is the prediction's (hl/hl_weapons.cpp TS_LocalAim). Here is what he sees of it: the view closing in, the gun coming to the
// middle, the mouse, the crosshair; and the toggle, which holds attack2 for him.
#pragma once

struct usercmd_s;

void H9Aim_Init();                       // cl_h9_st_aim_toggle, cl_h9_st_aim_sens, cl_h9_st_gunsway
void H9Aim_Command(usercmd_s* cmd);      // the toggle, on the command going out
void H9Aim_Frame(double time);           // once a frame, before the view
float H9Aim_Fov(float fov);              // the field of view he has now, from the one he would have
float H9Aim_MouseScale();                // what the mouse is slowed by, 1 from the hip
void H9Aim_Gun(float* origin, const float* forward, const float* right, const float* up); // moves the view model
float H9Aim_Bob();                       // the share of the walking bob he is shown (1 from the hip)
void H9Aim_Motion(float* origin, float* angles, const float* forward, const float* right, const float* up, const float* view, const float* velocity, bool ground, float dt); // the gun trails a turn, leans, dips (h9_gunmotion.h)
float H9Aim_Calm();                      // the share of a shot's movement of the hands he is not shown (0 from the hip)
float H9Aim_Cross(int weapon);           // what the stance adds to the cone (a tangent, may be under 0), for the crosshair
