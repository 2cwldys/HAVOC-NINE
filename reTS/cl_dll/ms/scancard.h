// ---- MS scan card ------------------------------------------------------------------------------------------------------------------
// The Scanner Eye (an implant of msscript's, implants_basic.cpp) marks the enemies the player sees for some seconds. This draws a
// bracket on each marked one, through walls, and a card beside the crosshair with the name and health of the marked one under it, in
// H9's purples as the plaque (h9_arphud.cpp). It is the implants' own client part: the server sends the plugin-registered user
// message MSScan to a game that says _msimp 1 in its userinfo (the key the implant meters register, ms/implanthud.cpp), and to no
// other, since an unknown user message drops a TS client.
#pragma once

// From CHud::Init: hooks MSScan, adds the HUD element.
void MSScanCard_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the marks go.
void MSScanCard_VidInit();
// ---- end MS scan card ---------------------------------------------------------------------------------------------------------------
