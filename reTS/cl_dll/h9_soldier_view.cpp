// ---- H9 Strategy: the infantry's movement, the client's side (h9_soldier_view.h; the rules are common/h9_soldier.h) ------------------------
#include "hud.h"
#include "cl_util.h"
#include "const.h"

#include "h9_cmdui_engine.h" // H9CmdUi_Frame, H9CmdUi_On
#include "h9_soldier_view.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap
#include "h9_sthud.h"        // H9StHud_Vitals' place
#include "h9_vehicle_view.h" // H9Veh_InSeat
#include "../dlls/h9_soldier.h"
#include "../pm_shared/h9_soldiermove.h"

#include <math.h>

bool CL_IsDead(); // input.cpp

using namespace h9move;

namespace
{
// the command being predicted, for his own shots (hl_weapons.cpp)
Tune s_tune;
int s_stunt = 0;
float s_clock = 0;
float s_speed = 0;
bool s_ducked = false;
}

void H9Soldier_Predict(int stunt, float clock, bool ducked, const float* velocity)
{
	s_tune = Read(gEngfuncs.PhysInfo_ValueForKey(kKey));
	s_stunt = stunt;
	s_clock = clock;
	s_ducked = ducked;
	s_speed = sqrtf(velocity[0] * velocity[0] + velocity[1] * velocity[1]);
}

// ts_gun.cpp in client.dll (the server's are dlls/h9_soldier.cpp)
bool H9Soldier_HandsBusy(CBasePlayer*) { return HandsBusy(s_tune, s_stunt, s_clock); }
float H9Soldier_Steady(CBasePlayer*) { return Steady(s_tune, s_ducked, s_stunt, s_speed); }

bool H9Soldier_SprintKey()
{
	return Read(gEngfuncs.PhysInfo_ValueForKey(kKey)).OnFoot() && H9Strategy_OnMap() && !H9Veh_InSeat() && g_iUser1 == 0;
}

bool H9Soldier_Lowered() { return g_iUser1 == 0 && HandsBusy(g_h9Move, g_h9MoveBits, g_h9MoveClock); }

float H9Soldier_CrossSteady(float speed) { return Steady(g_h9Move, g_h9MoveDucked, g_h9MoveBits, speed); }

void H9Soldier_DrawScreen()
{
	if (!g_h9Move.OnFoot() || g_h9Move.tire <= 0 || g_h9MoveSpent <= 0.005f || g_iUser1 != 0 || CL_IsDead() || !H9Strategy_OnMap() || H9Veh_InSeat())
		return;
	const float left = Clamp(1 - g_h9MoveSpent, 0, 1);
	const bool low = left < kFresh;
	if (H9CmdUi_On() && H9StHud_On())
	{
		// inside the upper edge of the panel with his health (h9_sthud_v2.h DrawVitals: 430 by 104, 28 from the corner): above it, it was lost on a pale floor
		cmdui::Ui& ui = H9CmdUi_Frame();
		const float w = ui.S(430 - 36), h = fmaxf(3, ui.S(4)), x = ui.S(28 + 18), y = ui.G().Height() - ui.S(28 + 104 - 5);
		ui.Rect(x, y, w, h, cmdui::LINE, 200);
		ui.Rect(x, y, w * left, h, low ? cmdui::BAD : cmdui::TEXT, 235);
		return;
	}
	const int w = 120, h = 3, x = ScreenWidth / 2 - w / 2, y = ScreenHeight * 88 / 100;
	FillRGBA(x, y, w, h, 60, 60, 60, 120);
	FillRGBA(x, y, (int)(w * left), h, 230, low ? 90 : 230, low ? 70 : 230, 220);
}

void H9Soldier_Gun(float* origin, float* angles, const float* forward, const float* right, const float* up, float dt)
{
	static float s_low = 0; // 0 as he holds it, 1 lowered
	const bool down = H9Soldier_Lowered();
	s_low = Clamp(s_low + (down ? dt / 0.16f : -dt / kRaise), 0, 1);
	if (s_low <= 0)
		return;
	const float k = s_low * s_low * (3 - 2 * s_low);
	for (int i = 0; i < 3; i++)
		origin[i] += k * (-1.0f * forward[i] - 1.5f * right[i] - 1.6f * up[i]);
	angles[0] -= 9 * k; // the gun's pitch is up, the view's down
	angles[1] += 16 * k;
}
