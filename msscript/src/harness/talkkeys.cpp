// msscript: the conversation window's key as a player's game sends it (h9vgui ms.talk <control> <value>), for the harness. It is
// the plugin's own src/plugin/dialog.cpp that reads the command; what that file needs of the rest of the plugin does nothing here.
#include "../plugin/dialog.cpp"

bool MSSheet_Supported(edict_t *pEdict) { return false; }
bool MSNote_Quiet(edict_t *pEdict) { return false; }
void MSSheet_Close(CBasePlayer *pPlayer) {}
void MSVgui_Begin(edict_t *pEdict, int Op, const char *pszId) {}
void MSVgui_Ctrl(edict_t *pEdict, const char *pszId, int Ctl, int Type, int x, int y, int w, int h, int Font, int Align, int Key, const char *pszText, bool Hidden, int Colour) {}
void MSEventLog_Send(edict_t *pEdict, int Kind, const char *pszText) {}
void MSEventLog_Notice(edict_t *pEdict, int Kind, const char *pszText, bool Urgent) {}
void MSQuests_News(CBasePlayer *pPlayer, int Kind, const char *pszText, int Have, int Need) {}
int MSGear_Ask(const char *pszCommand) { return 0; }

static std::string s_Words[4];
static const char *Argv(int i) { return i >= 0 && i < 4 ? s_Words[i].c_str() : ""; }
static int Argc() { return 4; }

void MSTalkKeys_Press(CBasePlayer *pPlayer, int Serial, int Answer) // Answer: 0 and up, on the page with that serial
{
	s_Words[0] = "h9vgui";
	s_Words[1] = TALK_ID;
	s_Words[2] = std::to_string(C_ANSWER + Serial % BANKS * 10 + Answer);
	s_Words[3] = "1";
	g_engfuncs.pfnCmd_Argv = Argv;
	g_engfuncs.pfnCmd_Argc = Argc;
	if (!MSDialog_Command(pPlayer->edict()))
		printf("TALK the key is not the window's\n");
}
