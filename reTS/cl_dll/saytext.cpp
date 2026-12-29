/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// saytext.cpp
//
// implementation of CHudSayText class
//

#include "hud.h"
#include "h9_known.h"
#include "cl_util.h"
#include "parsemsg.h"

#include <string.h>
#include <stdio.h>

#include "vgui_TeamFortressViewport.h"
#include "h9_racehud.h" // H9: H9RaceHud_ChatLeft
#include "ms/objpanel_calc.h" // RoleplayMap
#include "ms/eventlog.h" // H9 adventure: MSEventLog_Top, the chat above the event log
#include "h9_teamchat.h" // H9 Strategy: H9TeamChat_Take, team chat in its own window
#include "h9_stnote.h"   // H9 Strategy: a line that is not a player's chat as a notice

extern float* GetClientColor(int clientIndex);

#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_entmod_v2.h" // CHAT_PREFIX
#include "h9_cmdui_engine.h"
#include "h9_matchtext_v2.h"
#include "h9_sthud.h"
#include "vgui_H9Panel.h" // H9PanelV2_ArpFrame

#define MAX_LINES 5
#define MAX_CHARS_PER_LINE 256 /* it can be less than this, depending on char size */

// allow 20 pixels on either side of the text
#define MAX_LINE_WIDTH (ScreenWidth - 40)
// H9: 10, and past the race HUD's map while the player races (h9_racehud.cpp): the chat stands where the map is drawn
#define LINE_START H9RaceHud_ChatLeft()
static float SCROLL_SPEED = 5;

static char g_szLineBuffer[MAX_LINES + 1][MAX_CHARS_PER_LINE];
static float* g_pflNameColors[MAX_LINES + 1];
static int g_iNameLengths[MAX_LINES + 1];
static float flScrollTime = 0; // the time at which the lines next scroll up

static int Y_START = 0;
static int line_height = 0;

// H9, the new look (h9_customvgui 1): the engine's say: line stands in a box right over the panel in the lower left (HUD_ChatInputPosition), and
// while it is open the chat's lines end over it. The old look's is where the engine puts it.
static float s_flTyping = -1; // when the engine last asked where the say: line goes: every frame it is open
static bool s_bTypingBox;     // it asked since the last frame, in the new look: its box is to be drawn

// The chat's lines on plates: the match modes, and Roleplay and Adventure (there in the player's colour and size of its windows)
static bool ChatPlates() { return H9MatchUi_On() || H9StHud_Story(); }
static cmdui::Ui& ChatUi() { return H9StHud_Story() ? H9PanelV2_ArpFrame() : H9CmdUi_Frame(); }

static int TypingTall()
{
	int w = 0, h = 0;
	GetConsoleStringSize("say:", &w, &h);
	return h;
}

// What the chat's lines leave free over the panel: the say: line's height while it is open.
static int TypingRoom(int gap)
{
	const float since = gHUD.m_flTime - s_flTyping;
	if (s_flTyping < 0 || since < 0 || since >= 0.1f)
		return 0;
	return H9StHud_Parts() ? (int)h9match::TextPainter(ChatUi()).TypingH(TypingTall()) + gap : 0;
}

// In the new look: the foot of the chat over what stands under it.
static float ChatFoot(int top) { return top - ChatUi().S(H9StHud_Story() ? 4 : 12); }

static int LinesFilled()
{
	int filled = 0;
	while (filled < MAX_LINES && '\0' != *g_szLineBuffer[filled])
		filled++;
	return filled;
}

