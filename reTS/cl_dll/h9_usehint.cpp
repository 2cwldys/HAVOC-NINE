// ---- H9 "Press E to use" beside the crosshair ------------------------------------------------------------------------------------------------
// The server says what the use key would do now (the message H9Use: byte who says it, byte state, string words; dlls\h9_usehint.cpp for the things of a
// map, ARP_Core.sma for doors, people, packs and terminals), and this draws it on a small plate right of the crosshair with the key the player has bound to
// +use. The older texts that name the key in a notice or a plaque ("Press use (default e) to drink") give their line to it, so nothing says it twice.
//   cl_h9_usehint 1 (default, saved): beside the crosshair. 0: where the server's texts have it, as before; a map's own buttons and doors say nothing then.
// Not drawn while a cursor is up, dead, spectating, or in an intermission.
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "h9_cmdui_engine.h"
#include "vgui_H9Panel.h"
#include "h9_known.h"
#include "h9_radiomsg.h"
#include "h9_arpradar.h"
#include "h9_usehint.h"
#include "h9_usehint_v2.h"
#include "h9_vidinit.h"
#include "ts_hud.h"

extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up
extern int g_iUser1;

namespace
{
cvar_t* s_cv = nullptr;
h9usehint::Said s_said[h9usehint::SOURCES];
h9usehint::Said s_shown; // what is drawn: it stays while it fades out
float s_alpha = 0, s_last = 0;
bool s_plugin = false; // Apollo RP's core speaks the message on this server

bool On() { return !s_cv || s_cv->value != 0.0f; }

int __MsgFunc_H9Use(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	const int from = READ_BYTE(), state = READ_BYTE();
	const char* words = READ_STRING();
	if (!READ_OK() || (from != h9usehint::FROM_GAME && from != h9usehint::FROM_PLUGIN))
		return 1;
	if (from == h9usehint::FROM_PLUGIN)
		s_plugin = true;
	h9usehint::Set(s_said[from], state, words);
	return 1;
}

class CHudH9UseHint : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		H9Known_VidInit();
		H9ArpRadar_VidInit();
		H9RadioMsg_VidInit();
		for (h9usehint::Said& s : s_said)
			s = h9usehint::Said();
		s_shown = h9usehint::Said();
		s_alpha = 0;
		s_plugin = false;
		return true;
	}
	bool Draw(float now) override
	{
		float dt = now - s_last;
		s_last = now;
		if (dt < 0 || dt > 0.25f)
			dt = 0.25f;
		const h9usehint::Said* s = On() && !g_iVisibleMouse && !g_iUser1 && !gHUD.m_iIntermission && gHUD.m_Health.m_iHealth > 0 ? h9usehint::Pick(s_said, now) : nullptr;
		if (s)
			s_shown = *s;
		s_alpha = h9usehint::Ease(s_alpha, s != nullptr, dt);
		if (s_alpha <= 0 || s_shown.state == h9usehint::NOTHING)
			return true;

		char key[24];
		h9usehint::KeyName(gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding("+use") : nullptr, key, sizeof(key));
		if (H9PanelV2_Arp())
		{
			h9usehint::Draw(H9CmdUi_ArpFrame(), s_shown, key, s_alpha);
			return true;
		}
		char line[96];
		if (s_shown.state == h9usehint::LOCKED)
			snprintf(line, sizeof(line), "%s", s_shown.words);
		else
			snprintf(line, sizeof(line), "Press %s %s", key[0] ? key : "use", s_shown.words);
		const int tall = gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12, a = (int)(230 * s_alpha);
		TSHud_DrawString(ScreenWidth / 2 + ScreenHeight / 28, (ScreenHeight - tall) / 2, ScreenWidth, line, a, a, a);
		return true;
	}
};
CHudH9UseHint s_Hud;
} // namespace

void H9UseHint_Init()
{
	s_cv = CVAR_CREATE("cl_h9_usehint", "1", FCVAR_ARCHIVE); // "Press E to use" beside the crosshair (0: in the server's texts alone)
	gEngfuncs.pfnHookUserMsg("H9Use", __MsgFunc_H9Use);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

// CHud::VidInit calls this by name. A text's words end by the clock of the map they were said on, and the next map's clock starts at 0 again: kept, a
// fountain's "to drink" stood on a deathmatch map for as long as the last map had run.
void H9UseHint_VidInit()
{
	if (!H9VidInit_Resize()) // a new size of the window: the same server goes on
		s_Hud.VidInit();
}

bool H9UseHint_FromText(char* text, float hold, bool fromCore)
{
	char rest[h9usehint::WORDS];
	if (!On() || !h9usehint::Take(text, rest, sizeof(rest)))
		return false;
	if (!(fromCore && s_plugin && h9usehint::CoreSays(rest)))
		h9usehint::Set(s_said[h9usehint::FROM_TEXT], h9usehint::USABLE, rest, gHUD.m_flTime + (hold > 0.3f ? hold : 0.3f));
	return true;
}
