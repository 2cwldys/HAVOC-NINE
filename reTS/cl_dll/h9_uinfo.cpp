// ---- H9: the one-flag userinfo keys, one by one or packed in _h9f ----------------------------------------------------------------------
// dlls\h9_uinfo.h has the list and the format; docs\H9_USERINFO_FLAGS.txt is the account. Each module keeps its key as a plain cvar of the
// key's name (_h9corpse, _msabil, ...: no FCVAR_USERINFO any more) and sets it as before; this file puts them in the userinfo:
//  - one by one, as before, until the server says it reads the packed key ("h9_uinfo 1", which mp.dll stuffs at the first HUD init of
//    a map to a game that sends _h9rel): every server, an old one and its plugins included, gets what it always got;
//  - then as ONE key, _h9f ("1,1,,1,..."), set before the single keys are taken out, so a reader always finds one of the two.
// The packed form is for that server only: when the game is no longer connected to it (another server, the menu) the keys go back to
// one by one. cl_h9_uinfo_pack 0 keeps them one by one everywhere.

#include "hud.h"
#include "cl_util.h"
#include "net_api.h"
#include "../dlls/h9_uinfo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
bool s_bInited = false;
bool s_bPacked = false;		 // this server said "h9_uinfo 1"
char s_szPackedFor[64] = ""; // its address then
double s_flNextSync = 0.0;
cvar_t* s_cvPack = nullptr; // cl_h9_uinfo_pack

const int PACKED_MAX = 120; // what a userinfo value may hold is 127; a longer packing stays one key per flag

// The server's address while connected, else "".
const char* Address()
{
	static char s_szAddr[64];
	s_szAddr[0] = '\0';
	if (!gEngfuncs.pNetAPI)
		return s_szAddr;
	net_status_t st;
	memset(&st, 0, sizeof(st));
	gEngfuncs.pNetAPI->Status(&st);
	if (!st.connected)
		return s_szAddr;
	const char* a = gEngfuncs.pNetAPI->AdrToString(&st.remote_address);
	if (a)
		snprintf(s_szAddr, sizeof(s_szAddr), "%s", a);
	return s_szAddr;
}

// The module's value of flag i (its cvar), with only letters and digits kept and at most H9UINFO_MAXVALUE of them.
void Value(int i, char* out, size_t size)
{
	out[0] = '\0';
	const char* v = gEngfuncs.pfnGetCvarString(H9UINFO_KEYS[i]);
	if (!v)
		return;
	size_t n = 0;
	for (; *v && n + 1 < size && n < H9UINFO_MAXVALUE; v++)
		if ((*v >= '0' && *v <= '9') || (*v >= 'a' && *v <= 'z') || (*v >= 'A' && *v <= 'Z'))
			out[n++] = *v;
	out[n] = '\0';
}

const char* Have(const char* key)
{
	const char* v = gEngfuncs.LocalPlayerInfo_ValueForKey(key);
	return v ? v : "";
}

void Set(const char* key, const char* value)
{
	if (0 != strcmp(Have(key), value))
		gEngfuncs.PlayerInfo_SetValueForKey(key, value);
}

// _h9f for the flags as they are now; false when it would not fit one userinfo value.
bool Pack(char* out, size_t size)
{
	size_t n = 0;
	out[0] = '\0';
	for (int i = 0; i < H9UINFO_COUNT; i++)
	{
		char v[H9UINFO_MAXVALUE + 1];
		Value(i, v, sizeof(v));
		const size_t need = (i ? 1 : 0) + strlen(v);
		if (n + need + 1 > size)
			return false;
		if (i)
			out[n++] = ',';
		memcpy(out + n, v, strlen(v));
		n += strlen(v);
		out[n] = '\0';
	}
	while (n > 0 && out[n - 1] == ',') // the empty fields at the end say nothing
		out[--n] = '\0';
	return (int)n <= PACKED_MAX;
}

void Sync()
{
	char packed[H9UINFO_COUNT * (H9UINFO_MAXVALUE + 1) + 1];
	const bool pack = s_bPacked && s_cvPack && s_cvPack->value != 0.0f && Pack(packed, sizeof(packed));
	if (pack)
	{
		Set(H9UINFO_KEY, packed); // first: the server reads _h9f as soon as it is there
		for (int i = 0; i < H9UINFO_COUNT; i++)
			Set(H9UINFO_KEYS[i], "");
		return;
	}
	for (int i = 0; i < H9UINFO_COUNT; i++)
	{
		char v[H9UINFO_MAXVALUE + 1];
		Value(i, v, sizeof(v));
		Set(H9UINFO_KEYS[i], v);
	}
	Set(H9UINFO_KEY, ""); // last, for the same reason
}

// h9_uinfo <protocol>: the server reads _h9f (mp.dll, dlls\h9_uinfo.h H9UInfo_Announce)
void CmdAnnounce()
{
	if (atoi(gEngfuncs.Cmd_Argv(1)) < H9UINFO_PROTOCOL)
		return;
	const char* a = Address();
	if (!a[0])
		return;
	s_bPacked = true;
	snprintf(s_szPackedFor, sizeof(s_szPackedFor), "%s", a);
	Sync();
}
} // namespace

// After every module's Init: their flag cvars exist, so the keys go into the userinfo before any connect packet is made.
void H9UInfo_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvPack = CVAR_CREATE("cl_h9_uinfo_pack", "1", FCVAR_ARCHIVE); // 1: H9's one-flag userinfo keys go as one key (_h9f) to a server that reads it; 0: always one by one
	CVAR_CREATE(H9UINFO_KEY, "", 0); // a plain cvar of the key's name, so that config.cfg never keeps _h9f as a setinfo line
	gEngfuncs.pfnAddCommand("h9_uinfo", CmdAnnounce);
	Sync();
}

// Four times a second, at the menu as well: a flag a module changed, and the packed form only while connected to the server that asked.
void H9UInfo_Frame()
{
	if (!s_bInited)
		return;
	const double now = gEngfuncs.GetAbsoluteTime();
	if (now < s_flNextSync && now > s_flNextSync - 1.0)
		return;
	s_flNextSync = now + 0.25;
	if (s_bPacked && 0 != strcmp(Address(), s_szPackedFor))
		s_bPacked = false;
	Sync();
}