// The say: line takes no more than is sent on (the engine's h9_chatmax; its line asks for its place in every frame it is open). mp.dll puts
// "(TEAM) name: " before the words of a team's line and cuts the whole at 126 bytes. Apollo RP's own talk, a living player's in Roleplay, is not
// cut there: 128 of the words come through with the longest name
void H9SayText_LimitTyping()
{
	static cvar_t* s_max;
	static bool s_looked;
	if (!s_looked)
		s_max = gEngfuncs.pfnGetCvarPointer("h9_chatmax");
	s_looked = true;
	if (!s_max)
		return;
	int room = 128;
	if (!msobj::RoleplayMap(gEngfuncs.pfnGetLevelName()) || gHUD.m_Health.m_iHealth <= 0)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
		if (me && me->index > 0 && me->index <= MAX_PLAYERS_HUD)
			gEngfuncs.pfnGetPlayerInfo(me->index, &info);
		room = 126 - (int)strlen("\2(TEAM) : ") - (info.name ? (int)strlen(info.name) : 0);
	}
	if ((int)s_max->value == room)
		return;
	char v[12];
	snprintf(v, sizeof(v), "%d", room);
	gEngfuncs.Cvar_Set("h9_chatmax", v);
}

bool H9SayText_InputPosition(int* x, int* y)
{
	int left, top;
	if (!H9StHud_ChatFloor(left, top))
		return false;
	s_flTyping = gHUD.m_flTime;
	cmdui::Ui& ui = ChatUi();
	s_bTypingBox = true;
	gHUD.m_SayText.m_iFlags |= HUD_ACTIVE; // so that it is drawn with no line on the screen
	*x = left + ui.Si(h9match::TextPainter::TYPE_IN);
	*y = V_max(0, (int)(ChatFoot(top) - ui.S(h9match::TextPainter::TYPE_PAD)) - TypingTall());
	return true;
}

static void DrawTypingBox()
{
	int left, top;
	if (!s_bTypingBox || !H9StHud_ChatFloor(left, top))
		return;
	s_bTypingBox = false;
	h9match::TextPainter p(ChatUi());
	const float h = p.TypingH(TypingTall());
	p.TypingBox(left, ChatFoot(top) - h, h);
}

DECLARE_MESSAGE(m_SayText, SayText);

bool CHudSayText::Init()
{
	gHUD.AddHudElem(this);

	HOOK_MESSAGE(SayText);

	InitHUDData();

	// TS parity: the original client has no `hud_saytext` cvar (only hud_saytext_time).
	// Keep an UNREGISTERED instance so the SDK spectator chat-mode code (hud_spectator.cpp)
	// that reads it keeps working, without the console/config surface.
	static cvar_t s_hud_saytext = {"hud_saytext", "1", 0, 1.0f, nullptr};
	m_HUD_saytext = &s_hud_saytext;
	m_HUD_saytext_time = gEngfuncs.pfnRegisterVariable("hud_saytext_time", "5", 0);
	m_con_color = gEngfuncs.pfnGetCvarPointer("con_color");

	m_iFlags |= HUD_INTERMISSION; // is always drawn during an intermission

	return true;
}


void CHudSayText::InitHUDData()
{
	memset(g_szLineBuffer, 0, sizeof g_szLineBuffer);
	memset(g_pflNameColors, 0, sizeof g_pflNameColors);
	memset(g_iNameLengths, 0, sizeof g_iNameLengths);
}

bool CHudSayText::VidInit()
{
	return true;
}


int ScrollTextUp()
{
	g_szLineBuffer[MAX_LINES][0] = 0;
	memmove(g_szLineBuffer[0], g_szLineBuffer[1], sizeof(g_szLineBuffer) - sizeof(g_szLineBuffer[0])); // overwrite the first line
	memmove(&g_pflNameColors[0], &g_pflNameColors[1], sizeof(g_pflNameColors) - sizeof(g_pflNameColors[0]));
	memmove(&g_iNameLengths[0], &g_iNameLengths[1], sizeof(g_iNameLengths) - sizeof(g_iNameLengths[0]));
	g_szLineBuffer[MAX_LINES - 1][0] = 0;

	if (g_szLineBuffer[0][0] == ' ') // also scroll up following lines
	{
		g_szLineBuffer[0][0] = 2;
		return 1 + ScrollTextUp();
	}

	return 1;
}

