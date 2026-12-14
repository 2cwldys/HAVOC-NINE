// ---- H9 implant effects (the adventure's implants, msscript/design/implants.md) --------------------------------------------------------
// The Sandevistan's look and sound on the client. For the user, while it runs (MSImp op 3 FX, handed over by ms/implanthud.cpp): a green
// tint easing in and out, the world's sounds pitched down while his own stay as they are, and a trail at the screen's edges drawn from
// h9_screencopy (OpenGL only: elsewhere, the web build among them, the tint alone). For everyone (the message MSImpGhost, sent by the
// server to every game that reads MSImp, about players and bots alike): green afterimages of that player along his path, each fading in
// 0.4 s. The rules are h9_implantfx_calc.h.
//
// cl_h9_implantfx (saved) turns the user's screen effects down or off; cl_h9_implantfx_test <seconds> <rate> [entindex] runs them with no
// server (and the afterimages of entindex, or of the user in third person).
#pragma once

struct cl_entity_s;
struct entity_state_s;

// From CHud::Init: the cvar, the test command, MSImpGhost and the FX handler of ms/implanthud.cpp.
void H9ImplantFx_Init();
// From CHud::VidInit: no run and no trail carries over to the next map.
void H9ImplantFx_VidInit();
// From CHud::Redraw, under the HUD's elements: the tint and the trail at the edges.
void H9ImplantFx_DrawScreen();
// From HUD_CreateEntities: the afterimages due this frame.
void H9ImplantFx_CreateEntities();

// The factor a sound made by entity idx (0: the world) is pitched by, where the code used g_flClientSlow: g_flClientSlow, and lower
// while the user's Sandevistan runs, for what it slows (not the user, not his teammates).
float H9ImplantFx_SoundSlow(int idx);

// The studio renderer's part (StudioModelRenderer.cpp, StudioDrawModel): an afterimage is drawn as its owner, in the pose he had. True
// from Begin: the entity is one; state is filled for StudioDrawPlayer and H9ImplantFx_GhostEnd() must follow the draw (it gives the
// owner's gait back).
bool H9ImplantFx_IsGhost(const struct cl_entity_s* ent);
bool H9ImplantFx_GhostBegin(struct cl_entity_s* ent, int frameCount, struct entity_state_s* state);
void H9ImplantFx_GhostEnd();
// ---- end H9 implant effects -----------------------------------------------------------------------------------------------------------
