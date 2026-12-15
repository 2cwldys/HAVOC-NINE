// ---- H9 Spice rage (Apollo RP's drug Spice, docs/ARP_MINING.txt) -----------------------------------------------------------------------
// The red rage haze over the screen of a player on Spice, which builds in, holds while the dose lasts and fades out at its end, and the short
// red flicker of the withdrawal an addiction brings. The server's message H9Rage drives it; the userinfo key _h9rage 1 tells the server that
// this game reads the message (a game without it is sent a ScreenFade instead). The rules are h9_rage_calc.h.
//
// cl_h9_rage (saved) turns it down or off; cl_h9_rage_test <seconds> runs a dose with no server, cl_h9_rage_test fit a flicker.
#pragma once

// From CHud::Init: the cvars, the test command and H9Rage.
void H9Rage_Init();
// From CHud::VidInit: nothing carries over to the next map.
void H9Rage_VidInit();
// From CHud::Redraw, under the HUD's elements: the haze and the flicker.
void H9Rage_DrawScreen();
// ---- end H9 Spice rage ---------------------------------------------------------------------------------------------------------------
