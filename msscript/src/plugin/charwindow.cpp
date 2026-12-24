// msscript: the character window, as Classic's character screen (choose one of three, or make one) on an H9 VGUI panel
// (statsheet.cpp keeps the protocol's helpers; HAVOC 9's docs/H9_VGUI.txt). Adventure maps only, players only (bots keep
// a character of their own that is never saved).
//
// The flow: a player joins with no character (character.cpp: a blank one, never saved, so nothing done before choosing
// is kept: TS's fists, no experience, no gold, nothing carried) and, once alive, the window opens on its own:
//   slots   each of the three slots with its level and class; a slot's number loads that character, an empty slot's
//           makes a new one there;
//   new     the character's gender and base look: two plain models each, male proletarian_healthy or proletarian, female
//           prole_fem or prole_bfem (classes.cpp MSClass_PlainModel; kept with the character as its quest H9BASE);
//   class   with msscript_classes 1, in its place: Heavy, Recon or Engineer, each with a line of what it is and a line
//           of its numbers (classes.cpp);
// A class's look is never chosen: it follows the armour worn (classes.cpp, MSClass_Model), as Classic's and the genre's do.
// A new character is saved at once with its class, given its class's kit and equipped. A character made
// before classes (no h9_class quest) goes straight to the class page once loaded, keeping all it has. The window
// answers on the number keys (the client gives them to the newest panel with keys); ESC closes it, and a player still
// without a character is reminded every 20 s. ts_character (also ms_character, /character) opens or closes it; with a
// number it presses that key, which is also how a game without H9 VGUI chooses: the page is then printed in its
// console.
//
// The client's character screen. A game whose client.dll has HAVOC 9's port of Classic's character screen (reTS's
// cl_dll/ms/ms_charsel.cpp, from MSRevive's vgui_choosecharacter.cpp) says so in the userinfo key _mschar (its protocol,
// MSCHAR_PROTOCOL). Such a player gets the screen instead of the panel above: the server sends it the slots and the
// classes in the user message MSChar, and the client answers with console commands, handled here:
//   ms_charsel load <slot>                  play that slot's character
//   ms_charsel new <slot> <class> <gender> "<name>" [<base>]  make a character there: class -1 for none, gender 0 male, 1 female (its
//                                           name is its own: m_DisplayName, the save's Name), base its base look, 0 (left out) or 1
//   ms_charsel class <class>                the class of the loaded character, made before classes
//   ms_charsel delete <slot>                delete that slot's character (never the one being played)
//   ms_charsel leave                        the character in play leaves the world (below)
//   ms_charsel close                        ESC: the screen closed (a player without a character is reminded)
// The key says it before any message is sent: an unknown user message drops a TS client, so a game that has not said it
// reads MSChar is never sent one, and keeps the panel. ts_character and its keys work on either.
// Each slot's figure wears the character's look (looks.h): the player model it wore in the world, kept with it once a second while
// it is in play (LookThink) and saved with it, so a character that was left (a logoff, a map's end, another character chosen) is
// shown as it was dressed then: Apollo RP's forced model, uniform, custom clothing, a player-made faction's model, or the adventure's.
// A character that has no look kept yet wears its class's or its gender's.
//
// Leaving the world. A player in play who picks another character, makes a new one, or picks "Leave the world" (ms_charsel leave)
// waits msscript_leavetime seconds (30) in the world first, counted on the screen; whoever walks meanwhile stays, and so does who
// types /characters or ts_character. Then the
// character is saved and taken out of play, with its record in Apollo RP (charlink.cpp) or by ARP_H9Central, the player spectates
// (rets_api.h Spectate: not drawn, held at the character spot by spawngate.cpp), and the one picked is loaded, or the slots are
// shown. A character that has not been alive since it was loaded is left at once.
//
// Central characters (character.h): the slots are those ARP_H9Central told of, up to eight, one in play on another server marked so. Playing, making and
// deleting one is asked of that plugin (arp_h9_central_pick, _new, _del), which answers through central.cpp's commands; the window waits meanwhile.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "h9vgui.h"
#include "../character/inventory.h"
#include "../character/character.h"
#include "../character/classes.h"
#include "../character/shield.h" // the class's shield numbers, read from its table
#include "rets_api.h"
#include "looks.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);
bool MSCharLink_Ready(CBasePlayer *pPlayer);
void MSSheet_Close(CBasePlayer *pPlayer);
void MSClassFx_Chosen(CBasePlayer *pPlayer);
void MSClassFx_GiveKit(CBasePlayer *pPlayer, int Class);
void MSCharLink_Out(CBasePlayer *pPlayer);
bool MSCharLink_MayDelete(CBasePlayer *pPlayer, const char *pszId, msstring &Why);
const rets_interface_t *MSPlugin_ReTS();

#define CHARWIN_ID "ms.char"
#define CHARWIN_W 288 // as the stats sheet: the most a passive panel may take
#define CHARWIN_ROWS 10 // keys 1-9 and 0
#define CHARWIN_REMIND 20.0f

enum
{
	PAGE_NONE,
	PAGE_SLOTS,
	PAGE_CLASS,
};
enum
{
	ACT_NONE,
	ACT_SLOT,  // Arg: the slot
	ACT_CLASS, // Arg: the class
	ACT_GENDER, // Arg: the gender_e of a new character, and 2 for its second base look
	ACT_LEAVE,
	ACT_BACK,
	ACT_CLOSE,
};

// The controls, by number
enum
{
	C_TITLE = 1,
	C_SUB,
	C_ROW,							 // a button a row, keys 1-9 and 0
	C_DETAIL = C_ROW + CHARWIN_ROWS, // two lines under each row
	C_LAST = C_DETAIL + CHARWIN_ROWS * 2 - 1,
};

struct charrow_t
{
	int Key; // 1-10 (10: the 0 key), 0: no row
	int Act, Arg;
	char Text[64], Detail[2][64];
};
struct charpage_t
{
	char Title[64], Sub[64];
	int RowH; // virtual units a row takes, with its detail lines
	charrow_t Rows[CHARWIN_ROWS];
};
struct charwin_t
{
	void *pBound; // the stand-in this state is for: a new one (a join, a map) starts afresh
	bool Open;	  // the window is up (or, for a game without H9 VGUI, its page was printed)
	int Page;
	int Slot;	  // the slot being made, or the loaded character's being given a class
	int Class;
	int Gender;	  // the new character's, gender_e
	int Base;	  // and its base look, 0 or 1 (classes.h MSClass_PlainModel)
	bool Reclass; // giving the loaded character a class (it was made before classes)
	float AutoAt; // when the window opens by itself (0: it has)
	float NextRemind;
	charpage_t Shown;
	bool Screen;		 // what is open is the client's screen (MSChar), not the panel
	char Name[32];		 // the name typed for the character being made
	float CmdStart;		 // ms_charsel commands: when this second of them began
	int Cmds;			 // and how many came in it
	bool Made;			 // a central character is being made with the class picked (Class)
	bool MadeBase;		 // a central character is being made with the base look picked (Base)
	float ResendAt;		 // the screen sent once more (0: done), in case the first came before the client's map start
	bool Played;		 // the loaded character has been alive
	float LeaveAt;		 // when it leaves the world (0: it stays)
	int LeaveTo;		 // and what then: a slot, or LEAVE_*
	int LeaveSaid;		 // the seconds last said
	int LeaveWait;		 // the seconds it takes
	float LeaveX, LeaveY; // where the player stood
};
#define LEAVE_STEP 24.0f // units from there that are a move, not a nudge
#define LEAVE_OUT -1 // the slots are shown
#define LEAVE_NEW -2 // the new character of Slot, Class, Gender, Base and Name is made
static charwin_t s_Win[MAXPLAYERS + 1];

// The client's character screen (the header comment): MSChar, its ops
#define MSCHAR_PROTOCOL 2 // _mschar at least this: the client reads MSChar
#define MSCHAR_MSG_MAX 188 // bytes a message may carry (a GoldSrc user message's 192)
enum
{
	MSCHAR_SLOT = 1, // slot, state (0 empty, 1 a character, 2 unreadable), flags (1 playing, 2 no class yet, 4 in play elsewhere), level, class
					 // (255 none), name, title, map, model, gun model, hold (0 none, 1 one hand, 2 two hands, 3 akimbo)
	MSCHAR_CLASS,	 // class, name, model, gun model, hold
	MSCHAR_TEXT,	 // what (0 a class's line, 1 its numbers), class, text
	MSCHAR_OPEN,	 // page (0 the slots, 1 the loaded character's class, 2 a new character), flags (1 has a character, 2 the same
					 // screen again, 4 a new character picks a class), slot, how many slots, map, the havoc9.org account ("": local)
	MSCHAR_CLOSE,	 // nothing
	MSCHAR_NOTE,	 // text: why the last answer was refused
};
static int s_MsgChar;
static int s_MsgName; // MSName: a player's slot (byte) and the name of the character played, "" for none; the scoreboard shows it

