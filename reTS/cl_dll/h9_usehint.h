// ---- H9 "Press E to use" beside the crosshair (h9_usehint.cpp) ---------------------------------------------------------------------------
#pragma once

void H9UseHint_Init();
void H9UseHint_VidInit(); // a new map: nothing is said, nobody is a stranger, no radar feed or radio line is left of the last one
// The words "Press use (default e) to ..." of a server's text go beside the crosshair, with the player's own key: taken out of text, shown for hold seconds. fromCore: a text of
// Apollo RP's HUD. True when a line was taken out. Nothing with cl_h9_usehint 0.
bool H9UseHint_FromText(char* text, float hold, bool fromCore);
