// ---- H9 Strategy: the hit marker, the engine's part --------------------------------------------------------------------------------------
// h9_hitmark.h is the outline, h9_hitmark_calc.h the message, the shapes and the sounds' volumes.

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "h9_cmdui_engine.h"
#include "h9_hitmark.h"
#include "h9_hitmark_calc.h"
#include "h9_vehicle_view.h" // H9Veh_InSeat

extern "C" int CL_IsThirdPerson();
bool TS_AimScreen(int& x, int& y); // ts_reticle.cpp: where the third-person crosshair stands

namespace
{
using namespace h9hit;

cvar_t *s_cvOn, *s_cvVolume;
Mark s_mark;
float s_flSound[8]; // when each kind's sound last played

void Sound(int kind, float now)
{
	float vol = s_cvVolume ? s_cvVolume->value : 0;
	if (vol <= 0)
		return;
	const Snd s = SoundOf(kind);
	float& last = s_flSound[kind & 7];
	if (now >= last && now - last < s.gap)
		return;
	last = now;
	vol = s.volume * (vol > 1 ? 1 : vol);
	PlaySound(s.file, vol);
}

struct CHudH9Hitmark : public CHudBase
{
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float) override
	{
		if (s_mark.kind == NONE)
			return true;
		const float age = gEngfuncs.GetClientTime() - s_mark.at;
		if (age < 0 || age >= Life(s_mark.kind))
		{
			s_mark = Mark();
			return true;
		}
		if (TSHud_NoHud() || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL) != 0)
			return true;
		int cx = ScreenWidth / 2, cy = ScreenHeight / 2;
		if (0 != CL_IsThirdPerson() && !H9Veh_InSeat())
			TS_AimScreen(cx, cy); // (off the screen: its middle)
		const Look l = LookOf(s_mark.kind, s_mark.force, age);
		float st[STROKES][4];
		const int n = StrokesOf(s_mark.kind, l, st);
		cmdui::Ui& ui = H9CmdUi_Frame();
		const int a = (int)(l.alpha * 235);
		for (int pass = 0; pass < 2; pass++) // a dark edge first: it shows on snow and sky too
			for (int i = 0; i < n; i++)
				ui.Line(cx + ui.S(st[i][0]), cy + ui.S(st[i][1]), cx + ui.S(st[i][2]), cy + ui.S(st[i][3]), ui.S(pass ? l.width : l.width + 2.0f),
					pass ? cmdui::Rgb{(uint8_t)l.r, (uint8_t)l.g, (uint8_t)l.b} : cmdui::Rgb{0, 0, 0}, pass ? a : a / 2);
		return true;
	}
};
CHudH9Hitmark s_Hud;
} // namespace

bool H9Hitmark_Msg(int op, const void* buf, int size)
{
	if (op != OP_HITMARK)
		return false;
	Mark m;
	if (size < 2 || !buf || !s_cvOn || s_cvOn->value == 0 || !Parse(((const unsigned char*)buf)[1], m))
		return true;
	const float now = gEngfuncs.GetClientTime();
	m.at = now;
	if (Replaces(s_mark, m.kind, now))
		s_mark = m;
	Sound(m.kind, now);
	return true;
}

void H9Hitmark_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_st_hitmark", "1", FCVAR_ARCHIVE);                // Strategy: 1 a marker at the crosshair when your shot hurts an enemy, 0 none
	s_cvVolume = CVAR_CREATE("cl_h9_st_hitmark_volume", "0.7", FCVAR_ARCHIVE);   // Strategy: how loud its sound is, 0 none
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}
// ---- end H9 Strategy: the hit marker -----------------------------------------------------------------------------------------------------
