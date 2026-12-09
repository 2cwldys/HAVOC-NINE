// H9: a ship flies to another server, and this game follows it (h9_travel.cpp).
#pragma once

void H9Travel_Init();    // from CHud::Init: cl_h9_shiptravel, the message H9Go
void H9Travel_VidInit(); // from CHud::VidInit: another map, nothing is waited for
void H9Travel_Frame();   // from HUD_Frame: havoc9.org's list has come in, or it has not