// msscript_classes: 1 lets a character have a class (classes.h); 0, the default, has plain characters only
static cvar_t s_Classes = {"msscript_classes", "0", FCVAR_SERVER};
static cvar_t *s_pClasses; // the engine's own copy
static cvar_t s_LeaveTime = {"msscript_leavetime", "30", FCVAR_SERVER}; // seconds in the world before a character is left
static cvar_t s_UniformGot = {"msscript_uniform_got", "", FCVAR_UNLOGGED}; // ARP_Uniforms' answer to arp_h9_uniform_of (UniformOf)

void MSCharWin_Register()
{
	s_MsgChar = REG_USER_MSG("MSChar", -1);
	s_MsgName = REG_USER_MSG("MSName", -1);
}

void MSCharWin_Attach()
{
	CVAR_REGISTER(&s_Classes);
	CVAR_REGISTER(&s_LeaveTime);
	CVAR_REGISTER(&s_UniformGot);
	s_pClasses = CVAR_GET_POINTER(s_Classes.name);
	g_MSClassesOn = s_pClasses && s_pClasses->value != 0;
}

// The player's game reads MSChar: it says so in _mschar (never a bot)
static bool NewScreen(edict_t *pEdict)
{
	if (s_MsgChar <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_mschar") : "";
	return psz && atoi(psz) >= MSCHAR_PROTOCOL;
}

// A string cut to what is left of a message, and to Max
static void WriteCut(const char *psz, int Max, int &Left)
{
	char Text[192];
	int n = min(Max, min(Left - 1, (int)sizeof(Text) - 1));
	n = max(n, 0);
	_snprintf(Text, n + 1, "%s", psz ? psz : "");
	Text[n] = 0;
	WRITE_STRING(Text);
	Left -= (int)strlen(Text) + 1;
}

// The TS weapons' third-person models, by TS's weapon id (reTS dlls/ts_weapon_info.cpp)
static const char *const s_TSPModels[] = {
	NULL, "p_glock18", "p_beretta", "p_uzi", "p_m3", "p_m4", "p_mp5sd", "p_mp5k", "p_berettas", "p_mk23", "p_mk23_akimbo",
	"p_usas", "p_desert", "p_ak47", "p_fnh", "p_aug", "p_uzi_akimbo", "p_skorpion", "p_m82", "p_pdw", "p_spas12", "p_gold",
	"p_glock22", "p_ump", "p_m61", "p_knife", "p_mossberg", "p_m16", "p_ruger", "p_knife", "p_fnh_akimbo", "p_bull", "p_m60",
	"p_sawedoff", "p_katana", "p_sealknife", "p_contender", "p_skorpion_ak"};
#define TS_PMODELS (int)(sizeof(s_TSPModels) / sizeof(s_TSPModels[0]))

// The gun a character is shown holding: of the item scripts given, the gun that weighs most (a heavy, then a primary,
// a special or energy gun, then a sidearm), its p_ model and how it is held. False: no gun among them
static bool MainGun(const msstringlist &Kinds, msstring &Model, int &Hold)
{
	const msitemkind_t *pBest = NULL;
	int BestRank = 0;
	for (int i = 0; i < Kinds.size(); i++)
	{
		const msitemkind_t *pKind = MSItem_Kind(const_cast<msstringlist &>(Kinds)[i].c_str());
		if (!pKind || pKind->TSWeapon < 0)
			continue;
		msstring GunClass = const_cast<msitemkind_t *>(pKind)->GunClass;
		int Rank = GunClass == "heavy" ? 4 : GunClass == "primary" ? 3 : (GunClass == "special" || GunClass == "energy") ? 2 : 1;
		if (Rank > BestRank)
			BestRank = Rank, pBest = pKind;
	}
	Model = "";
	Hold = 0;
	if (!pBest)
		return false;
	int Id = pBest->TSWeapon;
	if (Id > 0 && Id < TS_PMODELS && s_TSPModels[Id])
		Model = msstring("models/") + s_TSPModels[Id] + ".mdl";
	else
	{
		// Not one of TS's: the p_ model beside its world model (h9/w_laserrifle.mdl: models/h9/p_laserrifle.mdl), if there
		msstring World = const_cast<msitemkind_t *>(pBest)->WorldModel;
		const char *pszW = World.c_str();
		const char *pszBase = strrchr(pszW, '/');
		pszBase = pszBase ? pszBase + 1 : pszW;
		if (!strnicmp(pszBase, "w_", 2))
		{
			msstring Dir = msstring(pszW).substr(0, (int)(pszBase - pszW));
			msstring Try = msstring("models/") + Dir + "p_" + (pszBase + 2);
			FILE *f = fopen(UTIL_VarArgs("%s/%s", EngineFunc::GetGameDir(), Try.c_str()), "rb");
			if (f)
			{
				fclose(f);
				Model = Try;
			}
		}
	}
	bool Akimbo = Id == 8 || Id == 10 || Id == 16 || Id == 30 || Id == 37;
	msstring GunClass = const_cast<msitemkind_t *>(pBest)->GunClass;
	Hold = Akimbo ? 3 : GunClass == "sidearm" ? 1 : 2;
	return true;
}

// The weapon that was in the hands, by its third-person model (mscharslot_t::Hand), and how it is held: TS's own by name, a
// melee weapon or a grenade in the hand of a figure that stands at ease, any other gun of H9's in two hands
static void HandGun(const msstring &Hand, msstring &Model, int &Hold)
{
	static const char *const One[] = {"glock18", "beretta", "uzi", "mk23", "desert", "fnh", "skorpion", "pdw", "glock22", "ruger", "bull", "contender"};
	static const char *const Both[] = {"berettas", "mk23_akimbo", "uzi_akimbo", "fnh_akimbo", "gold", "skorpion_ak"};
	static const char *const Ease[] = {"knife", "sealknife", "katana", "m61"};
	Model = "";
	Hold = 0;
	const char *psz = const_cast<msstring &>(Hand).c_str();
	if (strnicmp(psz, "models/", 7))
		return; // empty hands
	Model = psz;
	if (!strnicmp(psz, "models/msscript/", 16)) // itemmodels.cpp: melee weapons
		return;
	char Name[64];
	const char *pszFile = strrchr(psz, '/') + 1;
	_snprintf(Name, sizeof(Name), "%s", !strnicmp(pszFile, "p_", 2) ? pszFile + 2 : pszFile);
	Name[sizeof(Name) - 1] = 0;
	if (char *p = strrchr(Name, '.'))
		*p = 0;
	int Len = (int)strlen(Name);
	if (Len > 4 && !stricmp(Name + Len - 4, "_sil"))
		Name[Len - 4] = 0;
	Hold = 2;
	for (const char *p : One)
		if (!stricmp(p, Name))
			Hold = 1;
	for (const char *p : Both)
		if (!stricmp(p, Name))
			Hold = 3;
	for (const char *p : Ease)
		if (!stricmp(p, Name))
			Hold = 0;
}

// The player model a class shows wearing an armour (an item script, "" for none): the class's own rule
// (classes.cpp MSClass_Model), asked with the player's class, cells and armour for a moment in its place
static msstring LookModel(CBasePlayer *pPlayer, int Class, const char *pszWorn, int Gender = GENDER_MALE, int Base = 0)
{
	if (Class < 0 || Class >= MSCLASSES)
		return g_MSClassesOn ? "" : MSClass_PlainModel(Gender, Base);
	mslist<quest_t> KeepQuests = pPlayer->m_Quests;
	mslist<CBasePlayer::invcell_t> KeepCells = pPlayer->m_Inventory;
	int KeepWorn = pPlayer->m_WornCell;
	pPlayer->m_Quests.clearitems();
	MSClass_Set(pPlayer, Class);
	pPlayer->m_Inventory.clearitems();
	pPlayer->m_WornCell = -1;
	if (pszWorn && pszWorn[0])
	{
		CBasePlayer::invcell_t Cell;
		Cell.Kind = pszWorn;
		Cell.Count = 1;
		Cell.Roll = 0;
		pPlayer->m_Inventory.add(Cell);
		pPlayer->m_WornCell = 0;
	}
	msstring Model = MSClass_Model(pPlayer);
	pPlayer->m_Quests = KeepQuests;
	pPlayer->m_Inventory = KeepCells;
	pPlayer->m_WornCell = KeepWorn;
	return Model;
}

static CBasePlayer *WinPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// Whether this player chooses characters here: an adventure map, the plugin's slots, a player who is saved
static bool Chooses(CBasePlayer *pPlayer)
{
	return pPlayer && MSHost_Adventure() && MSChar_SlotsOn() && MSHost_CharacterID(pPlayer).len();
}

static bool HasCharacter(CBasePlayer *pPlayer) { return pPlayer->m_CharacterState == CHARSTATE_LOADED; }

// The server's characters are central and this player's have not been told yet: there is nothing to choose from
static bool Waits(CBasePlayer *pPlayer) { return g_MSCharCentral && !MSChar_Central(pPlayer); }

// ARP_H9Central asked: <what> <player> <slot, from 1> ...
static void Ask(CBasePlayer *pPlayer, const char *pszWhat, int Slot, const char *pszMore = "")
{
	char sz[256]; // pszMore may lie in UTIL_VarArgs' own buffer
	snprintf(sz, sizeof(sz), "arp_h9_central_%s %d %d %s\n", pszWhat, pPlayer->entindex(), Slot + 1, pszMore);
	SERVER_COMMAND(sz);
}

// The loaded character was made before classes and has to be given one (never while classes are off)
static bool NeedsClass(CBasePlayer *pPlayer) { return g_MSClassesOn && HasCharacter(pPlayer) && MSClass_Of(pPlayer) < 0; }

// What a character is called after its level: its class, or its title while classes are off
static const char *ClassName(int Class, const char *pszTitle) { return Class >= 0 ? g_MSClasses[Class].Name : g_MSClassesOn ? "(no class yet)" : pszTitle; }

static charrow_t &AddRow(charpage_t &Page, int &n, int Key, int Act, int Arg)
{
	charrow_t &Row = Page.Rows[n++];
	Row.Key = Key;
	Row.Act = Act;
	Row.Arg = Arg;
	return Row;
}

// Seconds as the window says them: "3", "2.5"
static const char *Secs(float s)
{
	static char Out[2][16];
	static int Next;
	char *p = Out[Next++ & 1];
	_snprintf(p, 15, fabs(s - (int)(s + 0.5f)) < 0.05f ? "%.0f" : "%.1f", s);
	p[15] = 0;
	return p;
}

// A class's numbers, in a line. On an adventure map its shield too, from shieldcore.cpp's table (MSShield_Nums), so
// the window never says other numbers than the game plays; the points come early, so a short row (the text menu's 63
// characters) still shows them
static void ClassNumbers(int Class, char *pszOut, int Size)
{
	const msclass_t &C = g_MSClasses[Class];
	bool Shield = MSHost_Mode() == MSMODE_ADVENTURE;
	const msshieldnums_t &N = MSShield_Nums(Class);
	msstring Text = UTIL_VarArgs("%.0f health", C.MaxHealth);
	if (Shield)
		Text += UTIL_VarArgs(", shield %.0f", N.Max);
	Text += UTIL_VarArgs(", speed %.0f%%", C.Speed * 100);
	if (C.DamageTaken != 1.0f)
		Text += UTIL_VarArgs(", blows %.0f%%", C.DamageTaken * 100);
	if (C.GunDamage != 1.0f)
		Text += UTIL_VarArgs(", bullets %.0f%%", C.GunDamage * 100);
	if (C.RegenPerSecond > 0)
		Text += UTIL_VarArgs(", heals %.0f/s after %.0f s", C.RegenPerSecond, C.RegenDelay);
	if (C.AuraRadius > 0)
		Text += UTIL_VarArgs(", mends all near %.0f/s", C.AuraPerSecond);
	if (Shield)
		Text += UTIL_VarArgs(". The shield returns %s s after damage and refills in %s s.", Secs(N.Delay), Secs(N.FullTime));
	_snprintf(pszOut, Size - 1, "%s", Text.c_str());
	pszOut[Size - 1] = 0;
}

// What the window shows now
static void BuildPage(CBasePlayer *pPlayer, charwin_t &Win, charpage_t &Page)
{
	memset(&Page, 0, sizeof(Page));
	int n = 0;
	switch (Win.Page)
	{
	case PAGE_SLOTS:
		strcpy(Page.Title, "Choose a character");
		_snprintf(Page.Sub, 63, HasCharacter(pPlayer) ? "You are playing slot %d. Press a number to switch" : "Press a slot's number to choose a character", pPlayer->m_CharacterNum + 1);
		Page.RowH = 24;
		for (int s = 0; s < MSChar_Slots(pPlayer); s++)
		{
			mscharslot_t Info;
			MSChar_SlotInfo(pPlayer, s, Info);
			const mscharcentral_t *pCentral = MSChar_Central(pPlayer);
			charrow_t &Row = AddRow(Page, n, s + 1, ACT_SLOT, s);
			bool Playing = HasCharacter(pPlayer) && pPlayer->m_CharacterNum == s;
			if (!Info.Exists)
				_snprintf(Row.Text, 63, "Slot %d is empty. Make a new character", s + 1);
			else if (!Info.Readable)
				_snprintf(Row.Text, 63, "Slot %d could not be read", s + 1);
			else
			{
				_snprintf(Row.Text, 63, "Slot %d   Level %d %s%s", s + 1, Info.Level, ClassName(Info.Class, Info.Name.c_str()), Playing ? "  (playing)" : "");
				if (pCentral)
					_snprintf(Row.Text, 63, "%s   Level %d%s", Info.Name.c_str(), Info.Level, Playing ? "  (playing)" : "");
				if (pCentral && pCentral->Where[s][0] && !Playing)
					_snprintf(Row.Detail[0], 63, "In play on %s", pCentral->Where[s]);
				else
					_snprintf(Row.Detail[0], 63, "%s", Info.Title.c_str());
			}
		}
		if (HasCharacter(pPlayer))
			strcpy(AddRow(Page, n, 9, ACT_LEAVE, 0).Text, "Leave the world");
		strcpy(AddRow(Page, n, 10, ACT_CLOSE, 0).Text, "Close");
		break;
	case PAGE_CLASS:
		if (!g_MSClassesOn)
		{
			_snprintf(Page.Title, 63, "A new character in slot %d", Win.Slot + 1);
			_snprintf(Page.Sub, 63, "%s", STRING(pPlayer->pev->netname));
			Page.RowH = 24;
			// Arg: the gender_e, and 2 for the second base look
			strcpy(AddRow(Page, n, 1, ACT_GENDER, GENDER_MALE).Text, "Male, healthy");
			strcpy(AddRow(Page, n, 2, ACT_GENDER, GENDER_MALE | 2).Text, "Male, plain");
			strcpy(AddRow(Page, n, 3, ACT_GENDER, GENDER_FEMALE).Text, "Female");
			strcpy(AddRow(Page, n, 4, ACT_GENDER, GENDER_FEMALE | 2).Text, "Female, blonde");
			strcpy(AddRow(Page, n, 10, ACT_BACK, 0).Text, "Back");
			break;
		}
		if (Win.Reclass)
			_snprintf(Page.Title, 63, "Choose a class for slot %d", Win.Slot + 1);
		else
			_snprintf(Page.Title, 63, "Choose a class for slot %d's new character", Win.Slot + 1);
		_snprintf(Page.Sub, 63, "%s", STRING(pPlayer->pev->netname));
		Page.RowH = 36;
		for (int c = 0; c < MSCLASSES; c++)
		{
			charrow_t &Row = AddRow(Page, n, c + 1, ACT_CLASS, c);
			_snprintf(Row.Text, 63, "%s", g_MSClasses[c].Name);
			_snprintf(Row.Detail[0], 63, "%s", g_MSClasses[c].Desc);
			ClassNumbers(c, Row.Detail[1], sizeof(Row.Detail[1]));
		}
		strcpy(AddRow(Page, n, 10, ACT_BACK, 0).Text, Win.Reclass ? "Not now" : "Back");
		break;
	}
}

static const char *KeyName(int Key)
{
	static char Name[4];
	_snprintf(Name, sizeof(Name), "%d", Key % 10);
	return Name;
}

// The player model of an Apollo RP uniform he wears, or keeps to put on again (ARP_Uniforms: arp_h9_uniform_of, its answer in
// msscript_uniform_got); "" for none, or without that plugin (its switch arp_h9_uniforms is not there). Only a model's name is taken
// (looks.h MSLook_Name)
static msstring UniformOf(CBasePlayer *pPlayer)
{
	if (!g_engfuncs.pfnCVarGetPointer("arp_h9_uniforms"))
		return "";
	CVAR_SET_STRING("msscript_uniform_got", "");
	char szLine[48];
	_snprintf(szLine, sizeof(szLine) - 1, "arp_h9_uniform_of %d\n", pPlayer->entindex());
	szLine[sizeof(szLine) - 1] = 0;
	SERVER_COMMAND(szLine);
	SERVER_EXECUTE();
	const char *psz = CVAR_GET_STRING("msscript_uniform_got");
	return MSLook_Name(psz) ? psz : "";
}

// The model he wears now: his model key, which Apollo RP and classplay.cpp write
static const char *LiveModel(CBasePlayer *pPlayer)
{
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict());
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "model") : "";
	return psz ? psz : "";
}

