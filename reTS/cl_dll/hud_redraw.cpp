/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// hud_redraw.cpp
//
#include "hud.h"
#include "ms/ms_charsel.h"
#include "cl_util.h"

#include "vgui_TeamFortressViewport.h"
#include "h9_rallycar.h" // H9RallyCam_LocalIsCar
#include "h9_ctxanim.h" // H9CtxAnim_DrawBeam
#include "h9_weather.h" // H9Weather_DrawHud
#include "h9_implantfx.h" // H9ImplantFx_DrawScreen
#include "h9_parachute_view.h" // H9Para_DrawScreen
#include "h9_soldier_view.h" // H9Soldier_DrawScreen
#include "h9_medpack_fx.h" // H9Medpack_DrawScreen
#include "h9_rage.h" // H9Rage_DrawScreen
#include "h9_commander_view.h" // H9Commander_IsUp: TS's gun and health parts hidden in the commander's view
#include "h9_sthud.h" // H9StHud_On: Strategy's own clusters
#include "h9_vehicle_view.h" // H9Veh_InSeat: and in a vehicle's seat

#define MAX_LOGO_FRAMES 56

int grgLogoFrame[MAX_LOGO_FRAMES] =
	{
		1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 13, 13, 13, 13, 12, 11, 10, 9, 8, 14, 15,
		16, 17, 18, 19, 20, 20, 20, 20, 20, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
		29, 29, 29, 29, 29, 28, 27, 26, 25, 24, 30, 31};


extern bool g_iVisibleMouse;

float HUD_GetFOV();

extern cvar_t* sensitivity; // inputw32.cpp; 0x10049865 reads its value directly (no clamp)

extern float v_frametime; // view.cpp, the last V_CalcRefdef's frametime

// client.dll 0x10049620: move m_iFOV toward the target by half the gap times frametime x 50, at least
// 1 degree a call, chopped to a whole number, never past the target. Unset (under 0.001), it jumps.
void CHud::EaseFOV(int target)
{
	if ((float)m_iFOV < 0.001f)
	{
		m_iFOV = target;
		return;
	}
	if (target == m_iFOV)
		return;

	int gap = target - m_iFOV;
	if (gap <= 0)
		gap = -gap;
	double step = (double)(gap / 2) * v_frametime * 50.0;
	if (!(step > 1.0))
		step = 1.0;

	if (target > m_iFOV)
	{
		m_iFOV = (int)((double)m_iFOV + step);
		if (m_iFOV >= target)
			m_iFOV = target;
	}
	else
	{
		m_iFOV = (int)((double)m_iFOV - step);
		if (m_iFOV <= target)
			m_iFOV = target;
	}
}

// Think
void CHud::Think()
{
	// client.dll 0x10049760 reads no screen info here (VidInit does) and has no spectate-only FOV.
	int newfov;
	HUDLIST* pList = m_pHudList;

	while (pList)
	{
		if ((pList->p->m_iFlags & HUD_ACTIVE) != 0)
			pList->p->Think();
		pList = pList->pNext;
	}

	// client.dll 0x10049760: the default is default_fov held to 70..110, or 80 when it is under 0.001.
	// The field of view eases toward the target (the zoom, else that default) instead of jumping
	// (0x10049620), and the sensitivity scales with the target over the default while the eased
	// view is still 0.01 or more away from the default.
	const float fovValue = default_fov->value;
	float def;
	if (fovValue < 0.001f)
		def = 80.0f;
	else if (fovValue < 110.0f && !(fovValue > 70.0f))
		def = 70.0f;
	else if (fovValue < 110.0f)
		def = fovValue;
	else
		def = 110.0f;

	newfov = (int)HUD_GetFOV();
	EaseFOV((float)newfov < 0.001f ? (int)def : newfov);

	// the clients fov is actually set in the client data update section of the hud

	float diff = (float)m_iFOV - def;
	if (diff <= 0.0f)
		diff = -diff;
	if (diff < 0.01f)
	{
		// reset to saved sensitivity
		m_flMouseSensitivity = 0;
	}
	else
	{
		// set a new sensitivity that is proportional to the change from the FOV default
		m_flMouseSensitivity = ((float)newfov / def) * sensitivity->value * CVAR_GET_FLOAT("zoom_sensitivity_ratio");
	}

	// think about default fov
	if ((float)m_iFOV < 0.001f)
		m_iFOV = (int)def;
}

