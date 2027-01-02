//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

// Triangle rendering, if any

#include "hud.h"
#include "h9_weather.h" // H9: the weather under the open sky
#include "ms/ms_charsel.h"
#include "cl_util.h"

// Triangle rendering apis are in gEngfuncs.pTriAPI

#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "triangleapi.h"
#include "Exports.h"

#include "particleman.h"
#include "tri.h"
#include "ts_particles.h" // TS client impact-effect particle pool
#include "ts_attachments.h" // TS gun lasersight + flashlight render
#include "ts_bullets.h"     // the client bullet simulation
#include "ts_emitter.h" // TS map fog
#include "h9_racefx.h" // H9: the race cars' tyre marks, spray, shadow and brake lights, and the race weather
#include "h9_gore.h" // H9: wounds, pieces and blood
#include "h9_sidemark.h"
#include "h9_chatbubble.h" // H9: the typing sprite in the player's colour
#include "h9_ctxanim.h" // H9: the contextual animations' glow
#include "h9_shielding.h" // H9: combat shielding
#include "h9_carmenu.h" // H9: the rally car menu's showroom shadow
#include "h9_strategy_hud.h" // H9: Strategy's glows on the ground
#include "h9_helifx.h" // H9: a helicopter's smoke and voices
#include "h9_vehflash.h" // H9: the fire at the muzzles of Strategy's vehicles
#include "h9_vehicle_view.h"  // H9: Strategy's vehicles' track and tyre marks
#include "h9_stfx.h"         // H9: Strategy's Orbital Lance and pings on the world
extern IParticleMan* g_pParticleMan;

/*
=================
HUD_DrawNormalTriangles

Non-transparent triangles-- add them here
=================
*/
void DLLEXPORT HUD_DrawNormalTriangles()
{
	//	RecClDrawNormalTriangles();
	H9Weather_DrawClouds(); // H9: over the map's sky, behind all else (h9_weather.cpp); nothing without weather

	// client.dll runs the stock spectator overview here (it keeps the overview parser, 0x10022da0);
	// DrawOverview draws only in the map camera modes.
	gHUD.m_Spectator.DrawOverview();
	MSCharSel_DrawBackdrop();
	H9Gore_DrawSolid(); // H9: wounds, pieces, blood on walls and floors (h9_gore.cpp); nothing when cl_h9_gore is 0
	H9SideMark_Draw(); // H9: the side marks on Strategy's soldiers (h9_sidemark.cpp); nothing outside Strategy
}


/*
=================
HUD_DrawTransparentTriangles

Render any triangles with transparent rendermode needs here
=================
*/
void DLLEXPORT HUD_DrawTransparentTriangles()
{
	//	RecClDrawTransparentTriangles();


	if (g_pParticleMan)
		g_pParticleMan->Update();

	// client.dll's FX root (0x10056dd0) runs, in order: the player shadows (0x10055760), the lasers
	// (0x1003de00) and flashlights (0x1003bad0), then the particle pool (0x100520d0).
	TS_Shadows_Draw();
	TS_Attachments_Draw();
	TSParticles_Update();
	H9RaceFx_Draw(); // H9: the race's visual effects (h9_racefx.cpp); nothing when cl_h9_racefx is 0
	H9Gore_DrawTransparent(); // H9: blood in the air
	H9CtxAnim_DrawGlows(); // H9: the light on the wrists of the players drawn (h9_ctxanim.cpp)
	H9Shielding_Draw(); // H9: the shells of combat shielding (h9_shielding.cpp); nothing while nobody has one on
	H9CarMenu_Draw(); // H9: the car menu's showroom car's shadow (nothing while no rally menu shows a car)
	H9Strategy_DrawWorld(); // H9: Strategy's glows under the zones and nodes (h9_strategy_hud.cpp); nothing outside Strategy
	H9Veh_DrawMarks();      // H9: Strategy's vehicles' track and tyre marks (h9_vehicle_view.cpp); nothing while none was laid
	H9HeliFx_Frame();       // H9: a helicopter that is gone falls silent (h9_helifx.cpp)
	H9VehFlash_Draw();      // H9: the fire at the muzzles of Strategy's vehicles (h9_vehflash.cpp); nothing while none fires
	H9ChatBubble_DrawTyping(); // H9: the typing sprites in the player's colour of the panels; nothing with the colour as shipped
	H9StFx_DrawWorld(); // H9: Strategy's Orbital Lance, its warning ring and beams (h9_stfx.cpp); nothing while none strikes

	// The client bullet simulation: step every queued round, draw them in slow motion. Last in
	// client.dll's HUD_DrawTransparentTriangles too (FUN_10034e60 at 0x10056e59, after the
	// particle pool and before the fog is switched off).
	TSBullets_Update();
	H9Weather_Draw(); // H9: rain, snow, splashes, breath (h9_weather.cpp); nothing without weather

	// client.dll's FX root (FUN_10056dd0) ends with glDisable(GL_FOG): the fog the V_CalcRefdef tail
	// turned on covers the world and the transparent pass, not what is drawn after it.
	TS_FogFrameEnd();
}