// The look a character keeps for this screen (looks.h): once a second, the model its player wears in the world is kept with it
// (MSChar_SetLook), and goes with its next save
struct charlook_t
{
	void *pBound; // the stand-in this is for
	int Num;	  // the slot of the character it is for, -1 for none
	mslook_t L;
	float Next;
};
static charlook_t s_Look[MAXPLAYERS + 1];

static const char *LookUniform(void *pCtx)
{
	static msstring s_Got;
	s_Got = UniformOf((CBasePlayer *)pCtx);
	return s_Got.c_str();
}

static bool LookVehicle(CBasePlayer *pPlayer, const char *pszLive) { return MSLook_Vehicle(STRING(pPlayer->pev->model), pszLive); }

// He has been in the world long enough that the model he wears is his look
static bool LookHeld(CBasePlayer *pPlayer)
{
	const charlook_t &K = s_Look[pPlayer->entindex()];
	return K.pBound == (void *)pPlayer && K.Num >= 0 && K.Num == pPlayer->m_CharacterNum && HasCharacter(pPlayer) && MSLook_Held(K.L, gpGlobals->time);
}

static void LookThink(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	charlook_t &K = s_Look[idx];
	int Num = HasCharacter(pPlayer) ? pPlayer->m_CharacterNum : -1;
	if (K.pBound != (void *)pPlayer || K.Num != Num)
	{
		K.pBound = pPlayer;
		K.Num = Num;
		K.Next = 0;
		MSLook_Reset(K.L);
	}
	if (Num < 0 || (gpGlobals->time < K.Next && K.Next < gpGlobals->time + 5)) // not a clock of an earlier map
		return;
	K.Next = gpGlobals->time + 1.0f;
	entvars_t *pev = pPlayer->pev;
	bool InWorld = pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW) && MSCharLink_Ready(pPlayer);
	char szLive[40]; // the engine's buffer may be reused by the commands asking Apollo RP; a name too long stays too long
	_snprintf(szLive, sizeof(szLive) - 1, "%s", LiveModel(pPlayer));
	szLive[sizeof(szLive) - 1] = 0;
	msstring Kept = MSChar_Look(pPlayer);
	if (MSLook_Step(K.L, InWorld, LookVehicle(pPlayer, szLive), gpGlobals->time, szLive, Kept.c_str(), LookUniform, pPlayer))
		MSChar_SetLook(pPlayer, szLive);
}