// Redraw
// step through the local data,  placing the appropriate graphics & text as appropriate
// returns 1 if they've changed, 0 otherwise
bool CHud::Redraw(float flTime, bool intermission)
{
	m_fOldTime = m_flTime; // save time of previous redraw
	m_flTime = flTime;
	const cl_entity_t* const me = gEngfuncs.GetLocalPlayer();
	m_flNews = me && me->curstate.msg_time > 0 ? (float)me->curstate.msg_time : flTime;
	m_flTimeDelta = (double)m_flTime - m_fOldTime;
	static float m_flShotTime = 0;

	// Clock was reset, reset delta
	if (m_flTimeDelta < 0)
		m_flTimeDelta = 0;

	// Bring up the scoreboard during intermission
	if (gViewPort)
	{
		gViewPort->RallyWelcome();
		if (m_iIntermission && !intermission)
		{
			// Have to do this here so the scoreboard goes away
			m_iIntermission = intermission;
			gViewPort->HideCommandMenu();
			gViewPort->HideScoreBoard();
			gViewPort->UpdateSpectatorPanel();
		}
		else if (!m_iIntermission && intermission)
		{
			m_iIntermission = intermission;
			gViewPort->HideCommandMenu();
			gViewPort->HideVGUIMenu();
			gViewPort->ShowScoreBoard();
			gViewPort->UpdateSpectatorPanel();

			// Take a screenshot if the client's got the cvar set
			if (CVAR_GET_FLOAT("hud_takesshots") != 0)
				m_flShotTime = flTime + 1.0; // Take a screenshot in a second
		}
	}

	if (0 != m_flShotTime && m_flShotTime < flTime)
	{
		gEngfuncs.pfnClientCmd("snapshot\n");
		m_flShotTime = 0;
	}

	m_iIntermission = intermission;

	// if no redrawing is necessary
	// return 0;

	if (!intermission)
		H9Weather_DrawHud(); // H9: the flash as the weather turns (h9_weather.cpp)
	if (!intermission)
		H9Rage_DrawScreen(); // H9: Spice's red rage haze and the withdrawal's flicker (h9_rage.cpp)
	if (!intermission)
		H9ImplantFx_DrawScreen(); // H9 adventure: the Sandevistan's green tint and the trail at the screen's edges (h9_implantfx.cpp)
	if (!intermission)
		H9Medpack_DrawScreen(); // H9 Strategy: a heal's green flash, its number and the channel's bar (h9_medpack_fx.cpp)
	if (!intermission)
		H9Para_DrawScreen(); // H9 Strategy: "Hold SPACE: parachute" (h9_parachute_view.cpp)
	if (!intermission)
		H9CtxAnim_DrawBeam(); // H9: the light from the wrist to the window, under every element (h9_ctxanim.cpp)

	// draw all registered HUD elements. client.dll's Redraw (0x10021aa0) has no HUD-off gate: nohud is
	// tested by the elements it hides (TSHud_NoHud, ts_hud.h).
	{
		// H9 Strategy: in the commander's top-down view the same parts go (h9_commander_view.cpp)
		const bool rallyCar = H9RallyCam_LocalIsCar() || H9Commander_IsUp() || H9Veh_InSeat(); // and in a vehicle's seat (h9_vehicle_view.cpp)
		auto IsRallyHidden = [this](const CHudBase* p) {
			return p == &m_Ammo || p == &m_Health || p == &m_Geiger || p == &m_Battery || p == &m_Flash || p == &m_AmmoSecondary ||
				   p == &m_StatusBar || p == &m_TSStatus || p == &m_TSAmmo || p == &m_TSWeaponBar || p == &m_TSPowerUp || p == &m_TSReticle;
		};
		HUDLIST* pList = m_pHudList;

		while (pList)
		{
			if (!intermission)
			{
				if ((pList->p->m_iFlags & HUD_ACTIVE) != 0 && (m_iHideHUDDisplay & HIDEHUD_ALL) == 0)
				{
					// H9 rally mode: the player is a car; TS's gun, health and stamina parts mean nothing in it (the race HUD, the
					// chat and the messages stay)
					// (Strategy's vitals stay in a seat: the vehicle's own cluster is at the other side)
					const bool vitals = pList->p == &m_TSStatus && H9Veh_InSeat() && !H9Commander_IsUp() && H9StHud_On();
					if (!(rallyCar && IsRallyHidden(pList->p) && !vitals) && !MSCharSel_IsUp())
						pList->p->Draw(flTime);
				}
			}
			else
			{ // it's an intermission,  so only draw hud elements that are set to draw during intermissions
				if ((pList->p->m_iFlags & HUD_INTERMISSION) != 0)
					pList->p->Draw(flTime);
			}

			pList = pList->pNext;
		}
	}

	if (!intermission && (m_iHideHUDDisplay & HIDEHUD_ALL) == 0 && !H9Commander_IsUp() && !MSCharSel_IsUp())
		H9Soldier_DrawScreen(); // H9 Strategy: his breath, while it is not full (h9_soldier_view.cpp)

	MSCharSel_Draw(); // nothing else of the HUD while the character screen is up

	// are we in demo mode? do we need to draw the logo in the top corner?
	if (0 != m_iLogo)
	{
		int x, y, i;

		if (m_hsprLogo == 0)
			m_hsprLogo = LoadSprite("sprites/%d_logo.spr");

		SPR_Set(m_hsprLogo, 250, 250, 250);

		x = SPR_Width(m_hsprLogo, 0);
		x = ScreenWidth - x;
		y = SPR_Height(m_hsprLogo, 0) / 2;

		// Draw the logo at 20 fps
		int iFrame = (int)(flTime * 20) % MAX_LOGO_FRAMES;
		i = grgLogoFrame[iFrame] - 1;

		SPR_DrawAdditive(i, x, y, NULL);
	}

	/*
	if ( g_iVisibleMouse )
	{
		void IN_GetMousePos( int *mx, int *my );
		int mx, my;

		IN_GetMousePos( &mx, &my );
		
		if (m_hsprCursor == 0)
		{
			char sz[256];
			sprintf( sz, "sprites/cursor.spr" );
			m_hsprCursor = SPR_Load( sz );
		}

		SPR_Set(m_hsprCursor, 250, 250, 250 );
		
		// Draw the logo at 20 fps
		SPR_DrawAdditive( 0, mx, my, NULL );
	}
	*/

	return true;
}

