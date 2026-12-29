// ---- H9 what comes over Apollo RP's radio ---------------------------------------------------------------------------------------------------
// The server's ARP_H9Radio sends each line to those who hear it (docs/ARP_RADIO.txt):
//   H9Radio: byte flags (1 an encrypted channel, 2 his own words), string the channel ("145.5"), string who speaks, string the words
// and only to a game that says _h9arpvgui 2 (h9_vgui.cpp: the panels are on and in the new look); every other one gets a line of chat. The plates are
// h9_radiomsg_v2.h's, at the left of the screen a little under its middle, as a window of h9_windows.cpp: they make room for others and can be moved.
// Each line goes into the console too, to be read again.
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "h9_cmdui_engine.h"
#include "h9_radiomsg.h"
#include "h9_radiomsg_v2.h"
#include "h9_windows.h"

namespace
{
h9radio::Stack s_stack;
int s_win = -1;

void Copy(char* out, int room, const char* in)
{
	int n = 0;
	for (; *in && n < room - 1; in++)
		if ((unsigned char)*in >= 32)
			out[n++] = *in;
	out[n] = 0;
}

int __MsgFunc_H9Radio(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	h9radio::Line l;
	l.flags = READ_BYTE();
	Copy(l.channel, sizeof(l.channel), READ_STRING());
	Copy(l.name, sizeof(l.name), READ_STRING());
	Copy(l.words, sizeof(l.words), READ_STRING());
	if (!READ_OK() || !l.words[0])
		return 1;
	l.at = gEngfuncs.GetClientTime();
	s_stack.Add(l);
	gEngfuncs.Con_Printf("[RADIO %s] %s: %s\n", l.channel, l.name, l.words);
	return 1;
}

class CHudH9RadioMsg : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool Draw(float) override
	{
		const float now = gEngfuncs.GetClientTime();
		s_stack.Tidy(now);
		if (!s_stack.n || gHUD.m_iIntermission)
			return true;
		cmdui::Ui& u = H9CmdUi_ArpFrame();
		int w, h;
		h9radio::Size(u, s_stack, w, h);
		int x = (int)u.S(28), y = ScreenHeight * 62 / 100 - h;
		H9Win_Show(s_win, w, h, x, y);
		h9radio::Draw(u, s_stack, now, (float)x, (float)y);
		return true;
	}
};
CHudH9RadioMsg s_Hud;
} // namespace

void H9RadioMsg_Init()
{
	gEngfuncs.pfnHookUserMsg("H9Radio", __MsgFunc_H9Radio);
	s_win = H9Win_Add("radio", h9win::NOTE);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9RadioMsg_VidInit()
{
	s_stack.Clear();
}
