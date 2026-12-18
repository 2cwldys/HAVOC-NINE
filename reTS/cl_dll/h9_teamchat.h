// ---- H9 team chat window ------------------------------------------------------------------------------------------------------------------
// say_team in a window of its own (docs\STRATEGY.txt 15.4): a copy of Apollo RP's OOC panel (h9_arphud.cpp, the third HUD's fixed frame:
// the same art, size cvars, wrapping and "(x3)"), titled "[TEAM]". Global chat is shown in it too, "[ALL]" before it, each name in its
// team's colour, while cl_h9_teamchat_global is 1. The say_team key (messagemode2) types in it while it is shown, and Enter sends say_team.
//
// It is shown only where the server has said the mode is Strategy on an h9_st_ map (cl_h9_teamchat 1, as shipped); cl_h9_teamchat 2 also
// shows it in other team modes, and 0 never. Where it is not shown the chat is exactly as it always was. ARP's own OOC window is untouched.
// h9_strategy_calc.h has the parsing, the routes and the rows, tested without the game (tests\strategy_test.cpp).
#pragma once

// From CHud::Init: cl_h9_teamchat, cl_h9_teamchat_global, and the HUD element that places the window.
void H9TeamChat_Init();

// From CHudSayText::SayTextPrint, after the console has the line: true when the line went to the window and is not to be shown in the chat
// area as well.
bool H9TeamChat_Take(const char* text, int clientIndex);

// From TeamFortressViewport::KeyInput: true when the window took the key (the game does not see it). The say_team key starts typing while
// the window is shown; while typing it takes every key pressed (Escape cancels, Enter sends), and lets every release through.
bool H9TeamChat_KeyInput(bool down, int keynum, const char* binding);
