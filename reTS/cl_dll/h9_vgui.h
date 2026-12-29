// ---- H9 VGUI ---------------------------------------------------------------------------------
// Panels a server plugin draws on an H9 player's screen: the VGUI twin of an AMX Mod X text menu
// (MENU), what a hudmessage says (NOTICE), a notice that stays and counts its own clock down
// (STATUS), and a layout of labels, images, buttons and progress bars (PANEL). One
// plugin-registered user message, H9Vgui, carries them; the client says it can draw them with the
// userinfo key _h9vgui (the protocol version), and the player's cl_h9_vgui 0 refuses them all.
// docs\H9_VGUI.txt is the design and the plugin author's guide.
//
// A server is untrusted here: every limit below is the client's own, whatever a message says. A
// panel never takes the cursor or the keyboard; its number keys come through the slot commands,
// and ESC closes the newest one.
#pragma once

#define H9V_PROTOCOL 12 // 12: reads H9Craft and draws the crafting bench beside the inventory (h9_arpinv*.h); 11: reads H9FacWin and draws the faction window (h9_faction*.h); 10: reads H9Ctx and draws the context menu of the use key on a player (h9_arpctx*.h; it comes with 6 to 9); 9: reads H9Search op 5 (MONEY) and offers to take money from the player searched; 8: reads H9Search, the window that searches a handcuffed player (h9_arpinv_*.h); 7: draws the credit sign Apollo RP shows for money (arp_h9_credits): the byte 0xA2 in a panel or HUD-font text, U+00A2 as UTF-8 in console, chat and centre text (6: reads H9Inv and H9Trade, Apollo RP's inventory and exchange windows; 5: H9Look, the aim plaque and the aim names; 4: H9Buy, the loadout rework's buy window; 3: MARK; 2: STATUS)
#define H9V_PROTOCOL_NO_INVENTORY 5 // what a game says when cl_h9_arpinv or cl_h9_arpvgui is 0: it keeps the text inventory
#define H9V_PROTOCOL_NO_FACTION 10  // what a game says when cl_h9_factionwin is 0: /faction is the text menu
#define H9V_PROTOCOL_NO_CTXMENU 9   // what a game says when cl_h9_ctxmenu is 0: the use key on a player is what it was

// Limits (docs\H9_VGUI.txt, 4d).
#define H9V_ID_LEN 24       // an id: 1-23 characters of a-z 0-9 . _ -
#define H9V_MAX_MENUS 8     // menu definitions kept at once
#define H9V_MAX_ROWS 16     // rows a menu
#define H9V_ROW_TEXT 32     // a row's label or detail, 31 characters
#define H9V_TITLE_LEN 64    // a menu's title or footer, 63 characters
#define H9V_MAX_NOTICES 6   // notices on screen at once
#define H9V_NOTICE_LEN 164  // a notice's text, 160 characters
#define H9V_MAX_PANELS 8    // server panels open at once
#define H9V_MAX_CTRLS 48    // controls a panel
#define H9V_CTRL_TEXT 128   // a control's text, 127 characters
#define H9V_MAX_MSG 192     // bytes an H9Vgui message may have
#define H9V_MAX_RATE 64     // H9Vgui messages read a second
#define H9V_MAX_MARKS 32    // marks at once: slots 1-32
#define H9V_MARK_TEXT 8     // a mark's label, 7 characters
#define H9V_MARK_LIFE 30.0f // seconds a mark stays when nothing refreshes it

// Ops: the first byte of every H9Vgui message.
enum
{
	H9V_OP_MENU = 1,
	H9V_OP_ROWS = 2,
	H9V_OP_TWIN = 3,
	H9V_OP_PANEL = 10,
	H9V_OP_CTRL = 11,
	H9V_OP_SET = 12,
	H9V_OP_SHOW = 13,
	H9V_OP_HIDE = 14,
	H9V_OP_CLOSE = 15,
	H9V_OP_COMMIT = 16,
	H9V_OP_NOTICE = 20,
	H9V_OP_STATUS = 21,
	H9V_OP_MARK = 22
};

// Anchors, relative to the safe area (docs\H9_VGUI.txt, 4c).
enum
{
	H9V_TL = 0,
	H9V_T,
	H9V_TR,
	H9V_L,
	H9V_C,
	H9V_R,
	H9V_BL,
	H9V_B,
	H9V_BR
};

