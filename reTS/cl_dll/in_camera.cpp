//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

#include "hud.h"
#include "demo.h"
#include "demo_api.h"
#include "cl_util.h"
#include "camera.h"
#include "kbutton.h"
#include "cvardef.h"
#include "usercmd.h"
#include "const.h"
#include "camera.h"
#include "in_defs.h"
#include "Exports.h"
#include "h9_rallycar.h" // H9RallyCam_ChaseActive
#include "h9_vehicle_view.h" // H9Veh_TowerView


float CL_KeyState(kbutton_t* key);

extern cl_enginefunc_t gEngfuncs;

//-------------------------------------------------- Constants

#define CAM_DIST_DELTA 1.0
#define CAM_ANGLE_DELTA 2.5
#define CAM_ANGLE_SPEED 2.5
#define CAM_MIN_DIST 30.0
#define CAM_ANGLE_MOVE .5
#define MAX_ANGLE_DIFF 10.0
#define PITCH_MAX 90.0
#define PITCH_MIN 0
#define YAW_MAX 135.0
#define YAW_MIN -135.0

enum ECAM_Command
{
	CAM_COMMAND_NONE = 0,
	CAM_COMMAND_TOTHIRDPERSON = 1,
	CAM_COMMAND_TOFIRSTPERSON = 2
};

//-------------------------------------------------- Global Variables

cvar_t* cam_command;
cvar_t* cam_snapto;
cvar_t* cam_idealyaw;
cvar_t* cam_idealpitch;
cvar_t* cam_idealdist;
cvar_t* cam_contain;

cvar_t* c_maxpitch;
cvar_t* c_minpitch;
cvar_t* c_maxyaw;
cvar_t* c_minyaw;
cvar_t* c_maxdistance;
cvar_t* c_mindistance;

// TS over-the-shoulder 3rd-person camera (RE: client.dll V_CalcNormalRefdef @0x67890).
// TS ignores cam_idealdist and positions the camera by a cl_camtype (0-3) preset of
// back/right/up offsets; view.cpp reads these. Defaults from CAM_Init in the original.
cvar_t* cl_camtype; // preset selector 0..3 (default "0" = back-48/right+16/up+12)
cvar_t* cam_back;   // camtype-3 back  distance (default "90")
cvar_t* cam_right;  // camtype-3 side  offset   (default "0")
cvar_t* cam_up;     // camtype-3 up    offset   (default "12")

// pitch, yaw, dist
Vector cam_ofs;


// In third person
bool cam_thirdperson;
bool cam_mousemove; //true if we are moving the cam with the mouse, False if not
bool iMouseInUse = false;
bool cam_distancemove;
extern int mouse_x, mouse_y;		  //used to determine what the current x and y values are
int cam_old_mouse_x, cam_old_mouse_y; //holds the last ticks mouse movement
Point cam_mouse;
//-------------------------------------------------- Local Variables

static kbutton_t cam_pitchup, cam_pitchdown, cam_yawleft, cam_yawright;
static kbutton_t cam_in, cam_out, cam_move;

//-------------------------------------------------- Prototypes

void CAM_ToThirdPerson();
void CAM_ToFirstPerson();
void CAM_StartDistance();
void CAM_EndDistance();

void CAM_GetCursorPos(Point* p)
{
	gEngfuncs.GetMousePosition(&p->x, &p->y);
	//	SDL_GetMouseState( &p->x, &p->y );
}

void CAM_SetCursorPos(const int x, const int y)
{
}

//-------------------------------------------------- Local Functions

float MoveToward(float cur, float goal, float maxspeed)
{
	if (cur != goal)
	{
		if (fabs(cur - goal) > 180.0)
		{
			if (cur < goal)
				cur += 360.0;
			else
				cur -= 360.0;
		}

		if (cur < goal)
		{
			if (cur < goal - 1.0)
				cur += (goal - cur) / 4.0;
			else
				cur = goal;
		}
		else
		{
			if (cur > goal + 1.0)
				cur -= (cur - goal) / 4.0;
			else
				cur = goal;
		}
	}


	// bring cur back into range
	if (cur < 0)
		cur += 360.0;
	else if (cur >= 360)
		cur -= 360;

	return cur;
}


