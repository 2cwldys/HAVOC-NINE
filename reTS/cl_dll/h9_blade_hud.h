// H9: the katana's directional fight in a player's own game (h9_blade_hud.cpp): the direction he asks for, what the prediction of his
// weapon reads, and the two markers. The rule is common/h9_blade.h.
#pragma once

#include "h9_blade.h"

class CBasePlayer;
struct usercmd_s;

void H9Blade_HudInit(); // CHud::Init: cl_h9_blade_dir, cl_h9_blade_marker, cl_h9_blade_enemymarker
void H9Blade_HudVidInit();

// CL_CreateMove: how far the mouse turned the view (degrees, to the left and up), then the command's impact_index
void H9Blade_Mouse(float toLeft, float up);
int H9Blade_CreateMove(float frametime, const usercmd_s* cmd);

// HUD_WeaponsPostThink, before the weapon's frame: this command's direction, the stunt bits and its length in his slowed time; and after
// it the state he is in now
void H9Blade_Command(int wish, int stunt, float dt);
void H9Blade_Predicted(const h9blade::State& s);

// for CTSGun::BladeFrame (dlls/ts_gun.cpp), as the server's own (dlls/h9_blade_srv.h)
bool H9Blade_Numbers(CBasePlayer* pPlayer, h9blade::Numbers& n);
int H9Blade_Wish(CBasePlayer* pPlayer);
int H9Blade_Stunt();
float H9Blade_Dt();

// ev_ts.cpp: what an H9BLADE_EV_* event told of a player; and whether the katana on the screen is one the fight can pose, so that its
// model's own slashes are not played
void H9Blade_Told(int player, int kind, int dir, bool drawn);
void H9Blade_Swept();             // his cut is TS's sweep behind him: the view model plays TS's own swing
void H9Blade_Watched(struct cl_entity_s* gun); // through another's eyes: his blade's view model rests in its idle
bool H9Blade_ViewPosed();
// StudioModelRenderer, once the view model's bones are made: the blade and both arms to where the fight has them
void H9Blade_View(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float (*model)[4]);

// StudioModelRenderer, once a player's bones are made: his arms holding the katana raised or on guard, for as long as he does
void H9Blade_Player(int player, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw);

bool H9Blade_Duel();              // the server plays the Duel mode (src/ts_duel.sma)
bool H9Blade_Dueling();           // he fights a duel now (src/ts_duel.sma)
bool H9Blade_Rests();             // his stamina does not refill now (ts_ammo.cpp)
float H9Blade_Refill();            // times 15 a second that it does: less when he runs (the server's h9_blade_walk)