// The client's screen (MSChar): the slots, the classes while they are on, then the page to open
static void SendScreen(CBasePlayer *pPlayer, charwin_t &Win, bool Refresh = false)
{
	edict_t *pEdict = pPlayer->edict();
	const mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	for (int s = 0; s < MSChar_Slots(pPlayer); s++)
	{
		mscharslot_t Info;
		MSChar_SlotInfo(pPlayer, s, Info);
		bool Playing = HasCharacter(pPlayer) && pPlayer->m_CharacterNum == s;
		msstring Name = Info.Name, Title = Info.Title, Map = Info.Map, Model, Gun;
		int Level = Info.Level, Class = Info.Class, Hold = 0;
		msstringlist Wielded = Info.Wielded;
		msstring Worn = Info.Worn;
		if (Playing) // the one being played: as it is now, not as last saved
		{
			Name = pPlayer->m_DisplayName;
			Title = pPlayer->GetTitle();
			Level = pPlayer->SkillAvg();
			Class = MSClass_Of(pPlayer);
			Map = STRING(gpGlobals->mapname);
			Wielded.clearitems();
			for (int k = 0; k < MSSLOTS; k++)
			{
				int Cell = pPlayer->m_SlotCell[k];
				if (Cell >= 0 && Cell < pPlayer->m_Inventory.size() && pPlayer->m_Inventory[Cell].Count > 0)
					Wielded.add(pPlayer->m_Inventory[Cell].Kind);
			}
			// what he looks like (looks.h MSLook_Shown): an Apollo RP uniform he wears or keeps, the model he wears, his kept look
			msstring Uniform = UniformOf(pPlayer), Live = LiveModel(pPlayer), Kept = MSChar_Look(pPlayer), Plain = MSClass_Model(pPlayer);
			Model = MSLook_Shown(true, Uniform.c_str(), Live.c_str(), LookVehicle(pPlayer, Live.c_str()), LookHeld(pPlayer), Kept.c_str(), Plain.c_str());
			if (pPlayer->pev->deadflag == DEAD_NO && pPlayer->pev->health > 0)
				Info.Hand = pPlayer->pev->weaponmodel ? STRING(pPlayer->pev->weaponmodel) : "-";
		}
		else if (Info.Readable) // the look it kept as it was last saved, else its class's or gender's
		{
			msstring Plain = LookModel(pPlayer, Class, Worn.c_str(), Info.Gender, Info.Base);
			Model = MSLook_Shown(false, "", "", false, false, Info.Look.c_str(), Plain.c_str());
		}
		if (Info.Hand.len())
			HandGun(Info.Hand, Gun, Hold);
		else if (Info.Readable || Playing) // saved before the hands were
			MainGun(Wielded, Gun, Hold);
		if (!Name.len())
			Name = STRING(pPlayer->pev->netname); // saved before characters had names
		bool Elsewhere = pCentral && pCentral->Where[s][0] && !Playing;
		if (Elsewhere)
			Map = msstring("In play on ") + pCentral->Where[s];
		int Left = MSCHAR_MSG_MAX - 7;
		MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pEdict);
		WRITE_BYTE(MSCHAR_SLOT);
		WRITE_BYTE(s);
		WRITE_BYTE(Playing || Info.Readable ? 1 : Info.Exists ? 2 : 0);
		WRITE_BYTE((Playing ? 1 : 0) | ((Playing || Info.Readable) && Class < 0 && g_MSClassesOn ? 2 : 0) | (Elsewhere ? 4 : 0));
		WRITE_BYTE(max(0, min(Level, 255)));
		WRITE_BYTE(Class >= 0 && Class < MSCLASSES ? Class : 255);
		WriteCut(Name.c_str(), 31, Left);
		WriteCut(Title.c_str(), 40, Left);
		WriteCut(Map.c_str(), 31, Left);
		WriteCut(Model.c_str(), 31, Left);
		WriteCut(Gun.c_str(), 40, Left);
		WRITE_BYTE(Hold);
		MESSAGE_END();
	}
	for (int c = 0; g_MSClassesOn && c < MSCLASSES; c++)
	{
		const msclass_t &C = g_MSClasses[c];
		msstringlist Kit;
		msstring Worn;
		for (int k = 0; k < MSCLASS_KIT && C.Kit[k]; k++)
		{
			Kit.add(msstring(C.Kit[k]));
			const msitemkind_t *pKind = MSItem_Kind(C.Kit[k]);
			if (pKind && pKind->Type == MSITEM_ARMOR && !Worn.len())
				Worn = C.Kit[k]; // a new character wears its kit's armour (classplay.cpp MSClassFx_GiveKit)
		}
		msstring Gun;
		int Hold = 0;
		MainGun(Kit, Gun, Hold);
		msstring Model = LookModel(pPlayer, c, Worn.c_str());
		int Left = MSCHAR_MSG_MAX - 4;
		MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pEdict);
		WRITE_BYTE(MSCHAR_CLASS);
		WRITE_BYTE(c);
		WriteCut(C.Name, 31, Left);
		WriteCut(Model.c_str(), 31, Left);
		WriteCut(Gun.c_str(), 40, Left);
		WRITE_BYTE(Hold);
		MESSAGE_END();
		char Numbers[160];
		ClassNumbers(c, Numbers, sizeof(Numbers));
		for (int t = 0; t < 2; t++)
		{
			Left = MSCHAR_MSG_MAX - 3;
			MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pEdict);
			WRITE_BYTE(MSCHAR_TEXT);
			WRITE_BYTE(t);
			WRITE_BYTE(c);
			WriteCut(t ? Numbers : C.Desc, 180, Left);
			MESSAGE_END();
		}
	}
	int Left = MSCHAR_MSG_MAX - 5;
	MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pEdict);
	WRITE_BYTE(MSCHAR_OPEN);
	WRITE_BYTE(Win.Page == PAGE_CLASS ? (Win.Reclass ? 1 : 2) : 0); // 2: a new character, in Win.Slot
	WRITE_BYTE((HasCharacter(pPlayer) ? 1 : 0) | (Refresh ? 2 : 0) | (g_MSClassesOn ? 4 : 8)); // 2: the same screen again, the client keeps its page; 8: a new
	// character picks one of four plain looks (a gender and its base look), and the answer names the base look
	WRITE_BYTE(max(0, Win.Slot));
	WRITE_BYTE(MSChar_Slots(pPlayer));
	WriteCut(STRING(gpGlobals->mapname), 31, Left);
	WriteCut(pCentral ? pCentral->Account : "", 31, Left);
	MESSAGE_END();
}

