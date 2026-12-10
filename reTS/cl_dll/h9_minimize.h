// ---- H9 minimized windows ------------------------------------------------------------------------------------------------------------
// An ARP window that the server opened can be minimized: an ARP menu by the "_" in its title (the mouse works on it while the cursor is
// up), the faction, bank and rank windows by the "_" beside their X, and the newest of them by the command h9_minimize (unbound; Options,
// Controls: "Minimize the newest ARP window"). A minimized window is hidden while its server still has it open; a menu's number keys go back
// to the weapons. The inventory window shows a strip of the minimized windows, one button each with its title; a press restores it where it
// was. The server closing one (its time ran out, it was answered elsewhere, another took its place) takes it off the strip.
// cl_h9_minimize 0: no "_", no strip, nothing minimized. h9_minimize_calc.h holds the rules (tests\minimize_test.cpp).
#pragma once

#include "h9_minimize_calc.h"

// A kind's owner: hides its window (shown false) or shows it again where it was (true); whether it is up now, for h9_minimize; its title.
struct H9MinOwner
{
	void (*show)(const char* id, bool shown);
	bool (*up)(const char* id);
	const char* (*title)(const char* id);
};

// From CHud::Init: cl_h9_minimize and the command h9_minimize.
void H9Min_Init();

// Each kind's owner, once, from its own Init.
void H9Min_Register(int kind, const H9MinOwner& owner);

// cl_h9_minimize is not 0.
bool H9Min_On();

// A window of that kind came up, or was shown again: it is the newest for h9_minimize. id: a server panel's, "" for the others.
void H9Min_Opened(int kind, const char* id);

// It is minimized (its "_", or h9_minimize): its owner hides it. False with cl_h9_minimize 0 or a full strip: it stays as it is.
bool H9Min_Minimize(int kind, const char* id);

bool H9Min_IsMinimized(int kind, const char* id);

// Its server closed it: off the strip. A new window of the kind took its place: whatever of it was minimized is off.
void H9Min_Gone(int kind, const char* id);
void H9Min_GoneKind(int kind);

// Every frame (h9_vgui.cpp): with cl_h9_minimize 0 whatever is minimized is shown again.
void H9Min_Frame();

// The strip, for the inventory window: how many there are, the title of one, and a press on one, which restores it.
int H9Min_Count();
const char* H9Min_Title(int i);
void H9Min_Restore(int i);
// ---- end H9 minimized windows --------------------------------------------------------------------------------------------------------