//-------------------------------------------------- Gobal Functions

typedef struct
{
	Vector boxmins, boxmaxs; // enclose the test object along entire move
	float *mins, *maxs;		 // size of the moving object
	Vector mins2, maxs2;	 // size when clipping against mosnters
	float *start, *end;
	trace_t trace;
	int type;
	edict_t* passedict;
	qboolean monsterclip;
} moveclip_t;

extern trace_t SV_ClipMoveToEntity(edict_t* ent, Vector start, Vector mins, Vector maxs, Vector end);

void DLLEXPORT CAM_Think()
{
	//	RecClCamThink();

	Vector origin;
	Vector ext, pnt, camForward, camRight, camUp;
	moveclip_t clip;
	float dist;
	Vector camAngles;
	float flSensitivity;
#ifdef LATER
	int i;
#endif
	Vector viewangles;

	switch ((int)cam_command->value)
	{
	case CAM_COMMAND_TOTHIRDPERSON:
		CAM_ToThirdPerson();
		break;

	case CAM_COMMAND_TOFIRSTPERSON:
		CAM_ToFirstPerson();
		break;

	case CAM_COMMAND_NONE:
	default:
		break;
	}

	if (!cam_thirdperson)
		return;

#ifdef LATER
	if (cam_contain->value)
	{
		gEngfuncs.GetClientOrigin(origin);
		ext[0] = ext[1] = ext[2] = 0.0;
	}
#endif

	camAngles[PITCH] = cam_idealpitch->value;
	camAngles[YAW] = cam_idealyaw->value;
	dist = cam_idealdist->value;
	//
	//movement of the camera with the mouse
	//
	if (cam_mousemove)
	{
		//get windows cursor position
		CAM_GetCursorPos(&cam_mouse);
		//check for X delta values and adjust accordingly
		//eventually adjust YAW based on amount of movement
		//don't do any movement of the cam using YAW/PITCH if we are zooming in/out the camera
		if (!cam_distancemove)
		{

			//keep the camera within certain limits around the player (ie avoid certain bad viewing angles)
			if (cam_mouse.x > gEngfuncs.GetWindowCenterX())
			{
				//if ((camAngles[YAW]>=225.0)||(camAngles[YAW]<135.0))
				if (camAngles[YAW] < c_maxyaw->value)
				{
					camAngles[YAW] += (CAM_ANGLE_MOVE) * ((cam_mouse.x - gEngfuncs.GetWindowCenterX()) / 2);
				}
				if (camAngles[YAW] > c_maxyaw->value)
				{

					camAngles[YAW] = c_maxyaw->value;
				}
			}
			else if (cam_mouse.x < gEngfuncs.GetWindowCenterX())
			{
				//if ((camAngles[YAW]<=135.0)||(camAngles[YAW]>225.0))
				if (camAngles[YAW] > c_minyaw->value)
				{
					camAngles[YAW] -= (CAM_ANGLE_MOVE) * ((gEngfuncs.GetWindowCenterX() - cam_mouse.x) / 2);
				}
				if (camAngles[YAW] < c_minyaw->value)
				{
					camAngles[YAW] = c_minyaw->value;
				}
			}

			//check for y delta values and adjust accordingly
			//eventually adjust PITCH based on amount of movement
			//also make sure camera is within bounds
			if (cam_mouse.y > gEngfuncs.GetWindowCenterY())
			{
				if (camAngles[PITCH] < c_maxpitch->value)
				{
					camAngles[PITCH] += (CAM_ANGLE_MOVE) * ((cam_mouse.y - gEngfuncs.GetWindowCenterY()) / 2);
				}
				if (camAngles[PITCH] > c_maxpitch->value)
				{
					camAngles[PITCH] = c_maxpitch->value;
				}
			}
			else if (cam_mouse.y < gEngfuncs.GetWindowCenterY())
			{
				if (camAngles[PITCH] > c_minpitch->value)
				{
					camAngles[PITCH] -= (CAM_ANGLE_MOVE) * ((gEngfuncs.GetWindowCenterY() - cam_mouse.y) / 2);
				}
				if (camAngles[PITCH] < c_minpitch->value)
				{
					camAngles[PITCH] = c_minpitch->value;
				}
			}

			//set old mouse coordinates to current mouse coordinates
			//since we are done with the mouse

			if ((flSensitivity = gHUD.GetSensitivity()) != 0)
			{
				cam_old_mouse_x = cam_mouse.x * flSensitivity;
				cam_old_mouse_y = cam_mouse.y * flSensitivity;
			}
			else
			{
				cam_old_mouse_x = cam_mouse.x;
				cam_old_mouse_y = cam_mouse.y;
			}
			CAM_SetCursorPos(gEngfuncs.GetWindowCenterX(), gEngfuncs.GetWindowCenterY());
		}
	}

	//Nathan code here
	if (0 != CL_KeyState(&cam_pitchup))
		camAngles[PITCH] += CAM_ANGLE_DELTA;
	else if (0 != CL_KeyState(&cam_pitchdown))
		camAngles[PITCH] -= CAM_ANGLE_DELTA;

	if (0 != CL_KeyState(&cam_yawleft))
		camAngles[YAW] -= CAM_ANGLE_DELTA;
	else if (0 != CL_KeyState(&cam_yawright))
		camAngles[YAW] += CAM_ANGLE_DELTA;

	if (0 != CL_KeyState(&cam_in))
	{
		dist -= CAM_DIST_DELTA;
		if (dist < CAM_MIN_DIST)
		{
			// If we go back into first person, reset the angle
			camAngles[PITCH] = 0;
			camAngles[YAW] = 0;
			dist = CAM_MIN_DIST;
		}
	}
	else if (0 != CL_KeyState(&cam_out))
		dist += CAM_DIST_DELTA;

	if (cam_distancemove)
	{
		if (cam_mouse.y > gEngfuncs.GetWindowCenterY())
		{
			if (dist < c_maxdistance->value)
			{
				dist += CAM_DIST_DELTA * ((cam_mouse.y - gEngfuncs.GetWindowCenterY()) / 2);
			}
			if (dist > c_maxdistance->value)
			{
				dist = c_maxdistance->value;
			}
		}
		else if (cam_mouse.y < gEngfuncs.GetWindowCenterY())
		{
			if (dist > c_mindistance->value)
			{
				dist -= (CAM_DIST_DELTA) * ((gEngfuncs.GetWindowCenterY() - cam_mouse.y) / 2);
			}
			if (dist < c_mindistance->value)
			{
				dist = c_mindistance->value;
			}
		}
		//set old mouse coordinates to current mouse coordinates
		//since we are done with the mouse
		cam_old_mouse_x = cam_mouse.x * gHUD.GetSensitivity();
		cam_old_mouse_y = cam_mouse.y * gHUD.GetSensitivity();
		CAM_SetCursorPos(gEngfuncs.GetWindowCenterX(), gEngfuncs.GetWindowCenterY());
	}
#ifdef LATER
	if (cam_contain->value)
	{
		// check new ideal
		VectorCopy(origin, pnt);
		AngleVectors(camAngles, camForward, camRight, camUp);
		for (i = 0; i < 3; i++)
			pnt[i] += -dist * camForward[i];

		// check line from r_refdef.vieworg to pnt
		memset(&clip, 0, sizeof(moveclip_t));
		clip.trace = SV_ClipMoveToEntity(sv.edicts, r_refdef.vieworg, ext, ext, pnt);
		if (clip.trace.fraction == 1.0)
		{
			// update ideal
			cam_idealpitch->value = camAngles[PITCH];
			cam_idealyaw->value = camAngles[YAW];
			cam_idealdist->value = dist;
		}
	}
	else
#endif
	{
		// update ideal
		cam_idealpitch->value = camAngles[PITCH];
		cam_idealyaw->value = camAngles[YAW];
		cam_idealdist->value = dist;
	}

	// Move towards ideal
	VectorCopy(cam_ofs, camAngles);

	gEngfuncs.GetViewAngles((float*)viewangles);

	if (0 != cam_snapto->value)
	{
		camAngles[YAW] = cam_idealyaw->value + viewangles[YAW];
		camAngles[PITCH] = cam_idealpitch->value + viewangles[PITCH];
		camAngles[2] = cam_idealdist->value;
	}
	else
	{
		if (camAngles[YAW] - viewangles[YAW] != cam_idealyaw->value)
			camAngles[YAW] = MoveToward(camAngles[YAW], cam_idealyaw->value + viewangles[YAW], CAM_ANGLE_SPEED);

		if (camAngles[PITCH] - viewangles[PITCH] != cam_idealpitch->value)
			camAngles[PITCH] = MoveToward(camAngles[PITCH], cam_idealpitch->value + viewangles[PITCH], CAM_ANGLE_SPEED);

		if (fabs(camAngles[2] - cam_idealdist->value) < 2.0)
			camAngles[2] = cam_idealdist->value;
		else
			camAngles[2] += (cam_idealdist->value - camAngles[2]) / 4.0;
	}
#ifdef LATER
	if (cam_contain->value)
	{
		// Test new position
		dist = camAngles[ROLL];
		camAngles[ROLL] = 0;

		VectorCopy(origin, pnt);
		AngleVectors(camAngles, camForward, camRight, camUp);
		for (i = 0; i < 3; i++)
			pnt[i] += -dist * camForward[i];

		// check line from r_refdef.vieworg to pnt
		memset(&clip, 0, sizeof(moveclip_t));
		ext[0] = ext[1] = ext[2] = 0.0;
		clip.trace = SV_ClipMoveToEntity(sv.edicts, r_refdef.vieworg, ext, ext, pnt);
		if (clip.trace.fraction != 1.0)
			return;
	}
#endif
	cam_ofs[0] = camAngles[0];
	cam_ofs[1] = camAngles[1];
	cam_ofs[2] = dist;
}