// Row flags (ROWS).
#define H9V_ROW_DIM 1  // drawn dim, still pressable
#define H9V_ROW_RED 2  // drawn red
#define H9V_ROW_GAP 4  // a blank half row above it
#define H9V_ROW_HOT 8  // highlighted
#define H9V_ROW_OFF 16 // drawn dim, not pressable

// Menu and notice styles.
enum
{
	H9V_STYLE_PANEL = 0, // MENU: the tsm_panel art
	H9V_STYLE_BANNER,    // MENU: the tsm_banner art
	H9V_STYLE_PLAIN      // MENU: no art
};
enum
{
	H9V_NOTICE_TEXT = 0, // plain scheme text
	H9V_NOTICE_BANNER,   // on the tsm_banner art
	H9V_NOTICE_FLASH,    // large text, no art
	H9V_NOTICE_BAR       // on the tsm_banner art, with a progress bar
};

// Control types (CTRL). A text entry (5) is not drawn by this client.
enum
{
	H9V_CTRL_LABEL = 1,
	H9V_CTRL_IMAGE,
	H9V_CTRL_BUTTON,
	H9V_CTRL_PROGRESS
};

// Fonts (CTRL): the textscheme schemes they are drawn in.
enum
{
	H9V_FONT_TEXT = 0, // Primary Button Text
	H9V_FONT_TITLE,    // Primary Button Text, in the title colour
	H9V_FONT_DETAIL,   // Briefing Text
	H9V_FONT_FLASH     // Title Font
};

struct H9MenuRow
{
	int key; // 1-10 (10 is the 0 key), 0 for a row without a key
	int flags;
	char label[H9V_ROW_TEXT];
	char detail[H9V_ROW_TEXT];
};

struct H9MenuDef
{
	bool used;
	char id[H9V_ID_LEN];
	int keys; // bit 0 = key 1 ... bit 9 = key 0
	int time;
	int style;
	int flags;
	char title[H9V_TITLE_LEN];
	char footer[H9V_TITLE_LEN];
	H9MenuRow rows[H9V_MAX_ROWS];
	int numRows;
	float stamp; // when it was last defined, for reuse of the oldest slot
};

#include "h9_notice_lines.h" // a notice's lines may carry colours of their own

struct H9NoticeDef
{
	bool used;
	char slot[H9V_ID_LEN];
	int style;
	int anchor;
	int y; // thousandths of the screen height, with H9V_C; else unused
	int r, g, b;
	float hold, fade;
	int value; // 0-1000 for a bar, -1 for none
	char text[H9V_NOTICE_LEN]; // a status's {t} (m:ss) and {s} (seconds) are its clock
	float start;
	float shown; // when this slot began to show: the notice comes up from then; one that replaces a showing notice keeps it
	bool status; // a STATUS: stays until its slot is replaced or cleared, stacks first
	int clock;   // a status's clock in seconds at start, -1 for none
	H9LineColours lines; // the colours of its first lines, after the text of its message; count 0 for none
};

struct H9CtrlDef
{
	bool used;
	int type;
	int anchor;
	int x, y, w, h;
	int font;
	int align; // 0 left, 1 centre, 2 right
	int r, g, b, a; // a 0: the scheme's colour
	int flags;      // 1 hidden, 2 disabled
	int key;        // 0, or the number key 1-10 that presses it
	int value;      // a progress bar's 0-1000
	char text[H9V_CTRL_TEXT];
};

struct H9PanelDef
{
	bool used;
	char id[H9V_ID_LEN];
	int flags;
	int anchor;
	int x, y, w, h;
	char art[H9V_CTRL_TEXT];
	int timeout;
	H9CtrlDef ctrls[H9V_MAX_CTRLS + 1]; // by control number, 1-48
};

// From CHud::Init: hooks H9Vgui, registers cl_h9_vgui, cl_h9_vgui_scale, cl_h9_vgui_top and the
// _h9vgui userinfo key, and adds the HUD element that keeps the panels in step every frame.
void H9Vgui_Init();
// Also from CHud::Init, after the Strategy screens: the HUD element that draws the panels in the UI v2 look, over those screens.
void H9Vgui_InitV2();

// From CHudMenu::MsgFunc_ShowMenu, once a menu's text has arrived whole: true when an H9 MENU
// stands for it (a TWIN came just before it with the same keys and the CRC of this text), and
// CHudMenu then draws no text. Any other menu ends the panel that stood for the last one.
// A server's text menu with no panel of its own, shown as one in the UI v2 look on a Strategy map (h9_vgui.cpp); the text as the client words it.
void H9Vgui_MenuText(int keys, const char* text);
bool H9Vgui_MenuArrived(int keys, const char* text);

