// ---- H9 Strategy: the commander's top-down view -----------------------------------------------------------------------------------------
// The commander's RTS view (docs\STRATEGY.txt 3.1, 15.7): at or in his command truck, the use key on it or st_command_view puts him in a
// camera high over the map (cl_h9_st_cam_pitch: straight down at 90, angled below), panned with the movement keys or the screen's edges and
// zoomed with the wheel, held over the map, the haze thinned (H9Strategy_SetTopDown). The cursor is free (TeamFortressViewport::
// UpdateCursorState); his body stays at the truck, and neither walks nor shoots. The HUD of the view (h9_commander_draw.h): credits,
// income, refineries, buildings and frames, research, the zones, a minimap, buttons for build, research, raze and the four marks, and the
// info box. A building chosen from the build menu stands as a ghost where the cursor is (st_build's own ghost and verdict: the server
// checks everything); a click places it. The marks are put down where he clicks and show for his whole side.
//
// The server says when the view is up (st_command.amxx's H9StCmd VIEW); the client never puts itself in it. Off a Strategy map nothing
// here does anything. h9_commander_calc.h is the arithmetic and the feed, h9_commander_draw.h the drawing (tests\commander_test.cpp).
#pragma once

struct ref_params_s;
struct cl_entity_s;

// From CHud::Init (after H9Strategy_Init): hooks H9StCmd, registers the cvars cl_h9_st_cam_*, adds the HUD element.
void H9Commander_Init();

// The view is up: the cursor is free, the movement and the buttons are not sent, TS's gun and health parts of the HUD are hidden.
bool H9Commander_IsUp();

// The truck he commands from (its closed command seat, STRATEGY.txt 15.7) was hit: the view's red edge, as for his own body.
void H9Commander_Hurt();

// From V_CalcRefdef after the normal refdef: while the view is up, the camera's eye and angles in place of the player's, and no gun model.
void H9Commander_ApplyCamera(struct ref_params_s* pparams);

// The camera's eye while the view is up (for the world markers' sizes); false otherwise.
bool H9Commander_Eye(float* eye);

// From IN_MouseEvent while the cursor is up and no VGUI window has the mouse: the buttons (1 left, 2 right).
void H9Commander_HandleMouse(int buttons);

// From TeamFortressViewport::KeyInput: the view's keys (the movement keys pan, the wheel zooms, B R X Q F V C Delete Space Escape, the use
// key leaves). True when it took the key.
bool H9Commander_KeyInput(bool down, int keynum, const char* binding);

// The camera's middle moves to a point of the map (the Strategy window's mark menu: CAMERA HERE), while the view is up.
void H9Commander_CameraTo(float x, float y);