// Why an answer of the screen was refused, shown in it
static void Note(CBasePlayer *pPlayer, const char *pszText)
{
	int Left = MSCHAR_MSG_MAX - 1;
	MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pPlayer->edict());
	WRITE_BYTE(MSCHAR_NOTE);
	WriteCut(pszText, 120, Left);
	MESSAGE_END();
}

// The page to the player: the client's screen, the panel, or its text in the console for a game without H9 VGUI
static void Show(CBasePlayer *pPlayer, charwin_t &Win)
{
	edict_t *pEdict = pPlayer->edict();
	charpage_t &Page = Win.Shown;
	BuildPage(pPlayer, Win, Page); // ts_character <key> presses its keys whichever is shown
	Win.Open = true;
	Win.Screen = NewScreen(pEdict);
	if (Win.Screen)
	{
		SendScreen(pPlayer, Win);
		Win.ResendAt = gpGlobals->time + 1.0f;
		return;
	}
	if (!MSSheet_Supported(pEdict))
	{
		msstring Text = msstring("\n") + Page.Title + "\n";
		if (Page.Sub[0])
			Text += msstring(Page.Sub) + "\n";
		for (int r = 0; r < CHARWIN_ROWS; r++)
		{
			charrow_t &Row = Page.Rows[r];
			if (!Row.Key)
				continue;
			Text += msstring("  ts_character ") + KeyName(Row.Key) + "   " + Row.Text + "\n";
			for (int d = 0; d < 2; d++)
				if (Row.Detail[d][0])
					Text += msstring("        ") + Row.Detail[d] + "\n";
		}
		CLIENT_PRINTF(pEdict, print_console, Text.c_str());
		MSNote_Center(pEdict, "Choose your character in the console\n");
		return;
	}
	MSSheet_Close(pPlayer); // the window opens where the sheet stands
	int Rows = 0;
	for (int r = 0; r < CHARWIN_ROWS; r++)
		Rows += Page.Rows[r].Key ? 1 : 0;
	int Height = min(250, 34 + Rows * Page.RowH);
	MSVgui_Begin(pEdict, H9V_OP_PANEL, CHARWIN_ID);
	WRITE_BYTE(2); // passive, and kept over a death (H9V_KEEP)
	WRITE_BYTE(H9V_L);
	WRITE_SHORT(0);
	WRITE_SHORT(0);
	WRITE_SHORT(CHARWIN_W);
	WRITE_SHORT(Height);
	WRITE_STRING("#panel");
	WRITE_BYTE(0);
	MESSAGE_END();
	const int FullW = 258;
	MSVgui_Ctrl(pEdict, CHARWIN_ID, C_TITLE, H9V_LABEL, 0, 0, FullW, 14, H9V_FONT_TITLE, 0, 0, Page.Title, false, 0);
	MSVgui_Ctrl(pEdict, CHARWIN_ID, C_SUB, H9V_LABEL, 0, 16, FullW, 11, H9V_FONT_DETAIL, 0, 0, Page.Sub, !Page.Sub[0], 0);
	int y = 32;
	for (int r = 0; r < CHARWIN_ROWS; r++)
	{
		charrow_t &Row = Page.Rows[r];
		if (!Row.Key)
			continue;
		MSVgui_Ctrl(pEdict, CHARWIN_ID, C_ROW + r, H9V_BUTTON, 0, y, FullW, 11, H9V_FONT_TEXT, 0, Row.Key, UTIL_VarArgs("%s. %s", KeyName(Row.Key), Row.Text), false, 0);
		for (int d = 0; d < 2; d++)
			if (Row.Detail[d][0])
				MSVgui_Ctrl(pEdict, CHARWIN_ID, C_DETAIL + r * 2 + d, H9V_LABEL, 12, y + 12 + d * 10, FullW - 12, 10, H9V_FONT_DETAIL, 0, 0, Row.Detail[d], false, 0);
		y += Row.Act == ACT_CLOSE || Row.Act == ACT_BACK ? 12 : Page.RowH;
	}
	MSVgui_Begin(pEdict, H9V_OP_COMMIT, CHARWIN_ID);
	MESSAGE_END();
}

static void Close(CBasePlayer *pPlayer, charwin_t &Win)
{
	if (Win.Open && Win.Screen && NewScreen(pPlayer->edict()))
	{
		MESSAGE_BEGIN(MSG_ONE, s_MsgChar, NULL, pPlayer->edict());
		WRITE_BYTE(MSCHAR_CLOSE);
		MESSAGE_END();
	}
	else if (Win.Open && MSSheet_Supported(pPlayer->edict()))
	{
		MSVgui_Begin(pPlayer->edict(), H9V_OP_CLOSE, CHARWIN_ID);
		MESSAGE_END();
	}
	Win.Open = false;
	Win.Page = PAGE_NONE;
	Win.NextRemind = gpGlobals->time + CHARWIN_REMIND;
}

// A page from its start. Reclass: the class page for the loaded character (made before classes), not a new one's
static void Open(CBasePlayer *pPlayer, charwin_t &Win, int Page, bool Reclass = false)
{
	Win.Page = Page;
	Win.Reclass = Reclass && HasCharacter(pPlayer);
	if (Win.Reclass)
		Win.Slot = pPlayer->m_CharacterNum;
	Show(pPlayer, Win);
}

static void Said(CBasePlayer *pPlayer, const char *pszSaid)
{
	msstring Text = pszSaid; // often UTIL_VarArgs's own buffer, written again below
	const char *pszText = Text.c_str();
	MSNote_Center(pPlayer->edict(), UTIL_VarArgs("%s\n", pszText));
	CLIENT_PRINTF(pPlayer->edict(), print_console, UTIL_VarArgs("msscript: %s\n", pszText));
	if (NewScreen(pPlayer->edict()))
		Note(pPlayer, pszText); // in the screen too, while it is up
}

// A typed name made safe: printable ASCII without the characters a command line or a file reads otherwise, the spaces at
// its ends gone, at most 31 letters (Classic's name box takes 32 with its end). "" when nothing is left
static void CleanName(const char *pszIn, char *pszOut, int Size)
{
	int n = 0;
	for (; pszIn && *pszIn && n < Size - 1 && n < 31; pszIn++)
	{
		unsigned char c = (unsigned char)*pszIn;
		if (c < 32 || c > 126 || c == '"' || c == ';' || c == '%' || c == '\\' || c == '\'' || (c == ' ' && !n))
			continue;
		pszOut[n++] = (char)c;
	}
	while (n > 0 && pszOut[n - 1] == ' ')
		n--;
	pszOut[n] = 0;
}

static void Announce(CBasePlayer *pPlayer)
{
	int Class = MSClass_Of(pPlayer);
	Said(pPlayer, UTIL_VarArgs("%s: Level %d %s (slot %d)", pPlayer->m_DisplayName.c_str(), pPlayer->SkillAvg(), ClassName(Class, pPlayer->GetTitle()), pPlayer->m_CharacterNum + 1));
}

static void Leave(CBasePlayer *pPlayer, charwin_t &Win, int To);

