// h9_soldier_view.h -- H9 Strategy: the infantry's movement as its player sees it (h9_soldier_view.cpp; docs\STRATEGY.txt 10.6).
#pragma once

// hl_weapons.cpp: the state the command being predicted leaves him in
void H9Soldier_Predict(int stunt, float clock, bool ducked, const float* velocity);
bool H9Soldier_SprintKey();                     // +speed is the sprint here and not TS's walk
bool H9Soldier_Lowered();                       // the gun is down: he sprints, or is on the way down or up
float H9Soldier_CrossSteady(float speed);       // what his stance does to an army gun's cone, for the crosshair
void H9Soldier_Gun(float* origin, float* angles, const float* forward, const float* right, const float* up, float dt); // the gun in his view, lowered
void H9Soldier_DrawScreen();                    // his breath, while it is not full