void ScaleColors(int& r, int& g, int& b, int a)
{
	float x = (float)a / 255;
	r = (int)(r * x);
	g = (int)(g * x);
	b = (int)(b * x);
}

int CHud::DrawHudString(int xpos, int ypos, int iMaxX, const char* szIt, int r, int g, int b)
{
	return xpos + gEngfuncs.pfnDrawString(xpos, ypos, szIt, r, g, b);
}

int CHud::DrawHudNumberString(int xpos, int ypos, int iMinX, int iNumber, int r, int g, int b)
{
	char szString[32];
	sprintf(szString, "%d", iNumber);
	return DrawHudStringReverse(xpos, ypos, iMinX, szString, r, g, b);
}

// draws a string from right to left (right-aligned)
int CHud::DrawHudStringReverse(int xpos, int ypos, int iMinX, const char* szString, int r, int g, int b)
{
	return xpos - gEngfuncs.pfnDrawStringReverse(xpos, ypos, szString, r, g, b);
}

int CHud::DrawHudNumber(int x, int y, int iFlags, int iNumber, int r, int g, int b)
{
	int iWidth = GetSpriteRect(m_HUD_number_0).right - GetSpriteRect(m_HUD_number_0).left;
	int k;

	if (iNumber > 0)
	{
		// SPR_Draw 100's
		if (iNumber >= 100)
		{
			k = iNumber / 100;
			SPR_Set(GetSprite(m_HUD_number_0 + k), r, g, b);
			SPR_DrawAdditive(0, x, y, &GetSpriteRect(m_HUD_number_0 + k));
			x += iWidth;
		}
		else if ((iFlags & DHN_3DIGITS) != 0)
		{
			//SPR_DrawAdditive( 0, x, y, &rc );
			x += iWidth;
		}

		// SPR_Draw 10's
		if (iNumber >= 10)
		{
			k = (iNumber % 100) / 10;
			SPR_Set(GetSprite(m_HUD_number_0 + k), r, g, b);
			SPR_DrawAdditive(0, x, y, &GetSpriteRect(m_HUD_number_0 + k));
			x += iWidth;
		}
		else if ((iFlags & (DHN_3DIGITS | DHN_2DIGITS)) != 0)
		{
			//SPR_DrawAdditive( 0, x, y, &rc );
			x += iWidth;
		}

		// SPR_Draw ones
		k = iNumber % 10;
		SPR_Set(GetSprite(m_HUD_number_0 + k), r, g, b);
		SPR_DrawAdditive(0, x, y, &GetSpriteRect(m_HUD_number_0 + k));
		x += iWidth;
	}
	else if ((iFlags & DHN_DRAWZERO) != 0)
	{
		SPR_Set(GetSprite(m_HUD_number_0), r, g, b);

		// SPR_Draw 100's
		if ((iFlags & DHN_3DIGITS) != 0)
		{
			//SPR_DrawAdditive( 0, x, y, &rc );
			x += iWidth;
		}

		if ((iFlags & (DHN_3DIGITS | DHN_2DIGITS)) != 0)
		{
			//SPR_DrawAdditive( 0, x, y, &rc );
			x += iWidth;
		}

		// SPR_Draw ones

		SPR_DrawAdditive(0, x, y, &GetSpriteRect(m_HUD_number_0));
		x += iWidth;
	}

	return x;
}


