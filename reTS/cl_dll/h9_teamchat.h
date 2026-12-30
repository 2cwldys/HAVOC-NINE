// ---- H9 team chat window ------------------------------------------------------------------------------------------------------------------
// say_team in a window of its own (docs\STRATEGY.txt 15.4): a copy of Apollo RP's OOC panel (h9_arphud.cpp, the third HUD's fixed frame:
// the same art, size cvars, wrapping and "(x3)"), titled "[TEAM]". Global chat is shown in it too, "[ALL]" before it, each name in its
// team's colour, while cl_h9_teamchat_global is 1. The say_team key (messagemode2) types in it while it is shown, and Enter sends say_team.
//
// It is in use only where the server has said the mode is Strategy on an h9_st_ map (cl_h9_teamchat 1, as shipped); cl_h9_teamchat 2 also
// uses it in other team modes, and 0 never. In use, it is on the screen only while the player types in it and for 10 seconds after a line
// comes into it (h9st::WindowShown), as the chat area's lines fade. Where it is not shown the chat is exactly as it always was. ARP's own OOC window is untouched.
// h9_strategy_calc.h has the parsing, the routes and the rows, tested without the game (tests\strategy_test.cpp).
// On a Strategy map with the command UI on (cl_h9_st_ui 1) it is drawn in the UI v2 look (h9_teamchat_v2.h, tests\render_teamchat_v2.cpp):
// the newest four lines on plates above the vitals while reading, a console while typing (the ALL | TEAM switch on TAB, the scrollback on
// PGUP / PGDN, the input); there the say key types to everyone as well.
#pragma once

// From CHud::Init: cl_h9_teamchat, cl_h9_teamchat_global, and the HUD element that places the window.
void H9TeamChat_Init();
void H9TeamChat_VidInit(); // from CHud::VidInit: the last map is forgotten

// From CHudSayText::SayTextPrint, after the console has the line: true when the line went to the window and is not to be shown in the chat
// area as well.
bool H9TeamChat_Take(const char* text, int clientIndex);

// The sound of a chat line, once a line: on a Strategy map the ping (sound/arp/ooc.wav, cl_h9_st_chatsound; the server's st_chat_sound), team
// chat a little higher than global; elsewhere, for the server's own lines and with the ping off the game's own misc/talk.wav.
void H9TeamChat_Sound(const char* text, int clientIndex);

// From TeamFortressViewport::KeyInput: true when the window took the key (the game does not see it). The say_team key starts typing while
// the window is shown (in the UI v2 look the say key too, to everyone); while typing it takes every key pressed (Escape cancels, Enter
// sends; in the UI v2 look TAB switches the channel and PGUP / PGDN and the wheel scroll), and lets every release through.
bool H9TeamChat_KeyInput(bool down, int keynum, const char* binding);

// The window's box on the screen this frame, for other panels to keep clear of it; false while it is not drawn.
bool H9TeamChat_Rect(int& x, int& y, int& w, int& h);