extern void KeyDown(kbutton_t* b); // HACK
extern void KeyUp(kbutton_t* b);   // HACK

void CAM_PitchUpDown() { KeyDown(&cam_pitchup); }
void CAM_PitchUpUp() { KeyUp(&cam_pitchup); }
void CAM_PitchDownDown() { KeyDown(&cam_pitchdown); }
void CAM_PitchDownUp() { KeyUp(&cam_pitchdown); }
void CAM_YawLeftDown() { KeyDown(&cam_yawleft); }
void CAM_YawLeftUp() { KeyUp(&cam_yawleft); }
void CAM_YawRightDown() { KeyDown(&cam_yawright); }
void CAM_YawRightUp() { KeyUp(&cam_yawright); }
void CAM_InDown() { KeyDown(&cam_in); }
void CAM_InUp() { KeyUp(&cam_in); }
void CAM_OutDown() { KeyDown(&cam_out); }
void CAM_OutUp() { KeyUp(&cam_out); }

// The thirdperson command, client.dll 0x1004fe00, a toggle. Outside demo playback it does nothing
// while spectating in first person; during playback it does nothing while the camera already matches
// the state the demo recorded (Demo_ReadBuffer type 2). Turning third person on starts cam_ofs at the
// view's pitch and yaw, 30 out. cam_command goes to 0, and while a demo records the new state is
// written into it (type 2).
void CAM_ToThirdPerson()
{
	if (0 == gEngfuncs.pDemoAPI->IsPlayingback())
	{
		if (gHUD.m_Spectate.IsActive() && !cam_thirdperson)
			return;
	}
	else if ((cam_thirdperson ? 1 : 0) == g_iTSDemoThirdPerson)
		return;

	Vector viewangles;
	gEngfuncs.GetViewAngles((float*)viewangles);
	cam_thirdperson = !cam_thirdperson;
	if (cam_thirdperson)
	{
		cam_ofs[YAW] = viewangles[YAW];
		cam_ofs[PITCH] = viewangles[PITCH];
		cam_ofs[2] = CAM_MIN_DIST;
	}
	gEngfuncs.Cvar_SetValue("cam_command", 0);
	if (0 != gEngfuncs.pDemoAPI->IsRecording())
	{
		int state = cam_thirdperson ? 1 : 0;
		Demo_WriteBuffer(TYPE_THIRDPERSON, sizeof(state), (unsigned char*)&state);
	}
}

