// msscript: H9's server-built panels (HAVOC 9's docs/H9_VGUI.txt, its include h9_vgui.inc), as the plugin's windows
// send them: the stats sheet (statsheet.cpp, which registers the message and keeps these helpers) and the character
// window (charwindow.cpp).
#pragma once

#define H9V_OP_PANEL 10
#define H9V_OP_CTRL 11
#define H9V_OP_SET 12
#define H9V_OP_CLOSE 15
#define H9V_OP_COMMIT 16
#define H9V_L 3
#define H9V_TL 0
#define H9V_LABEL 1
#define H9V_BUTTON 3
#define H9V_PROGRESS 4
#define H9V_FONT_TEXT 0
#define H9V_FONT_TITLE 1
#define H9V_FONT_DETAIL 2
#define H9V_SET_TEXT 1
#define H9V_SET_VISIBLE 2
#define H9V_SET_VALUE 4
#define H9V_SET_COLOUR 5
#define H9V_MAX_CTRLS 48

bool MSSheet_Supported(edict_t *pEdict); // the player's game draws H9 VGUI
// A message to one player: the op and the panel's id; the caller writes the rest and ends it (MESSAGE_END)
void MSVgui_Begin(edict_t *pEdict, int Op, const char *pszId);
// A notice over a progress bar (h9_vgui.inc h9vgui_notice_bar): Permille 0 to 1000, y in thousandths of the screen. False: this player's game draws none
bool MSVgui_NoticeBar(edict_t *pEdict, const char *pszSlot, const char *pszText, int Permille, float Hold, int y, int Colour);
// One control (op CTRL), whole
void MSVgui_Ctrl(edict_t *pEdict, const char *pszId, int Ctl, int Type, int x, int y, int w, int h, int Font, int Align, int Key, const char *pszText, bool Hidden, int Colour);