// The choices made: the new character made, or the loaded one given its class
static void Finish(CBasePlayer *pPlayer, charwin_t &Win)
{
	if (Win.Reclass)
	{
		if (!HasCharacter(pPlayer) || pPlayer->m_CharacterNum != Win.Slot)
		{
			Close(pPlayer, Win);
			return;
		}
		MSClass_Set(pPlayer, Win.Class);
		MSHost_CharacterSave(pPlayer);
	}
	else
	{
		mscharslot_t Info;
		if (MSChar_SlotInfo(pPlayer, Win.Slot, Info)) // taken since the page was shown: never written over
		{
			Said(pPlayer, UTIL_VarArgs("Slot %d already has a character", Win.Slot + 1));
			Open(pPlayer, Win, PAGE_SLOTS);
			return;
		}
		if (HasCharacter(pPlayer))
		{
			Leave(pPlayer, Win, LEAVE_NEW);
			return;
		}
		if (MSChar_Central(pPlayer))
		{
			msstring Name = Win.Name[0] ? Win.Name : STRING(pPlayer->pev->netname);
			char Clean[32];
			CleanName(Name.c_str(), Clean, sizeof(Clean));
			Win.Name[0] = 0;
			Win.Made = g_MSClassesOn; // its class is given once the plugin has it loaded
			Win.MadeBase = true;	  // and its base look
			Ask(pPlayer, "new", Win.Slot, UTIL_VarArgs("%d \"%s\" %d", Win.Gender == GENDER_FEMALE ? 1 : 0, Clean[0] ? Clean : "Nobody", Win.Base == 1 ? 1 : 0));
			return;
		}
		MSChar_NewInSlot(pPlayer, Win.Slot, Win.Name, Win.Gender, Win.Base); // the name typed in the screen, else the player's
		Win.Name[0] = 0;
		if (g_MSClassesOn)
			MSClass_Set(pPlayer, Win.Class);
		MSClassFx_GiveKit(pPlayer, g_MSClassesOn ? Win.Class : MSCLASS_NONE);
		MSHost_CharacterSave(pPlayer);
		ALERT(at_console, "msscript: %s made a %s in slot %d (%s)\n", STRING(pPlayer->pev->netname), g_MSClassesOn ? g_MSClasses[Win.Class].Name : "character", Win.Slot + 1, MSClass_Model(pPlayer));
	}
	Win.Reclass = false;
	Close(pPlayer, Win);
	MSClassFx_Chosen(pPlayer);
	Announce(pPlayer);
}

static void Act(CBasePlayer *pPlayer, charwin_t &Win, charrow_t &Row)
{
	switch (Row.Act)
	{
	case ACT_CLOSE:
		Close(pPlayer, Win);
		return;
	case ACT_LEAVE:
		if (HasCharacter(pPlayer))
			Leave(pPlayer, Win, LEAVE_OUT);
		return;
	case ACT_SLOT:
	{
		int Slot = Row.Arg;
		mscharslot_t Info;
		MSChar_SlotInfo(pPlayer, Slot, Info);
		if (!Info.Exists)
		{
			Win.Slot = Slot;
			Win.Reclass = false;
			Open(pPlayer, Win, PAGE_CLASS);
			return;
		}
		if (!Info.Readable)
		{
			Said(pPlayer, UTIL_VarArgs("Slot %d could not be read", Slot + 1));
			return;
		}
		if (mscharcentral_t *pCentral = MSChar_Central(pPlayer))
		{
			if (!HasCharacter(pPlayer) || pPlayer->m_CharacterNum != Slot)
			{
				if (pCentral->Where[Slot][0])
					Said(pPlayer, UTIL_VarArgs("%s is in play on %s", Info.Name.c_str(), pCentral->Where[Slot]));
				else if (HasCharacter(pPlayer))
					Leave(pPlayer, Win, Slot);
				else
				{
					Win.MadeBase = false; // one made before: its own base look
					Ask(pPlayer, "pick", Slot); // central.cpp closes the window once it is loaded
				}
				return;
			}
		}
		if (!HasCharacter(pPlayer) || pPlayer->m_CharacterNum != Slot)
		{
			if (HasCharacter(pPlayer))
			{
				Leave(pPlayer, Win, Slot);
				return;
			}
			if (!MSChar_LoadSlot(pPlayer, Slot))
			{
				Said(pPlayer, UTIL_VarArgs("Slot %d could not be loaded", Slot + 1));
				return;
			}
			MSClassFx_Chosen(pPlayer);
		}
		if (NeedsClass(pPlayer))
		{
			Open(pPlayer, Win, PAGE_CLASS, true); // made before classes: its class, once
			return;
		}
		Close(pPlayer, Win);
		Announce(pPlayer);
		return;
	}
	case ACT_CLASS:
	case ACT_GENDER:
		Win.Class = Row.Act == ACT_CLASS ? Row.Arg : MSCLASS_NONE;
		Win.Gender = Row.Act == ACT_GENDER && (Row.Arg & 1) ? GENDER_FEMALE : GENDER_MALE;
		Win.Base = Row.Act == ACT_GENDER && (Row.Arg & 2) ? 1 : 0;
		if ((Row.Act == ACT_CLASS) != g_MSClassesOn) // the switch was turned while the page was up: the page as it is now
			Show(pPlayer, Win);
		else
			Finish(pPlayer, Win);
		return;
	case ACT_BACK:
		if (Win.Page == PAGE_CLASS && !Win.Reclass)
			Win.Page = PAGE_SLOTS;
		else
		{
			Close(pPlayer, Win);
			return;
		}
		Show(pPlayer, Win);
		return;
	}
}

// The character in play is saved and free: the player out of the world, and on to what was chosen. False: nothing was, the slots are to be shown
static bool Out(CBasePlayer *pPlayer, charwin_t &Win)
{
	int To = Win.LeaveTo;
	Win.LeaveTo = LEAVE_OUT;
	Win.Played = false;
	ALERT(at_console, "msscript: %s has left the world (%s)\n", STRING(pPlayer->pev->netname), pPlayer->m_DisplayName.c_str());
	MSChar_Unload(pPlayer);
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (pReTS && pReTS->version >= 10)
		pReTS->Spectate(pPlayer->edict());
	if (To == LEAVE_NEW)
		Finish(pPlayer, Win);
	else if (To >= 0)
	{
		charrow_t Row;
		memset(&Row, 0, sizeof(Row));
		Row.Act = ACT_SLOT;
		Row.Arg = To;
		Act(pPlayer, Win, Row);
	}
	return To != LEAVE_OUT;
}
// Apollo RP's transporter light and sounds (ARP_H9Beam) on whoever is about to go: seconds, "0" when the player stays, "go" at the end
static void Beam(edict_t *pEdict, const char *psz)
{
	if (!CVAR_GET_POINTER("arp_h9_beamfx")) // the plugin is not on this server
		return;
	const Vector &At = pEdict->v.origin;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_beam %d %s %.0f %.0f %.0f\n", ENTINDEX(pEdict), psz, At.x, At.y, At.z));
}
static void LeaveNow(CBasePlayer *pPlayer, charwin_t &Win)
{
	if (Win.LeaveAt)
		Beam(pPlayer->edict(), "go");
	Win.LeaveAt = 0;
	if (MSChar_Central(pPlayer))
	{
		char sz[64];
		snprintf(sz, sizeof(sz), "arp_h9_central_leave %d\n", pPlayer->entindex());
		SERVER_COMMAND(sz); // saved and let go there first: MSCharWin_CentralOut is the answer
		return;
	}
	MSHost_CharacterSave(pPlayer);
	MSCharLink_Out(pPlayer); // while the weapons are still in the hands: they are kept too
	if (!Out(pPlayer, Win))
		Open(pPlayer, Win, PAGE_SLOTS);
}
// The seconds left, on a panel; as the game's own centre text for a game without H9's panels
// One of our NPCs has come into the world: Apollo RP's transporter shows it arriving, as a player does (ARP_H9Beam, arp_h9_beamfx_npc 1).
// Not in a map's first seconds, while the town fills up and nobody is there to see it
void MSBeam_Arrive(CBaseEntity *pEnt)
{
	cvar_t *pOn = CVAR_GET_POINTER("arp_h9_beamfx_npc");
	if (!pEnt || !pEnt->edict() || !pOn || pOn->value <= 0 || gpGlobals->time < 10.0f)
		return;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_beam_npc %d\n", pEnt->entindex()));
}