// The firstperson command, client.dll 0x10025320.
void CAM_ToFirstPerson()
{
	cam_thirdperson = false;

	gEngfuncs.Cvar_SetValue("cam_command", 0);
}

void CAM_ToggleSnapto()
{
	cam_snapto->value = 0 != cam_snapto->value ? 0 : 1;
}

void CAM_Init()
{
	gEngfuncs.pfnAddCommand("+campitchup", CAM_PitchUpDown);
	gEngfuncs.pfnAddCommand("-campitchup", CAM_PitchUpUp);
	gEngfuncs.pfnAddCommand("+campitchdown", CAM_PitchDownDown);
	gEngfuncs.pfnAddCommand("-campitchdown", CAM_PitchDownUp);
	gEngfuncs.pfnAddCommand("+camyawleft", CAM_YawLeftDown);
	gEngfuncs.pfnAddCommand("-camyawleft", CAM_YawLeftUp);
	gEngfuncs.pfnAddCommand("+camyawright", CAM_YawRightDown);
	gEngfuncs.pfnAddCommand("-camyawright", CAM_YawRightUp);
	gEngfuncs.pfnAddCommand("+camin", CAM_InDown);
	gEngfuncs.pfnAddCommand("-camin", CAM_InUp);
	gEngfuncs.pfnAddCommand("+camout", CAM_OutDown);
	gEngfuncs.pfnAddCommand("-camout", CAM_OutUp);
	gEngfuncs.pfnAddCommand("thirdperson", CAM_ToThirdPerson);
	gEngfuncs.pfnAddCommand("firstperson", CAM_ToFirstPerson);
	gEngfuncs.pfnAddCommand("+cammousemove", CAM_StartMouseMove);
	gEngfuncs.pfnAddCommand("-cammousemove", CAM_EndMouseMove);
	gEngfuncs.pfnAddCommand("+camdistance", CAM_StartDistance);
	gEngfuncs.pfnAddCommand("-camdistance", CAM_EndDistance);
	gEngfuncs.pfnAddCommand("snapto", CAM_ToggleSnapto);

	cam_command = gEngfuncs.pfnRegisterVariable("cam_command", "0", 0);		  // tells camera to go to thirdperson
	cam_snapto = gEngfuncs.pfnRegisterVariable("cam_snapto", "0", 0);		  // snap to thirdperson view
	cam_idealyaw = gEngfuncs.pfnRegisterVariable("cam_idealyaw", "0", 0);	  // thirdperson yaw: 0 = directly behind the player, looking the same direction (TS over-the-shoulder; stock 90 = side profile)
	cam_idealpitch = gEngfuncs.pfnRegisterVariable("cam_idealpitch", "0", 0); // thirperson pitch
	cam_idealdist = gEngfuncs.pfnRegisterVariable("cam_idealdist", "100", 0); // thirdperson distance (client.dll 0x10025511: "100", stock "64")
	cam_contain = gEngfuncs.pfnRegisterVariable("cam_contain", "0", 0);		  // contain camera to world

	c_maxpitch = gEngfuncs.pfnRegisterVariable("c_maxpitch", "90.0", 0);
	c_minpitch = gEngfuncs.pfnRegisterVariable("c_minpitch", "0.0", 0);
	c_maxyaw = gEngfuncs.pfnRegisterVariable("c_maxyaw", "135.0", 0);
	c_minyaw = gEngfuncs.pfnRegisterVariable("c_minyaw", "-135.0", 0);
	c_maxdistance = gEngfuncs.pfnRegisterVariable("c_maxdistance", "200.0", 0);
	c_mindistance = gEngfuncs.pfnRegisterVariable("c_mindistance", "30.0", 0);

	// TS over-the-shoulder camera preset cvars. client.dll registers them in InitInput (0x10026ff7..
	// 0x1002703c, cam_back, cam_right, cam_up, cl_camtype), all FCVAR_ARCHIVE. cl_camtype default "0"
	// (back-48/right+16/up+12); 3 = custom from cam_back/cam_right/cam_up.
	cl_camtype = gEngfuncs.pfnRegisterVariable("cl_camtype", "0", FCVAR_ARCHIVE);
	cam_back = gEngfuncs.pfnRegisterVariable("cam_back", "90", FCVAR_ARCHIVE);
	cam_right = gEngfuncs.pfnRegisterVariable("cam_right", "0", FCVAR_ARCHIVE);
	cam_up = gEngfuncs.pfnRegisterVariable("cam_up", "12", FCVAR_ARCHIVE);
}

