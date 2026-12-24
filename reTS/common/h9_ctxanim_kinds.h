// H9: the contextual animations (a hand that does something because of what the player is doing), as both libraries know
// them. cl_dll/h9_ctxanim_table.h says what each looks and sounds like; docs/CONTEXT_ANIMATIONS.txt how to add one.
#pragma once

enum
{
	H9CA_NONE = 0,
	H9CA_WRIST, // the left wrist up like a watch, a glow on it: an Apollo RP window or menu is open
	H9CA_THROW, // the left hand up with a grenade and tossing it: the key J's quick throw, in the thrower's own view only (cl_dll/h9_quickthrow.cpp)
	H9CA_SHOVE, // both hands pushed out and back: a shove (h9_shovemod). Never a state: the plugin's event events/h9_shove.sc starts it on
	            // every game that sees the shover (cl_dll/h9_ctxanim.cpp, H9CtxAnim_Shove), so no game library sends or plays it
	H9CA_PRESS, // one hand pushed out a little and back: a lift button or a door used (h9_shovemod), the same event as the shove
	H9CA_COUNT  // 7 at most: the number travels in a player's playerclass, 4 bits of delta.lst, and the blade's are 8 to 15
};

// The katana's directional fight (h9_blade.h): a blade raised for a cut or held as a guard, four directions each, in the order of its
// DIR_*. These travel in playerclass too, on every map and whatever h9_anim says; they are no kinds of the table.
enum
{
	H9CA_BLADE_RAISE = 8,
	H9CA_BLADE_GUARD = 12,
	H9CA_BLADE_END = 16
};

// What the game library lets a game ask for itself with the command "h9anim <number>"; any other only the server starts.
inline bool H9CA_ClientMayAsk(int kind)
{
	return kind == H9CA_WRIST;
}

// The physinfo key h9an, what the server tells each player's own game. Without the key the server has no animations.
#define H9CA_KEY "h9an"
#define H9CA_ON 1      // the server shows them
#define H9CA_BLOCKED 2 // not now: a Mech, dead, watching, driving, held, in a stunt, just hit
#define H9CA_MENU 4    // the menu on his screen is Apollo RP's
#define H9CA_SHIFT 4   // from this bit up: the animation the server started for him, H9CA_NONE for none