// From CHudMenu whenever its menu goes away: a menu with no keys, its time running out, a choice.
void H9Vgui_MenuGone();

// From CHudMenu::Draw: true while a panel stands for the text menu.
bool H9Vgui_MenuSkinned();
// The server's menu now up, when it is the one with this id; else null.
const H9MenuDef* H9Vgui_Menu(const char* id);
// The text of the notice in this slot while there is one, else null.
const char* H9Vgui_NoticeText(const char* slot);
// H9: the menu shown asked for the mouse (an ARP salesman's, h9vgui_menu_mouse) and the player lets it (cl_h9_npc_cursor, cl_h9_vgui_mouse)
bool H9Vgui_MenuWantsCursor();
// ... or did a moment ago: the cursor's owner (TeamFortressViewport::UpdateCursorState) keeps the cursor up while this is true
bool H9Vgui_WantsCursor();

// Where that panel lies on the screen; false while none stands for the menu.
bool H9Vgui_MenuWindow(int& x, int& y, int& w, int& h);

// From TeamFortressViewport::KeyInput: ESC closes the newest server panel; true when it did, and
// the key goes no further.
bool H9Vgui_KeyInput(bool down, int keynum);

// From IN_MouseEvent while the cursor is up, before the windows that take the buttons: a press on a tab of a minimized window at the top of
// the screen restores it, one on the "_" of the menu panel minimizes the menu, one on its "^" rolls it up or down, and one on the "^" of an
// ARP HUD panel rolls that panel up or down (h9_minimize.h, h9_arphud.h). True when it took the press.
bool H9Vgui_MinClick(int buttons);

// h9_minimize_all and h9_restore_all (h9_minimize.cpp): every server panel that is a window goes to its tab; every rolled-up one is rolled down.
void H9Vgui_MinimizeAll();
void H9Vgui_RollDownAll();

// From the slot commands (ammo.cpp), after the text menu: a number key bound to a button of an
// open server panel. True when it was taken.
bool H9Vgui_TakesSlot(int slot);

// The safe area (docs\H9_VGUI.txt, 4c), in screen pixels: what is left of the screen once a thin
// top margin and the bottom band (the chat and TS's HUD) are taken out.
void H9Vgui_SafeArea(int& x0, int& y0, int& x1, int& y1);

// MARK (protocol 3): a point of the world the server wants the player to know of, drawn on the screen in screen space,
// so through walls, pinned to the screen's edge while it is out of view, as a badge with its label in the owner's colour
// and a bar of how far a capture has got; and the same badges in a row under the top stack (cl_h9_marks, cl_h9_marks_strip; tsm_show_zones for the ones on the world).

// The pixel row just under what the H9 VGUI shows in the top stack (the notices and the panels
// anchored along the top) this frame, 0 while it shows nothing there: on a server whose match mode
// draws it, CHudTSMessage::Draw puts TS's own top notices beneath it.
int H9Vgui_StackBottom();

// H9: the rects (x y w h) of what the H9 VGUI shows this frame: the notices, the server panels and the skinned menu. Up to max; returns
// how many. The Strategy notices (h9_stnote.cpp) keep their column clear of them.
int H9Vgui_ShownRects(int (*out)[4], int max);

// LOOK (protocol 5): what the server says of the name TS draws over a player the crosshair is on (green for a teammate, red for anyone
// else). The H9Look message (ts_matchmode) carries two flags: the teammate's name is left out because the server shows the teammate as a
// plaque of its own (a notice in the slot "aim": his class, his health), and every name is left out (a roleplay map: Apollo RP says who
// anyone is). The server says it again every few seconds; one that goes quiet is not believed. cl_h9_aimplaque 0 draws TS's names always
// and shows no "aim" notice. From TS_AimNames (ts_reticle.cpp): true when the name of this aimed player is not drawn.
bool H9Look_HideAimName(bool teammate);
// The same message, flags bit 2: on a roleplay map (Apollo RP's teams follow the jobs, so team play is on) the server asks the game to leave out the small green dot TS draws over
// each teammate's head (arp_h9_hideteamdots). From CHudTSStatus::DrawTeamDots (ts_status.cpp): true when the dots are not drawn. The same 15 seconds and the same
// cl_h9_aimplaque 0 as the names.
bool H9Look_HideTeamDots();
// ---- end H9 VGUI ------------------------------------------------------------------------------
