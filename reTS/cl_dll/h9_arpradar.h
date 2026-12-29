// ---- H9 radar of Roleplay and Adventure (h9_arpradar.cpp, docs\ARP_RADAR.txt) ---------------------------------------------------------------
#pragma once

void H9ArpRadar_Init();
void H9ArpRadar_VidInit();
// This game draws it: the panels are on in the new look, and h9_arp_radar is not 0. The server reads it from _h9arpvgui (h9_vgui.cpp).
bool H9ArpRadar_Wanted();
// How far the weapon bar stands to the right (pixels): beside the radar while that is in its own corner, else 0
int H9ArpRadar_BarShift();
// Where a panel at the left from x0 to x1 may begin under it, 0 when the radar is not over it
int H9ArpRadar_Under(int x0, int x1);
