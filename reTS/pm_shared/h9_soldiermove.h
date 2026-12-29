// H9 Strategy: the infantry's movement (common/h9_soldier.h has the rules; docs/STRATEGY.txt 10.6), in pm_shared: on the server and in the
// player's own prediction alike. Nothing of it runs without the physinfo key "smv", which only a Strategy map's server sets (dlls/h9_soldier.cpp).
#pragma once
#include "../common/h9_soldier.h"

void H9Soldier_Command();   // PM_PlayerMove's start: the numbers of this command
bool H9Soldier_On();        // TS's stunts are off for him
bool H9Soldier_OnFoot();    // and he runs, sprints and lies down as a soldier
void H9Soldier_Speed();     // PM_CheckParamters: the sprint, and how fast he is
void H9Soldier_Stance(bool elsewhere); // before TSHandle: lying down and getting up; elsewhere: a ladder or a parachute has him
bool H9Soldier_GettingUp(); // PM_Duck leaves him alone meanwhile

// client.dll: his own, as the movement last ran it: the numbers, the breath he has spent (0 to 1), the clock, his stunt bits
extern h9move::Tune g_h9Move;
extern float g_h9MoveSpent, g_h9MoveClock;
extern int g_h9MoveBits;
extern bool g_h9MoveDucked;
