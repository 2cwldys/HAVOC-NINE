// ---- MS event log -----------------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) the game tells the player what happens to them: the blows
// they deal and take, what they pick up, the skills they raise, the strike's objectives. This draws those lines at the bottom left,
// above the health box and the shield bar, in TS's own strips (the weapon box's look): the newest at the bottom, each fading out
// after a few seconds. The chat moves up over it while it shows (saytext.cpp asks MSEventLog_Top).
//
// The server (msscript's eventlog.cpp) sends the plugin-registered user message MSLog only to a game that says it reads it in the
// userinfo key _mslog (the protocol, 1): an unknown user message drops a TS client. A game without the key gets the same lines as
// chat and in the middle of the screen, as before.
#pragma once

// From CHud::Init: hooks MSLog, registers _mslog, adds the HUD element.
void MSEventLog_Init();
// From CHud::VidInit, by name (the elements that register through AddHudElem are not walked there): a map starts, the log empties.
void MSEventLog_VidInit();
// The y of the panel's top as last drawn (this frame or the last), or the screen's height when it shows nothing: the chat stands above.
int MSEventLog_Top();
// A chat line of the server's own (TextMsg): true when it was one of Apollo RP's to this player ("[ARP] ...") and went into the log
// without that mark; the caller prints it as chat otherwise. cl_h9_arpfeed 0: never
bool MSEventLog_ArpLine(const char* text);
// A line of this game's own, in the log's blue (the weather's, h9_weather.cpp).
void MSEventLog_Line(const char* text);

// HUD_Key_Event (input.cpp): PgUp and PgDn look back through the log and forward again (cl_h9_log_keys). True: the key is the log's
bool MSEventLog_Key(int down, int keynum);
// ---- end MS event log ------------------------------------------------------------------------------------------------------------
