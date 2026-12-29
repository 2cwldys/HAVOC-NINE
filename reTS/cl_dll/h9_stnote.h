// ---- H9 Strategy notices ---------------------------------------------------------------------------------------------------------------------
// Strategy's notices as toasts (docs\STRATEGY.txt 15.10): the user message H9StNote, sent by ts_strategy.amxx's native st_notify to a game
// whose userinfo says _h9stn 1, becomes a small panel under the radar at the right (an icon, a title, a line of detail, the side's colour, a
// priority with its own sound), and a line of the history the player opens again with st_notices or the Strategy window's NOTICES. The same
// thing again merges into the toast on show ("x3"); a burst goes into one "more" toast. h9_stnote_calc.h is the feed and the place on the
// screen, h9_stnote_draw.h the drawing (tests\stnote_test.cpp, tests\render_stnote.cpp); this file is the engine's part. Off a Strategy map
// nothing here draws or plays.
#pragma once

// From CHud::Init (after H9StTab_Init): hooks H9StNote, registers cl_h9_st_notices, cl_h9_st_notices_sound, cl_h9_st_notices_max, the
// userinfo key _h9stn and the commands st_notices, cl_h9_st_notices_demo and cl_h9_st_notices_state, adds the HUD element.
void H9StNote_Init();

// The side's last status (h9note::Status::Shown says whether it still holds), and a live line that shows (h9_stnote_calc.h), or null.
namespace h9note { struct Status; struct Live; struct Sides; }
const h9note::Status& H9StNote_Status();
const h9note::Live* H9StNote_Live(int slot);
const h9note::Live* H9StNote_LiveShown(int slot); // the same with the moment it fades in
// Both sides, for the team select window (h9note::Sides::have false until the server has said).
const h9note::Sides& H9StNote_Sides();

// What he is to do next (h9_stgoal_v2.h, docs\STRATEGY.txt 15.11), kind 0 while the server names nothing.
namespace h9goal { struct Goal; }
const h9goal::Goal& H9StGoal_Get();
// His squad and its leader's order (h9_strategy_calc.h, docs\STRATEGY.txt 14.17), as the server said last: Squad::Shown says whether it holds.
namespace h9st { struct Squad; }
const h9st::Squad& H9StSquad_Get();
// The distance to it in units, -1 where it has no place; at: where it is now (a man or a vehicle in sight is followed).
float H9StGoal_Dist(float* at);
// Whether the kill feed or the notices stood over that place of the screen in the last frame; left: their left edge.
bool H9StNote_Covers(int x, int y, int half, int& left);
// cl_h9_st_simple: he is a plain soldier whose server names goals, so what only a commander needs stays off his screen.
bool H9StGoal_Simple();

// The Strategy window's part (h9_sttab.cpp). Each frame the window is drawn: its panel, its body (the rows and the detail pane) and its line at
// the bottom. The notices keep their toasts clear of the panel, draw a NOTICES button at the right of the line, and over the body the history
// while it is open.
int H9StNote_TabletRoom(int lineH); // the width its button takes at the right of a bottom line that high (0: no notices)
void H9StNote_InTablet(int px, int py, int pw, int ph, int bx, int by, int bw, int bh, int lx, int ly, int lw, int lh);

// A left click on the window: true when the notices took it (the NOTICES button; anywhere on the body while the history is open).
bool H9StNote_TabClick(int mx, int my);

// A key while the window is up: N opens or closes the history; while it is open ESC closes it, the arrows and the wheel scroll it, and the
// number keys and Enter do nothing (the rows under it are hidden). True when it took the key.
bool H9StNote_TabKey(bool down, int keynum);
// The router (docs\STRATEGY.txt 15.10b): on a Strategy map with cl_h9_st_notices 1, a plugin's chat line (TextMsg HUD_PRINTTALK; a
// player's own chat is SayText and never comes here) or centre line (centre true) becomes a notice. True when it was taken (the caller then
// prints nothing). From CHudTextMessage::MsgFunc_TextMsg.
bool H9StNote_TextMsg(bool centre, const char* text);

// The same for a HUD text (set_hudmessage, the engine's TE_TEXTMESSAGE): drawn as an H9 panel at its place for its time. True when taken.
// From CHudMessage::MessageAdd.
bool H9StNote_HudText(const char* name, float x, float y, int r, int g, int b, float fadein, float hold, float fadeout, const char* text);
// The same for a SayText line that is not a player's own chat (client_print_color, a server's say, a plugin's coloured line): a player's
// line ("\x02<his name>: ..." from his own index) is never taken. From CHudSayText::MsgFunc_SayText.
bool H9StNote_SayText(const char* text, int clientIndex);

// The kill feed (15.10d): true while the notices draw it (a Strategy map, cl_h9_st_notices 1): CHudDeathNotice draws nothing then. Each
// DeathMsg comes in with the names, the teams (1, 2; 0 none), the weapon's name and the flags (h9_stnote_calc.h KF_*).
bool H9StNote_KillFeed();
// An AI soldier the player killed ("a Wasteland Defender"), as a row of the feed: false where the feed is not drawn.
bool H9StNote_KilledAI(const char* name);
void H9StNote_Kill(const char* killer, int killerTeam, const char* victim, int victimTeam, const char* weapon, int flags);
// TS's own notices (TSMessage, already localised: a headshot, a blade kill) as notices on a Strategy map. From CHudTSMessage::MsgFunc_TSMessage.
bool H9StNote_TSMessage(const char* text);
// ---- end H9 Strategy notices -----------------------------------------------------------------------------------------------------------------