static void LeaveSay(CBasePlayer *pPlayer, charwin_t &Win, int Left)
{
	Win.LeaveSaid = Left;
	const char *psz = UTIL_VarArgs("Leaving the world in %d\nMove or type /characters to stay", Left);
	if (!MSVgui_NoticeBar(pPlayer->edict(), "ms.leave", psz, Left * 1000 / max(Win.LeaveWait, 1), 1.6f, 300, 0xC8A0FF))
		CLIENT_PRINTF(pPlayer->edict(), print_center, UTIL_VarArgs("Leaving the world in %d. Move to stay\n", Left));
}
static void Leave(CBasePlayer *pPlayer, charwin_t &Win, int To)
{
	Win.LeaveTo = To;
	int Wait = (int)CVAR_GET_FLOAT(s_LeaveTime.name);
	if (!Win.Played || Wait <= 0)
	{
		LeaveNow(pPlayer, Win);
		return;
	}
	Close(pPlayer, Win);
	Win.LeaveAt = gpGlobals->time + Wait;
	Win.LeaveWait = Wait;
	Win.LeaveX = pPlayer->pev->origin.x;
	Win.LeaveY = pPlayer->pev->origin.y;
	// H9: a game that draws the banner gets the line in its console only
	CLIENT_PRINTF(pPlayer->edict(), MSNote_Quiet(pPlayer->edict()) ? print_console : print_chat,
				  UTIL_VarArgs("You leave the world in %d seconds. Move, or type /characters, to stay\n", Wait));
	LeaveSay(pPlayer, Win, Wait);
	char sz[16];
	snprintf(sz, sizeof(sz), "%d", Wait);
	Beam(pPlayer->edict(), sz);
}
bool MSCharWin_Stay(edict_t *pEdict);
static void LeaveThink(CBasePlayer *pPlayer, charwin_t &Win)
{
	if (!HasCharacter(pPlayer))
	{
		Win.Played = false;
		Win.LeaveAt = 0;
		return;
	}
	if (!pPlayer->pev->iuser1 && pPlayer->pev->deadflag == DEAD_NO)
		Win.Played = true;
	if (!Win.LeaveAt)
		return;
	float dx = pPlayer->pev->origin.x - Win.LeaveX, dy = pPlayer->pev->origin.y - Win.LeaveY;
	if (dx * dx + dy * dy > LEAVE_STEP * LEAVE_STEP)
	{
		MSCharWin_Stay(pPlayer->edict());
		return;
	}
	int Left = (int)ceil(Win.LeaveAt - gpGlobals->time);
	if (Left <= 0)
		LeaveNow(pPlayer, Win);
	else if (Left < Win.LeaveSaid)
		LeaveSay(pPlayer, Win, Left);
}
// The player stays after all: true when a character was about to leave
bool MSCharWin_Stay(edict_t *pEdict)
{
	CBasePlayer *pPlayer = WinPlayer(ENTINDEX(pEdict));
	if (!pPlayer || !s_Win[pPlayer->entindex()].LeaveAt)
		return false;
	s_Win[pPlayer->entindex()].LeaveAt = 0;
	Beam(pEdict, "0");
	CLIENT_PRINTF(pEdict, MSNote_Quiet(pEdict) ? print_console : print_chat, "You stay in the world\n");
	if (!MSVgui_NoticeBar(pEdict, "ms.leave", "You stay in the world", 0, 2.0f, 300, 0x96DC96))
		MSNote_Center(pEdict, "You stay in the world\n");
	return true;
}
// central.cpp: ARP_H9Central has saved it and let it go. True: the character chosen meanwhile has been asked for
bool MSCharWin_CentralOut(CBasePlayer *pPlayer) { return Out(pPlayer, s_Win[pPlayer->entindex()]); }

// "h9vgui ms.char <control> <value>" (statsheet.cpp hands it on): a button, or ESC. Checked against what is shown
bool MSCharWin_Answer(CBasePlayer *pPlayer, int Ctl, const char *pszValue)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !Chooses(pPlayer))
		return false;
	charwin_t &Win = s_Win[idx];
	if (!Win.Open)
		return true;
	if (Ctl == 0 && pszValue && !stricmp(pszValue, "close"))
	{
		Win.Open = false; // ESC: the client has closed it already
		Win.Page = PAGE_NONE;
		Win.NextRemind = gpGlobals->time + CHARWIN_REMIND;
		return true;
	}
	if (Ctl >= C_ROW && Ctl < C_ROW + CHARWIN_ROWS && Win.Shown.Rows[Ctl - C_ROW].Key)
		Act(pPlayer, Win, Win.Shown.Rows[Ctl - C_ROW]);
	return true;
}

// ts_character [<key>]: the window opened or closed; with a key, that key pressed on the page shown
void MSCharWin_Command(edict_t *pEdict, const char *pszKey)
{
	CBasePlayer *pPlayer = WinPlayer(ENTINDEX(pEdict));
	if (!pPlayer)
		return;
	if (!MSHost_Adventure())
	{
		MSNote_Center(pEdict, "Your character is kept on adventure maps\n");
		return;
	}
	if (!Chooses(pPlayer) || MSCharWin_Stay(pEdict))
		return;
	if (Waits(pPlayer))
	{
		MSNote_Center(pEdict, "Your characters are being fetched from havoc9.org\n");
		return;
	}
	charwin_t &Win = s_Win[pPlayer->entindex()];
	Win.AutoAt = 0;
	if (!pszKey || !pszKey[0])
	{
		if (Win.Open)
			Close(pPlayer, Win);
		else if (NeedsClass(pPlayer))
			Open(pPlayer, Win, PAGE_CLASS, true);
		else
			Open(pPlayer, Win, PAGE_SLOTS);
		return;
	}
	if (!Win.Open)
		Open(pPlayer, Win, PAGE_SLOTS);
	int Key = atoi(pszKey);
	Key = Key == 0 && pszKey[0] == '0' ? 10 : Key;
	for (int r = 0; r < CHARWIN_ROWS; r++)
		if (Win.Shown.Rows[r].Key && Win.Shown.Rows[r].Key == Key)
		{
			Act(pPlayer, Win, Win.Shown.Rows[r]);
			return;
		}
}

// ms_charsel <what> ...: the client's screen answers (the header comment). Each is checked against the server's own
// state; the client is untrusted. At most four a second are taken
void MSCharWin_Select(edict_t *pEdict)
{
	CBasePlayer *pPlayer = WinPlayer(ENTINDEX(pEdict));
	if (!pPlayer || !MSHost_Adventure() || !Chooses(pPlayer))
		return;
	charwin_t &Win = s_Win[pPlayer->entindex()];
	if (gpGlobals->time >= Win.CmdStart + 1.0f || gpGlobals->time < Win.CmdStart)
	{
		Win.CmdStart = gpGlobals->time;
		Win.Cmds = 0;
	}
	if (++Win.Cmds > 4 || Waits(pPlayer) || Win.LeaveAt)
		return;
	Win.AutoAt = 0;
	const char *pszWhat = CMD_ARGV(1);
	int Slot = atoi(CMD_ARGV(2)) - 1; // the client counts slots from 1, as the keys do
	if (!stricmp(pszWhat, "close"))
	{
		Win.Open = false; // the client has closed it already
		Win.Page = PAGE_NONE;
		Win.NextRemind = gpGlobals->time + CHARWIN_REMIND;
		return;
	}
	if (!stricmp(pszWhat, "open"))
	{
		bool Reclass = NeedsClass(pPlayer);
		Open(pPlayer, Win, Reclass ? PAGE_CLASS : PAGE_SLOTS, Reclass);
		return;
	}
	if (!stricmp(pszWhat, "leave"))
	{
		if (HasCharacter(pPlayer))
			Leave(pPlayer, Win, LEAVE_OUT);
		return;
	}
	if (!stricmp(pszWhat, "class")) // the loaded character's, made before classes
	{
		int Class = atoi(CMD_ARGV(2));
		if (!NeedsClass(pPlayer) || Class < 0 || Class >= MSCLASSES)
			return;
		Win.Open = true;
		Win.Page = PAGE_CLASS;
		Win.Reclass = true;
		Win.Slot = pPlayer->m_CharacterNum;
		Win.Class = Class;
		Finish(pPlayer, Win);
		return;
	}
	if (Slot < 0 || Slot >= MSChar_Slots(pPlayer))
		return;
	if (!stricmp(pszWhat, "load"))
	{
		mscharslot_t Info;
		if (!MSChar_SlotInfo(pPlayer, Slot, Info))
		{
			Said(pPlayer, UTIL_VarArgs("Slot %d is empty", Slot + 1));
			return;
		}
		Win.Open = true;
		charrow_t Row;
		memset(&Row, 0, sizeof(Row));
		Row.Act = ACT_SLOT;
		Row.Arg = Slot;
		Act(pPlayer, Win, Row);
		return;
	}
	if (!stricmp(pszWhat, "new"))
	{
		int Class = atoi(CMD_ARGV(3));
		if (g_MSClassesOn && (Class < 0 || Class >= MSCLASSES))
			return;
		Win.Gender = atoi(CMD_ARGV(4)) == 1 ? GENDER_FEMALE : GENDER_MALE;
		Win.Base = !g_MSClassesOn && CMD_ARGC() > 6 && atoi(CMD_ARGV(6)) == 1 ? 1 : 0;
		CleanName(CMD_ARGV(5), Win.Name, sizeof(Win.Name));
		Win.Open = true;
		Win.Page = PAGE_CLASS;
		Win.Reclass = false;
		Win.Slot = Slot;
		Win.Class = g_MSClassesOn ? Class : MSCLASS_NONE;
		Finish(pPlayer, Win); // refuses a slot that has a character
		return;
	}
	if (!stricmp(pszWhat, "delete"))
	{
		mscharslot_t Info;
		msstring Why;
		if (!MSChar_SlotInfo(pPlayer, Slot, Info))
			Said(pPlayer, UTIL_VarArgs("Slot %d is empty", Slot + 1));
		else if (HasCharacter(pPlayer) && pPlayer->m_CharacterNum == Slot)
			Said(pPlayer, "You are playing that character. Switch to another one first");
		else if (MSChar_Central(pPlayer))
		{
			Ask(pPlayer, "del", Slot); // the slots are told again once it is gone
			return;
		}
		else if (!MSCharLink_MayDelete(pPlayer, Info.Id.c_str(), Why))
			Said(pPlayer, Why.c_str());
		else if (!MSChar_DeleteSlot(pPlayer, Slot))
			Said(pPlayer, UTIL_VarArgs("Slot %d could not be deleted", Slot + 1));
		else
			Said(pPlayer, UTIL_VarArgs("The character in slot %d was deleted", Slot + 1));
		Open(pPlayer, Win, PAGE_SLOTS); // the slots again, as they are now
		return;
	}
}