// H9, the new look of the match modes, Roleplay and Adventure: the same lines on plates, the last one over the vitals (h9_matchtext_v2.h).
static void DrawMatchChat()
{
	int left, top;
	if (!H9StHud_ChatFloor(left, top)) // the vitals, a race's map, the event log
		return;
	cmdui::Ui& ui = ChatUi();
	h9match::TextPainter p(ui);
	// a player's own con_color holds; the engine's orange is the new look's white
	cmdui::Rgb text = cmdui::TEXT;
	cvar_t* con = gEngfuncs.pfnGetCvarPointer("con_color");
	if (int r, g, b; con && sscanf(con->string, "%i %i %i", &r, &g, &b) == 3 && !(r == 255 && g == 180 && b == 30))
		text = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
	const float step = ui.S(h9match::TextPainter::CHAT_H), foot = ChatFoot(top);
	const float y = fminf(foot - MAX_LINES * step, foot - TypingRoom(ui.Si(h9match::TextPainter::TYPE_GAP)) - LinesFilled() * step);
	const bool entmod = H9MatchUi_EntMod();
	for (int i = 0; i < MAX_LINES; i++)
	{
		const char* s = g_szLineBuffer[i];
		if (!*s)
			continue;
		char name[MAX_CHARS_PER_LINE]{};
		cmdui::Rgb c = cmdui::NEUTRAL;
		if (*s == 2 && g_pflNameColors[i])
		{
			const int n = V_min(g_iNameLengths[i], (int)sizeof(name) - 1);
			memcpy(name, s, n);
			c = {(uint8_t)(g_pflNameColors[i][0] * 255.0f + 0.5f), (uint8_t)(g_pflNameColors[i][1] * 255.0f + 0.5f), (uint8_t)(g_pflNameColors[i][2] * 255.0f + 0.5f)};
			s += V_min((int)strlen(s), g_iNameLengths[i]);
		}
		else if (entmod && 0 == strncmp(s, h9entmod::CHAT_PREFIX, strlen(h9entmod::CHAT_PREFIX))) // EntMod's own lines: its name, and what it says
		{
			snprintf(name, sizeof(name), "ENT MOD  ");
			c = cmdui::ORANGE;
			s += strlen(h9entmod::CHAT_PREFIX);
		}
		p.Chat(ui.S(28), y + i * step, name, c, s, text);
	}
}

// The width of a chat line as it is drawn: the console font's, or the match modes' new look's.
static void ChatSize(const char* s, int* w, int* h)
{
	GetConsoleStringSize(s, w, h);
	if (ChatPlates())
	{
		char t[MAX_CHARS_PER_LINE];
		h9match::Clean(t, sizeof(t), s);
		*w = h9match::TextPainter(ChatUi()).ChatW(t);
	}
}

