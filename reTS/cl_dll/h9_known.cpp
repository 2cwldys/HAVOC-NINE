// ---- H9: who is a stranger to the player in Apollo RP -----------------------------------------------------------------------------------------
// With arp_h9_greet 1 nobody knows the name of a character he has not greeted (the plugin ARP_H9Greet; docs/ARP_GREET.txt). The server's own texts say
// "Stranger" already; the names this library writes itself come from the engine's list of players, so the server says which of them he does not know: the
// message H9Known, 16 bytes, bit (n - 1) set while player n is a stranger. Asked by the voice labels, the chat bubbles' heading, the chat's name colour and
// the inventory's list of who is near. The scoreboard and the kill feed keep the names.
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "h9_known.h"

#include <string.h>

namespace
{
constexpr int BYTES = 16;
unsigned char s_mask[BYTES];

int __MsgFunc_H9Known(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	unsigned char mask[BYTES];
	for (unsigned char& b : mask)
		b = (unsigned char)READ_BYTE();
	if (READ_OK())
		memcpy(s_mask, mask, sizeof(s_mask));
	return 1;
}
} // namespace

void H9Known_Init()
{
	gEngfuncs.pfnHookUserMsg("H9Known", __MsgFunc_H9Known);
}

void H9Known_VidInit()
{
	memset(s_mask, 0, sizeof(s_mask));
}

bool H9Known_Stranger(int player)
{
	const int n = player - 1;
	return n >= 0 && n < BYTES * 8 && 0 != (s_mask[n >> 3] & (1 << (n & 7)));
}

const char* H9Known_Name(int player, const char* name)
{
	return H9Known_Stranger(player) ? "Stranger" : name ? name : "";
}