int CHud::GetNumWidth(int iNumber, int iFlags)
{
	if ((iFlags & DHN_3DIGITS) != 0)
		return 3;

	if ((iFlags & DHN_2DIGITS) != 0)
		return 2;

	if (iNumber <= 0)
	{
		if ((iFlags & DHN_DRAWZERO) != 0)
			return 1;
		else
			return 0;
	}

	if (iNumber < 10)
		return 1;

	if (iNumber < 100)
		return 2;

	return 3;
}

int CHud::GetHudNumberWidth(int number, int width, int flags)
{
	const int digitWidth = GetSpriteRect(m_HUD_number_0).right - GetSpriteRect(m_HUD_number_0).left;

	int totalDigits = 0;

	if (number > 0)
	{
		totalDigits = static_cast<int>(log10(number)) + 1;
	}
	else if ((flags & DHN_DRAWZERO) != 0)
	{
		totalDigits = 1;
	}

	totalDigits = V_max(totalDigits, width);

	return totalDigits * digitWidth;
}

int CHud::DrawHudNumberReverse(int x, int y, int number, int flags, int r, int g, int b)
{
	if (number > 0 || (flags & DHN_DRAWZERO) != 0)
	{
		const int digitWidth = GetSpriteRect(m_HUD_number_0).right - GetSpriteRect(m_HUD_number_0).left;

		int remainder = number;

		do
		{
			const int digit = remainder % 10;
			const int digitSpriteIndex = m_HUD_number_0 + digit;

			//This has to happen *before* drawing because we're drawing in reverse
			x -= digitWidth;

			SPR_Set(GetSprite(digitSpriteIndex), r, g, b);
			SPR_DrawAdditive(0, x, y, &GetSpriteRect(digitSpriteIndex));

			remainder /= 10;
		} while (remainder > 0);
	}

	return x;
}