bool CHudSayText::Draw(float flTime)
{
	int y = Y_START;

	DrawTypingBox();
	if (gViewPort && !gViewPort->AllowedToPrintText())
		return true;

	// H9 adventure: msscript's event log stands at the bottom left (ms/eventlog.cpp); while it shows, the chat's lines move up over it
	{
		int left, top;
		if (H9StHud_ChatFloor(left, top)) // and over the new look's vitals, a shield's bar on them and the say: line
			top = V_min(top, MSEventLog_Top()) - TypingRoom(ChatUi().Si(16)); // the log stands on the vitals too
		else
			top = MSEventLog_Top();
		const int over = Y_START + LinesFilled() * line_height - (top - 4);
		if (over > 0)
			y -= over;
	}

	// make sure the scrolltime is within reasonable bounds,  to guard against the clock being reset
	flScrollTime = V_min(flScrollTime, flTime + m_HUD_saytext_time->value);

	// make sure the scrolltime is within reasonable bounds,  to guard against the clock being reset
	flScrollTime = V_min(flScrollTime, flTime + m_HUD_saytext_time->value);

	if (flScrollTime <= flTime)
	{
		if ('\0' != *g_szLineBuffer[0])
		{
			flScrollTime = flTime + m_HUD_saytext_time->value;
			// push the console up
			ScrollTextUp();
		}
		else
		{ // buffer is empty,  just disable drawing of this section
			m_iFlags &= ~HUD_ACTIVE;
		}
	}

	//Set text color to con_color cvar value before drawing to ensure consistent color.
	//The engine resets this color to that value after drawing a single string.
	if (int r, g, b; sscanf(m_con_color->string, "%i %i %i", &r, &g, &b) == 3)
	{
		gEngfuncs.pfnDrawSetTextColor(r / 255.0f, g / 255.0f, b / 255.0f);
	}

	if (ChatPlates())
	{
		DrawMatchChat();
		return true;
	}

	char line[MAX_CHARS_PER_LINE]{};

	for (int i = 0; i < MAX_LINES; i++)
	{
		if ('\0' != *g_szLineBuffer[i])
		{
			if (*g_szLineBuffer[i] == 2 && g_pflNameColors[i])
			{
				// it's a saytext string

				//Make a copy we can freely modify
				strncpy(line, g_szLineBuffer[i], sizeof(line) - 1);
				line[sizeof(line) - 1] = '\0';

				// draw the first x characters in the player color
				const std::size_t playerNameEndIndex = V_min(g_iNameLengths[i], MAX_PLAYER_NAME_LENGTH + 31);

				//Cut off the actual text so we can print player name
				line[playerNameEndIndex] = '\0';

				gEngfuncs.pfnDrawSetTextColor(g_pflNameColors[i][0], g_pflNameColors[i][1], g_pflNameColors[i][2]);
				const int x = DrawConsoleString(LINE_START, y, line + 1); // don't draw the control code at the start

				//Reset last character
				line[playerNameEndIndex] = g_szLineBuffer[i][playerNameEndIndex];

				// color is reset after each string draw
				//Print the text without player name
				DrawConsoleString(x, y, line + g_iNameLengths[i]);
			}
			else
			{
				// normal draw
				DrawConsoleString(LINE_START, y, g_szLineBuffer[i]);
			}
		}

		y += line_height;
	}

	return true;
}

bool CHudSayText::MsgFunc_SayText(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);

	int client_index = READ_BYTE(); // the client who spoke the message
	const char* text = READ_STRING();
	// H9: on a Strategy map a line that is not a player's own chat (client_print_color, a server's say) is a notice (h9_stnote.cpp)
	if (H9StNote_SayText(text, client_index))
	{
		ConsolePrint(text);
		return true;
	}
	SayTextPrint(text, iSize - 1, client_index);

	return true;
}

