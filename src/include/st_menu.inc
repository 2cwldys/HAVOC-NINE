/*
 * st_menu.inc -- STRATEGY's menus (st_menu.amxx; docs\STRATEGY.txt 15.8): the Strategy window on the menu key and the E context menus on
 * Strategy's things. st_menu owns the screens and the wire; each plugin adds the rows of what it knows and is told when one of its rows is
 * chosen, the way Apollo RP's context menu takes the entries of other plugins.
 *
 *   THE WINDOW. Tabs ST_TAB_*, each with pages (0 the tab's first; a plugin moves the player to another page of the tab on show with
 *   st_menu_page). While a window is up st_menu asks for the rows of the tab on show (st_menu_build) at once, after every choice and twice a
 *   second, and sends only what changed. Keys 1-9 are given to the rows in order; st_menu adds Back (page > 0) or Close on 0 itself.
 *   st_menu_status is asked once a refresh: a plugin may add a status chip (st_menu_chip) or light a tab's dot (st_menu_alert).
 *   THE CONTEXT MENU. The use key on a teammate, an AI unit, a vehicle, the truck, a building, a frame, a node or open ground in a zone
 *   (ST_CTX_*): st_menu_ctx asks for its rows; st_menu_title may name it. It is the ARP context menu's message (H9Ctx), drawn by the same client.
 *   A CHOICE. Only the plugin that added the row hears of it, in st_menu_do(id, tab, page, ent, action[]): tab -1 for a context menu (ent
 *   its target), action the string the row was added with. The row is checked to be still on offer and enabled before it is told.
 *
 * Where st_menu is not loaded its natives are unbound: guard every call outside the forwards with st_menu_live() and let your native
 * filter pass the names that begin with "st_menu_" (never clear a "core missing" flag for them).
 *
 * GPLv3 (src\LICENSE-GPLV3.txt). ASCII only.
 */

#if defined _st_menu_included
	#endinput
#endif
#define _st_menu_included

// the tabs (the window shows the map first, then 0 to 2, then the commander's 3 to 7)
#define ST_TAB_LOADOUT   0
#define ST_TAB_SPAWN     1
#define ST_TAB_TEAM      2
#define ST_TAB_BUILD     3   // the commander's from here
#define ST_TAB_VEHICLES  4
#define ST_TAB_RESEARCH  5
#define ST_TAB_UNITS     6
#define ST_TAB_RAZE      7
#define ST_TAB_MAP       8   // the map (15.6): the game draws the overview, the zones and the side's things; st_menu adds the zones' rows
#define ST_TABS          9
#define ST_TAB_CMDR      3   // the first of the commander's tabs (3 to 7)

// a row's flags (the client's h9_sttab_model.h F_*; the context menu takes the first four)
#define STM_ON       1      // it can be chosen
#define STM_MORE     2      // it opens a page of choices
#define STM_RED      4      // destructive: drawn red
#define STM_GAP      8      // half a row of space above it
#define STM_CONFIRM  16     // costly or destructive: a second click confirms it (the window; a context menu's row says it in its note)
#define STM_SEL      32     // the current choice
#define STM_HEAD     64     // a section's heading (never chosen; its note at its right)

// a status chip's tone
#define STM_TONE_PLAIN   0
#define STM_TONE_GOOD    1
#define STM_TONE_WARN    2
#define STM_TONE_BAD     3
#define STM_TONE_ACCENT  4

// what a context menu is about
#define ST_CTX_PLAYER    1   // a teammate (a human, or a bot treated as a player)
#define ST_CTX_UNIT      2   // an AI unit of the side (a bot or an msscript soldier): the commander's orders
#define ST_CTX_VEHICLE   3   // a vehicle of the side, or a neutral one
#define ST_CTX_TRUCK     4   // the side's command truck
#define ST_CTX_BUILDING  5   // a finished building of the side (st_building)
#define ST_CTX_FRAME     6   // an unbuilt frame of the side
#define ST_CTX_NODE      7   // a resource node (ent 0; st_menu_ctx_node says which)
#define ST_CTX_ZONE      8   // open ground inside a zone (ent 0; st_menu_ctx_zone says which)
#define ST_CTX_NEARBY    9   // NEARBY AI: the side's own bots and soldiers near the player (st_nearby, ent 0)

// the level of an answer (st_menu_note)
#define STM_NOTE_PLAIN   0
#define STM_NOTE_REFUSED 1
#define STM_NOTE_DONE    2

/** st_menu runs on this map (its natives are bound). */
stock bool:st_menu_live()
{
	return LibraryExists("st_menu", LibType_Library) != 0;
}

/** Opens the Strategy window on a tab (-1: the one he had last, else the first) and page. 1 when his game draws it; 0 for a game without it
 * (the caller shows its own menu then) or off a Strategy map. */
native st_menu_open(id, tab = -1, page = 0);

/** His game draws the Strategy window (it said sttab_hello, and cl_h9_sttab is on). */
native bool:st_menu_has(id);

/** Adds a row to what is being built (only inside st_menu_build or st_menu_ctx): flags STM_*, a label (27 characters in the window, 23 in a
 * context menu), a note at its right (23 / 33), a help line (95, the window's only), the action string st_menu_do hands back (31), and a
 * progress 0 to 100 (-1 none; the window's only). */
native st_menu_row(flags, const label[], const note[] = "", const tip[] = "", const action[] = "", progress = -1);

/** What the row just added does, as one word on its button beside the window's list (15 characters): "Order", "Place", "Research". Without it the
 * button says what its tab does. A game older than this shows none. */
native st_menu_verb(const verb[]);

/** Inside st_menu_ctx: the context menu's heading and the line under it (st_menu has put a plain one already). */
native st_menu_title(const title[], const sub[] = "");

/** Inside st_menu_status: a status chip (at most six in all; label and value 15 characters each). */
native st_menu_chip(tone, const label[], const value[]);

/** Inside st_menu_status: lights the dot on a tab (something there wants the player: a vote, a request). */
native st_menu_alert(tab);

/** Inside st_menu_do: the tab on show goes to this page (0 its first) for the next build. */
native st_menu_page(id, page);

/** The answer line of his window or context menu: STM_NOTE_* level. Sound and colour follow the level. */
native st_menu_note(id, level, const fmt[], any:...);

/** Takes his window and context menu down (a choice that wants the world: a ghost to place, a seat taken). */
native st_menu_close(id);

/** Inside st_menu_ctx or st_menu_do for a context menu: the node (ST_CTX_NODE) or zone (ST_CTX_ZONE) handle it is about, 0 otherwise. */
native st_menu_ctx_place(id);

/** The rows of a tab and page for this player: add them with st_menu_row. Every plugin is asked; add rows only for what is yours. */
forward st_menu_build(id, tab, page);

/** The rows of a context menu about ent (kind ST_CTX_*). Every plugin is asked; add rows only for what is yours. */
forward st_menu_ctx(id, ent, kind);

/** Once a refresh of an open window: chips and tab dots. */
forward st_menu_status(id);

/** One of YOUR rows was chosen: tab -1 for a context menu, ent its target (0 for the window). */
forward st_menu_do(id, tab, page, ent, const action[]);