void CAM_ClearStates()
{
	Vector viewangles;

	gEngfuncs.GetViewAngles((float*)viewangles);

	cam_pitchup.state = 0;
	cam_pitchdown.state = 0;
	cam_yawleft.state = 0;
	cam_yawright.state = 0;
	cam_in.state = 0;
	cam_out.state = 0;

	cam_thirdperson = false;
	cam_command->value = 0;
	cam_mousemove = false;

	cam_snapto->value = 0;
	cam_distancemove = false;

	cam_ofs[0] = 0.0;
	cam_ofs[1] = 0.0;
	cam_ofs[2] = CAM_MIN_DIST;

	cam_idealpitch->value = viewangles[PITCH];
	cam_idealyaw->value = viewangles[YAW];
	cam_idealdist->value = CAM_MIN_DIST;
}

void CAM_StartMouseMove()
{
	float flSensitivity;

	//only move the cam with mouse if we are in third person.
	if (cam_thirdperson)
	{
		//set appropriate flags and initialize the old mouse position
		//variables for mouse camera movement
		if (!cam_mousemove)
		{
			cam_mousemove = true;
			iMouseInUse = true;
			CAM_GetCursorPos(&cam_mouse);

			if ((flSensitivity = gHUD.GetSensitivity()) != 0)
			{
				cam_old_mouse_x = cam_mouse.x * flSensitivity;
				cam_old_mouse_y = cam_mouse.y * flSensitivity;
			}
			else
			{
				cam_old_mouse_x = cam_mouse.x;
				cam_old_mouse_y = cam_mouse.y;
			}
		}
	}
	//we are not in 3rd person view..therefore do not allow camera movement
	else
	{
		cam_mousemove = false;
		iMouseInUse = false;
	}
}

