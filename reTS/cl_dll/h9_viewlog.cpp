/*
h9_viewlog.cpp -- cl_h9_viewlog: where the view model is drawn against where the camera is, for finding a camera that stays behind

cl_h9_viewlog 1 writes a line to h9_viewlog.txt in the game folder whenever the view model is drawn far from the camera the client
worked out this frame (V_CalcRefdef's vieworg), or the camera the engine draws with (IEngineStudio.GetViewInfo) is not the
client's, or the client's camera stood still while the predicted origin moved, or the renderer's own matrices do not put a point
straight ahead of the camera in the middle of the screen (TriAPI WorldToScreen, as the view model is drawn). cl_h9_viewlog 2
writes a line every tenth of a second whatever happens. Ten lines a second at most, the frame's numbers in each: the client's
camera, the engine's camera, the predicted origin (simorg), the view model's origin, where the point ahead lands on the screen
(0 0 is the middle, 1 the edge), and the trace hull and physics entities the client's player move holds.
0 (the default): nothing is measured or written. It is not kept between launches.
*/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "pm_defs.h"
#include "r_studioint.h"
#include "ref_params.h"
#include "triangleapi.h"

#include <stdio.h>
#include <math.h>

extern engine_studio_api_t IEngineStudio;
extern playermove_t* pmove; // pm_shared.cpp

namespace
{
cvar_t* s_cv;
float s_view[3], s_sim[3], s_lastView[3], s_lastSim[3], s_fwd[3], s_scr[2];
float s_time, s_lastTime, s_nextLine;
int s_frame, s_lines;
bool s_have;

float Dist(const float* a, const float* b)
{
	const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
	return sqrtf(x * x + y * y + z * z);
}

void Line(const char* why, const float* engine, const float* model)
{
	if (s_time < s_nextLine && s_time >= s_nextLine - 1.0f)
		return;
	s_nextLine = s_time + 0.1f;
	FILE* f = fopen("h9_viewlog.txt", "a");
	if (f == nullptr)
		return;
	if (s_lines++ == 0)
		fprintf(f, "---- cl_h9_viewlog on\n");
	fprintf(f, "t %.3f frame %d %s | view %.1f %.1f %.1f | engine %.1f %.1f %.1f | sim %.1f %.1f %.1f | viewmodel %.1f %.1f %.1f | ahead on screen %.3f %.3f | usehull %d physents %d\n",
		s_time, s_frame, why, s_view[0], s_view[1], s_view[2], engine[0], engine[1], engine[2], s_sim[0], s_sim[1], s_sim[2],
		model ? model[0] : 0.0f, model ? model[1] : 0.0f, model ? model[2] : 0.0f, s_scr[0], s_scr[1],
		pmove ? pmove->usehull : -1, pmove ? pmove->numphysent : -1);
	fclose(f);
}
}

void H9ViewLog_Init()
{
	s_cv = CVAR_CREATE("cl_h9_viewlog", "0", 0);
}

// V_CalcRefdef's end: the camera this frame
void H9ViewLog_View(const struct ref_params_s* pparams)
{
	if (s_cv == nullptr || s_cv->value == 0.0f)
	{
		s_have = false;
		return;
	}
	s_time = gEngfuncs.GetClientTime();
	s_frame++;
	for (int i = 0; i < 3; i++)
	{
		s_view[i] = pparams->vieworg[i];
		s_sim[i] = pparams->simorg[i];
		s_fwd[i] = pparams->forward[i];
	}
	if (s_have && s_time > s_lastTime && Dist(s_view, s_lastView) < 0.05f && Dist(s_sim, s_lastSim) > 4.0f)
		Line("camera still, origin moved", s_view, nullptr);
	for (int i = 0; i < 3; i++)
	{
		s_lastView[i] = s_view[i];
		s_lastSim[i] = s_sim[i];
	}
	s_lastTime = s_time;
	s_have = true;
}

// StudioDrawModel, the view model being drawn: its origin against the cameras
void H9ViewLog_ViewModel(const cl_entity_t* ent)
{
	if (!s_have || ent == nullptr || s_cv == nullptr || s_cv->value == 0.0f)
		return;
	float o[3], u[3], r[3], f[3];
	IEngineStudio.GetViewInfo(o, u, r, f);
	const float* at = ent->origin;
	// a point straight ahead of the camera, through the renderer's matrices as they are while the view model is drawn
	float ahead[3] = {s_view[0] + s_fwd[0] * 128.0f, s_view[1] + s_fwd[1] * 128.0f, s_view[2] + s_fwd[2] * 128.0f};
	s_scr[0] = s_scr[1] = 9.0f;
	if (gEngfuncs.pTriAPI != nullptr && gEngfuncs.pTriAPI->WorldToScreen != nullptr)
		gEngfuncs.pTriAPI->WorldToScreen(ahead, s_scr);
	if (Dist(o, s_view) > 2.0f)
		Line("engine camera is not the client's", o, at);
	else if (Dist(at, s_view) > 40.0f)
		Line("view model far from the camera", o, at);
	else if (fabsf(s_scr[0]) > 0.15f || fabsf(s_scr[1]) > 0.15f)
		Line("the renderer's camera is not the view's", o, at);
	else if (s_cv->value >= 2.0f)
		Line("frame", o, at);
}