void CHudSayText::SayTextPrint(const char* pszBuf, int iBufSize, int clientIndex)
{
	// Print it straight to the console
	ConsolePrint(pszBuf);

	// H9 Strategy: say_team (and global chat, cl_h9_teamchat_global) goes to the team chat window while it is shown (h9_teamchat.cpp)
	if (H9TeamChat_Take(pszBuf, clientIndex))
		return;

	if (gViewPort && gViewPort->AllowedToPrintText() == false)
	{
		return;
	}

	int i;
	// find an empty string slot
	for (i = 0; i < MAX_LINES; i++)
	{
		if ('\0' == *g_szLineBuffer[i])
			break;
	}
	if (i == MAX_LINES)
	{
		// force scroll buffer up
		ScrollTextUp();
		i = MAX_LINES - 1;
	}

	g_iNameLengths[i] = 0;
	g_pflNameColors[i] = NULL;

	// if it's a say message, search for the players name in the string
	if (*pszBuf == 2 && clientIndex > 0)
	{
		gEngfuncs.pfnGetPlayerInfo(clientIndex, &g_PlayerInfoList[clientIndex]);
		const char* pName = g_PlayerInfoList[clientIndex].name;
		if (pName && H9Known_Stranger(clientIndex) && nullptr == strstr(pszBuf, pName))
			pName = H9Known_Name(clientIndex, pName); // H9: a stranger's line in Apollo RP

		if (pName)
		{
			const char* nameInString = strstr(pszBuf, pName);

			if (nameInString)
			{
				g_iNameLengths[i] = strlen(pName) + (nameInString - pszBuf);
				g_pflNameColors[i] = GetClientColor(clientIndex);
			}
		}
	}

	strncpy(g_szLineBuffer[i], pszBuf, MAX_CHARS_PER_LINE);

	// make sure the text fits in one line
	EnsureTextFitsInOneLineAndWrapIfHaveTo(i);

	// Set scroll time
	if (i == 0)
	{
		flScrollTime = gHUD.m_flTime + m_HUD_saytext_time->value;
	}

	m_iFlags |= HUD_ACTIVE;
	H9TeamChat_Sound(pszBuf, clientIndex); // H9: misc/talk.wav, or Strategy's ping

	Y_START = ScreenHeight - 60 - (line_height * (MAX_LINES + 2));
}

void CHudSayText::EnsureTextFitsInOneLineAndWrapIfHaveTo(int line)
{
	int line_width = 0;
	ChatSize(g_szLineBuffer[line], &line_width, &line_height);

	if ((line_width + LINE_START) > MAX_LINE_WIDTH)
	{ // string is too long to fit on line
		// scan the string until we find what word is too long,  and wrap the end of the sentence after the word
		int length = LINE_START;
		int tmp_len = 0;
		char* last_break = NULL;
		for (char* x = g_szLineBuffer[line]; *x != 0; x++)
		{
			// check for a color change, if so skip past it
			if (x[0] == '/' && x[1] == '(')
			{
				x += 2;
				// skip forward until past mode specifier
				while (*x != 0 && *x != ')')
					x++;

				if (*x != 0)
					x++;

				if (*x == 0)
					break;
			}

			char buf[2];
			buf[1] = 0;

			if (*x == ' ' && x != g_szLineBuffer[line]) // store each line break,  except for the very first character
				last_break = x;

			buf[0] = *x; // get the length of the current character
			ChatSize(buf, &tmp_len, &line_height);
			length += tmp_len;

			if (length > MAX_LINE_WIDTH)
			{ // needs to be broken up
				if (!last_break)
					last_break = x - 1;

				x = last_break;

				// find an empty string slot
				int j;
				do
				{
					for (j = 0; j < MAX_LINES; j++)
					{
						if ('\0' == *g_szLineBuffer[j])
							break;
					}
					if (j == MAX_LINES)
					{
						// need to make more room to display text, scroll stuff up then fix the pointers
						int linesmoved = ScrollTextUp();
						line -= linesmoved;
						last_break = last_break - (sizeof(g_szLineBuffer[0]) * linesmoved);
					}
				} while (j == MAX_LINES);

				// copy remaining string into next buffer,  making sure it starts with a space character
				if ((char)*last_break == (char)' ')
				{
					int linelen = strlen(g_szLineBuffer[j]);
					int remaininglen = strlen(last_break);

					if ((linelen - remaininglen) <= MAX_CHARS_PER_LINE)
						strcat(g_szLineBuffer[j], last_break);
				}
				else
				{
					if ((strlen(g_szLineBuffer[j]) - strlen(last_break) - 2) < MAX_CHARS_PER_LINE)
					{
						strcat(g_szLineBuffer[j], " ");
						strcat(g_szLineBuffer[j], last_break);
					}
				}

				*last_break = 0; // cut off the last string

				EnsureTextFitsInOneLineAndWrapIfHaveTo(j);
				break;
			}
		}
	}
}
