// ---- H9 minimized windows: the engine's part -------------------------------------------------------------------------------------------
// h9_minimize.h is the outline, h9_minimize_calc.h the rules.

#include "hud.h"
#include "cl_util.h"
#include "h9_minimize.h"

#include <string.h>

namespace
{
h9min::Shelf s_Shelf;
H9MinOwner s_Owners[h9min::KINDS];
cvar_t* s_cvOn;

// what came up last, of each kind, for h9_minimize: when, and which one
int s_iOpened[h9min::KINDS];
char s_szOpened[h9min::KINDS][h9min::ID_LEN];
int s_iClock = 0;

void Copy(char* out, int size, const char* in)
{
	h9min::CopyText(out, size, in ? in : "");
}

// h9_minimize: the newest window that is up and not minimized
void CmdMinimize()
{
	if (!H9Min_On())
		return;
	int best = 0;
	for (int k = 1; k < h9min::KINDS; k++)
	{
		const H9MinOwner& o = s_Owners[k];
		if (!o.up || !s_iOpened[k] || !o.up(s_szOpened[k]) || s_Shelf.Has(k, s_szOpened[k]))
			continue;
		if (!best || s_iOpened[k] > s_iOpened[best])
			best = k;
	}
	if (best)
		H9Min_Minimize(best, s_szOpened[best]);
}
} // namespace

void H9Min_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_minimize", "1", FCVAR_ARCHIVE); // the "_" on ARP windows and menus, and the inventory's strip of minimized windows (0: none)
	gEngfuncs.pfnAddCommand("h9_minimize", CmdMinimize);
}

void H9Min_Register(int kind, const H9MinOwner& owner)
{
	if (kind > h9min::NONE && kind < h9min::KINDS)
		s_Owners[kind] = owner;
}

bool H9Min_On()
{
	return s_cvOn && s_cvOn->value != 0.0f;
}

void H9Min_Opened(int kind, const char* id)
{
	if (kind <= h9min::NONE || kind >= h9min::KINDS)
		return;
	s_iOpened[kind] = ++s_iClock;
	Copy(s_szOpened[kind], h9min::ID_LEN, id);
}

bool H9Min_Minimize(int kind, const char* id)
{
	if (!H9Min_On() || kind <= h9min::NONE || kind >= h9min::KINDS || !s_Owners[kind].show)
		return false;
	if (s_Owners[kind].up && !s_Owners[kind].up(id ? id : ""))
		return false; // only a window that is up is minimized
	const char* title = s_Owners[kind].title ? s_Owners[kind].title(id ? id : "") : "";
	if (!s_Shelf.Add(kind, id ? id : "", title))
		return false;
	s_Owners[kind].show(id ? id : "", false);
	return true;
}

bool H9Min_IsMinimized(int kind, const char* id)
{
	return s_Shelf.Has(kind, id ? id : "");
}

void H9Min_Gone(int kind, const char* id)
{
	s_Shelf.Remove(kind, id ? id : "");
}

void H9Min_GoneKind(int kind)
{
	s_Shelf.RemoveKind(kind);
}

void H9Min_Frame()
{
	while (!H9Min_On() && s_Shelf.n > 0)
		H9Min_Restore(0);
}

int H9Min_Count()
{
	return H9Min_On() ? s_Shelf.n : 0;
}

const char* H9Min_Title(int i)
{
	const h9min::Entry* e = s_Shelf.At(i);
	return e ? e->title : "";
}

void H9Min_Restore(int i)
{
	const h9min::Entry* e = s_Shelf.At(i);
	if (!e)
		return;
	const int kind = e->kind;
	char id[h9min::ID_LEN];
	Copy(id, sizeof(id), e->id);
	s_Shelf.Remove(kind, id);
	H9Min_Opened(kind, id);
	if (s_Owners[kind].show)
		s_Owners[kind].show(id, true);
}
