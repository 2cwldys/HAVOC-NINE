// ---- MS smart lock ------------------------------------------------------------------------------------------------------------------
// The Smart Link (an implant of msscript's, plugin/smartlink.cpp) locks the monsters round the crosshair while a smart gun is in hand.
// This draws a bracket on each: one growing in while a lock builds, a solid numbered one once it is locked, through walls. It is the
// implants' own client part: the server sends the plugin-registered user message MSSmart to a game that says _msimp 1 in its userinfo
// (the key the implant meters register, ms/implanthud.cpp), and to no other, since an unknown user message drops a TS client. The
// message handler also hands the locks to the fire core (H9Smart_SetClientLocks, h9_smartlink_client.h), which bends the shooter's own
// predicted shots as the server bends them.
#pragma once

// From CHud::Init: hooks MSSmart, adds the HUD element.
void MSSmartLock_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the locks go.
void MSSmartLock_VidInit();
// ---- end MS smart lock ---------------------------------------------------------------------------------------------------------------
