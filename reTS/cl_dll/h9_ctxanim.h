// H9: contextual animations: a hand that does something because of what the player is doing, seen by himself on the view
// model and by everyone on his model (h9_ctxanim.cpp; docs/CONTEXT_ANIMATIONS.txt).
#pragma once

void H9CtxAnim_Init();    // from CHud::Init: cl_h9_wrist
void H9CtxAnim_VidInit(); // from CHud::VidInit: the last map's players are forgotten
void H9CtxAnim_Frame();   // from HUD_Frame: what is open, every hand's progress, the sounds

// Whether a window of Apollo RP that this library draws is open. Such a window has the cursor through this too
// (TeamFortressViewport::UpdateCursorState): a new one is added here, once, and raises the wrist with it.
bool H9ArpWindow_IsUp();

// StudioDrawModel, the view model's bones just set up (bones, light and the model's own transform, in the world).
void H9CtxAnim_View(const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], const float (*model)[4]);
// StudioDrawModel, the view model just drawn: the glow, in the view model's depth.
void H9CtxAnim_ViewGlow();

// A player shoved (h9_shovemod): his push of both hands starts at the next frame, if he is in view (H9CA_SHOVE); with press he
// used a lift button or a door, and one hand presses (H9CA_PRESS). From the plugin's event events/h9_shove.sc, hooked in
// hl_events.cpp (EV_H9Shove); cl_h9_shovepose.
void H9CtxAnim_Shove(int player, bool press);

// StudioDrawPlayer, the bones just set up for player entindex; yaw is the model's, in degrees.
void H9CtxAnim_Player(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw);
// Around the draw of that model: the hand of one without finger bones, closed and put back.
void H9CtxAnim_FistBegin(void* studiohdr);
void H9CtxAnim_FistEnd(void* studiohdr);

void H9CtxAnim_DrawGlows(); // from HUD_DrawTransparentTriangles: the glow on the players drawn this frame
void H9CtxAnim_DrawBeam();  // from CHud::Redraw, under the HUD: the light from the wrist to the window