// central.cpp: the player's slots have been told (again)
void MSCharWin_CentralShow(CBasePlayer *pPlayer)
{
	charwin_t &Win = s_Win[pPlayer->entindex()];
	if (!Chooses(pPlayer))
		return;
	Win.AutoAt = 0;
	Open(pPlayer, Win, PAGE_SLOTS);
}

// central.cpp: the character picked or made is the player's now; New: for the first time on an adventure
void MSCharWin_CentralLoaded(CBasePlayer *pPlayer, bool New)
{
	charwin_t &Win = s_Win[pPlayer->entindex()];
	if (New && Win.Made && g_MSClassesOn)
		MSClass_Set(pPlayer, Win.Class);
	if (New && Win.MadeBase && Win.Base == 1)
		MSClass_SetBase(pPlayer, Win.Base);
	Win.Made = Win.MadeBase = false;
	if (New)
		MSClassFx_GiveKit(pPlayer, g_MSClassesOn ? MSClass_Of(pPlayer) : MSCLASS_NONE);
	MSHost_CharacterSave(pPlayer);
	MSClassFx_Chosen(pPlayer);
	Win.AutoAt = 0;
	if (NeedsClass(pPlayer))
	{
		Open(pPlayer, Win, PAGE_CLASS, true);
		return;
	}
	Close(pPlayer, Win);
	Announce(pPlayer);
}

void MSCharWin_CentralNote(CBasePlayer *pPlayer, const char *pszText) { Said(pPlayer, pszText); }

// spawngate.cpp: the window is up (a class to pick), and the player is not brought into play under it
bool MSCharWin_Up(CBasePlayer *pPlayer) { return s_Win[pPlayer->entindex()].Open; }

// The characters' names for everybody's scoreboard: a change goes to all, and one who joined is told those there are, a few a
// frame
struct nametold_t
{
	char Name[32]; // as the others were told
	void *pBound;  // the stand-in At and Next are for
	float At;	   // when this player's game takes messages (0: not asked yet)
	int Next;	   // the next slot this player is told of
};
static nametold_t s_Told[MAXPLAYERS + 1];
static void TellName(CBasePlayer *pTo, int Slot)
{
	MESSAGE_BEGIN(MSG_ONE, s_MsgName, NULL, pTo->edict());
	WRITE_BYTE(Slot);
	WRITE_STRING(s_Told[Slot].Name);
	MESSAGE_END();
}
static void Names()
{
	if (s_MsgName <= 0)
		return;
	int Max = min(gpGlobals->maxClients, MAXPLAYERS);
	for (int idx = 1; idx <= Max; idx++)
	{
		CBasePlayer *pPlayer = WinPlayer(idx);
		char Name[32] = "";
		if (pPlayer && pPlayer->m_CharacterState == CHARSTATE_LOADED && !FBitSet(pPlayer->pev->flags, FL_FAKECLIENT)) // a bot has no character: its own name is shown
			_snprintf(Name, sizeof(Name) - 1, "%s", pPlayer->m_DisplayName.c_str());
		Name[sizeof(Name) - 1] = 0;
		if (!strcmp(Name, s_Told[idx].Name))
			continue;
		strcpy(s_Told[idx].Name, Name);
		for (int to = 1; to <= Max; to++) // those who are past this slot; the rest come to it
		{
			CBasePlayer *pTo = WinPlayer(to);
			if (pTo && s_Told[to].pBound == (void *)pTo && s_Told[to].Next > idx)
				TellName(pTo, idx);
		}
	}
	for (int to = 1; to <= Max; to++)
	{
		CBasePlayer *pTo = WinPlayer(to);
		nametold_t &Told = s_Told[to];
		if (Told.pBound != (void *)pTo)
		{
			Told.pBound = pTo;
			Told.At = gpGlobals->time + 3;
			Told.Next = 1;
		}
		if (!pTo || gpGlobals->time < Told.At || !NewScreen(pTo->edict()))
			continue;
		for (int Sent = 0; Told.Next <= Max && Sent < 4; Told.Next++)
			if (s_Told[Told.Next].Name[0])
			{
				TellName(pTo, Told.Next);
				Sent++;
			}
	}
}

// Every frame: a player who has just joined (in the server: a stand-in) gets the window once, alive or not; one still
// without a character (or with one made before classes) is reminded now and then
void MSCharWin_Think()
{
	if (s_pClasses)
		g_MSClassesOn = s_pClasses->value != 0;
	Names();
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = WinPlayer(idx);
		charwin_t &Win = s_Win[idx];
		if (Win.pBound != (void *)pPlayer)
		{
			memset(&Win, 0, sizeof(Win));
			Win.pBound = pPlayer;
			Win.AutoAt = gpGlobals->time + 1.5f; // the client takes panels a little after it joins (TellMode, plugin.cpp)
		}
		if (!Chooses(pPlayer) || Waits(pPlayer))
			continue;
		LookThink(pPlayer);
		LeaveThink(pPlayer, Win);
		if (Win.ResendAt && gpGlobals->time >= Win.ResendAt)
		{
			Win.ResendAt = 0;
			if (Win.Open && Win.Screen)
				SendScreen(pPlayer, Win, true);
		}
		bool Needs = !HasCharacter(pPlayer) || NeedsClass(pPlayer);
		if (!Needs || Win.Open)
			continue;
		if (Win.AutoAt)
		{
			if (gpGlobals->time >= Win.AutoAt) // alive or not: without a character a player spectates (spawngate.cpp)
			{
				Win.AutoAt = 0;
				Open(pPlayer, Win, HasCharacter(pPlayer) ? PAGE_CLASS : PAGE_SLOTS, HasCharacter(pPlayer));
			}
			continue;
		}
		if (gpGlobals->time >= Win.NextRemind || Win.NextRemind > gpGlobals->time + CHARWIN_REMIND)
		{
			Win.NextRemind = gpGlobals->time + CHARWIN_REMIND;
			MSNote_Center(pPlayer->edict(), HasCharacter(pPlayer) ? "Your character has no class yet. Type ts_character in the console\n"
																				  : "You have no character yet, so nothing is saved. Type ts_character in the console\n");
		}
	}
}

// A map's start: the client has closed every server panel, and the stand-ins are new
void MSCharWin_MapStart()
{
	memset(s_Win, 0, sizeof(s_Win));
	memset(s_Told, 0, sizeof(s_Told));
	memset(s_Look, 0, sizeof(s_Look));
}

void MSCharWin_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_Win[idx], 0, sizeof(charwin_t));
}
