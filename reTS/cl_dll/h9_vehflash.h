// ---- H9 Strategy: the flash at a vehicle gun's muzzle --------------------------------------------------------------------------------------
// Every gun of a vehicle that fires sends H9VehFire (dlls/h9_vehicle.cpp SendFire); this draws the flash at the barrel's end as the barrel is
// drawn here, moving with it: fire ahead and out of both sides of the brake, the light on what is near, then the smoke. In both renderers.
// cl_h9_veh_flash 0: none. docs\STRATEGY.txt 8.1.
#pragma once

void H9VehFlash_Init(); // cl_h9_veh_flash, H9VehFire
void H9VehFlash_VidInit();
void H9VehFlash_Draw(); // from HUD_DrawTransparentTriangles