//the key has been released for camera movement
//tell the engine that mouse camera movement is off
void CAM_EndMouseMove()
{
	cam_mousemove = false;
	iMouseInUse = false;
}


//----------------------------------------------------------
//routines to start the process of moving the cam in or out
//using the mouse
//----------------------------------------------------------
void CAM_StartDistance()
{
	//only move the cam with mouse if we are in third person.
	if (cam_thirdperson)
	{
		//set appropriate flags and initialize the old mouse position
		//variables for mouse camera movement
		if (!cam_distancemove)
		{
			cam_distancemove = true;
			cam_mousemove = true;
			iMouseInUse = true;
			CAM_GetCursorPos(&cam_mouse);
			cam_old_mouse_x = cam_mouse.x * gHUD.GetSensitivity();
			cam_old_mouse_y = cam_mouse.y * gHUD.GetSensitivity();
		}
	}
	//we are not in 3rd person view..therefore do not allow camera movement
	else
	{
		cam_distancemove = false;
		cam_mousemove = false;
		iMouseInUse = false;
	}
}

//the key has been released for camera movement
//tell the engine that mouse camera movement is off
void CAM_EndDistance()
{
	cam_distancemove = false;
	cam_mousemove = false;
	iMouseInUse = false;
}

int DLLEXPORT CL_IsThirdPerson()
{
	//	RecClCL_IsThirdPerson();

	// client.dll (0x1004fec0): the camera state alone. Death turns it on through the thirdperson
	// toggle (TSHealth, ts_status.cpp), the death camera being the third-person camera (view.cpp).
	// H9 rally mode: the chase camera is a view from outside, so the engine draws the local player (as the car, StudioDrawCar)
	// H9 Strategy: at an MG Tower's gun the view is the gun's sight or its own camera behind it, also for a man with bare hands
	const int tower = H9Veh_TowerView();
	if (tower >= 0)
		return tower;
	return static_cast<int>(cam_thirdperson || H9RallyCam_ChaseActive());
}

void DLLEXPORT CL_CameraOffset(float* ofs)
{
	//	RecClCL_GetCameraOffsets(ofs);

	VectorCopy(cam_ofs, ofs);
}
