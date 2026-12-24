// msscript: what a character carries, as the cells of H9's inventory window. Ours. The rules are Apollo RP's
// ARP_Inventory's (HAVOC 9's docs/ARP_INVENTORY.txt, section 2): a cell is empty or holds one kind of item, up to
// that kind's stack; MOVE onto an empty cell moves, onto the same kind combines as far as the stack allows, onto
// another kind swaps; SPLIT takes some of a cell into an empty one; TIDY merges partial stacks and packs the cells.
#include "inc_weapondefs.h"
#include "Global.h"
#include "MSItemDefs.h"
#include "MSCharacter.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "inventory.h"
#include "rolls.h"
#include "implants.h"
#include <string>
#include <map>

bool MSScript_ReadText(const char *pszName, std::string &Out); // core/script.cpp
bool MSItemModels_Text(const char *pszScript, const char **ppszName, const char **ppszDesc); // plugin/itemmodels.cpp
const char *MSItemModels_Element(const char *pszScript);									 // plugin/itemmodels.cpp

//
// The kinds: read from the item scripts once, then kept
//
static std::map<std::string, msitemkind_t *> s_Kinds; // by script name, lower case; NULL: no such script
static mslist<msitemkind_t *> s_Numbered;

static std::string Lower(const char *psz)
{
	std::string s = psz ? psz : "";
	for (size_t i = 0; i < s.size(); i++)
		s[i] = (char)tolower((unsigned char)s[i]);
	return s;
}

// What a script says in its own lines, the first time each: name, desc, groupable, and its constants and variables
// (const and setvar: MELEE_STAT, BARMOR_PROTECTION, DRINK_TYPE...); then what it #includes, for what it left out
typedef std::map<std::string, std::string> fields_t;
static void ReadFields(const char *pszScript, fields_t &Fields, int Depth)
{
	std::string Text;
	if (Depth > 4 || !MSScript_ReadText(pszScript, Text))
		return;
	msstringlist Includes; // (this code base has no std::vector: Classic defines the name for its own list)
	size_t Pos = 0;
	while (Pos < Text.size())
	{
		size_t End = Text.find('\n', Pos);
		if (End == std::string::npos)
			End = Text.size();
		std::string Line = Text.substr(Pos, End - Pos);
		Pos = End + 1;
		size_t Comment = Line.find("//");
		if (Comment != std::string::npos)
			Line.erase(Comment);
		size_t a = Line.find_first_not_of(" \t\r");
		if (a == std::string::npos)
			continue;
		size_t b = Line.find_first_of(" \t\r", a);
		std::string Word = Lower(Line.substr(a, b == std::string::npos ? std::string::npos : b - a).c_str());
		std::string Rest;
		if (b != std::string::npos)
		{
			size_t c = Line.find_first_not_of(" \t\r", b);
			size_t d = Line.find_last_not_of(" \t\r");
			if (c != std::string::npos)
				Rest = Line.substr(c, d - c + 1);
		}
		if (Rest.empty())
			continue;
		if (Word == "name" || Word == "desc" || Word == "groupable")
		{
			if (!Fields.count(Word))
				Fields[Word] = Rest;
		}
		else if (Word == "const" || Word == "setvar" || Word == "setvard")
		{
			// "const MELEE_STAT  swordsmanship": the name, then its value (quotes taken off)
			size_t e = Rest.find_first_of(" \t");
			if (e == std::string::npos)
				continue;
			std::string Var = Rest.substr(0, e);
			size_t f = Rest.find_first_not_of(" \t", e);
			std::string Value = f == std::string::npos ? "" : Rest.substr(f);
			if (Value.size() >= 2 && Value[0] == '"' && Value[Value.size() - 1] == '"')
				Value = Value.substr(1, Value.size() - 2);
			if (!Fields.count(Var))
				Fields[Var] = Value;
		}
		else if (Word == "#include")
		{
			// "#include [flags] items/base_drink": the last word
			size_t Last = Rest.find_last_of(" \t]");
			Includes.add((Last == std::string::npos ? Rest : Rest.substr(Last + 1)).c_str());
		}
	}
	for (int i = 0; i < Includes.size(); i++)
		ReadFields(Includes[i], Fields, Depth + 1);
}

// A number as a script writes it: 12, 12%, 0.4, $rand(22,25) (its middle)
static float Number(const fields_t &Fields, const char *pszVar, float Default = 0)
{
	fields_t::const_iterator It = Fields.find(pszVar);
	if (It == Fields.end() || It->second.empty())
		return Default;
	const std::string &v = It->second;
	if (v.compare(0, 6, "$rand(") == 0)
	{
		float a = 0, b = 0;
		if (sscanf(v.c_str() + 6, "%f,%f", &a, &b) == 2)
			return (a + b) / 2;
		return Default;
	}
	if (!isdigit((unsigned char)v[0]) && v[0] != '-' && v[0] != '.')
		return Default; // another variable's name, or a $function: not known without running the script
	return (float)atof(v.c_str());
}
static msstring Word(const fields_t &Fields, const char *pszVar)
{
	fields_t::const_iterator It = Fields.find(pszVar);
	return It == Fields.end() ? msstring("") : msstring(Lower(It->second.c_str()).c_str());
}

// An element as the item's description names it ("Deals shock damage."): the setting's words for Classic's types, a gun's
// pierce Ballistic, a blade's piercing; NULL for none
static const char *ElementWord(const msstring &Type, bool Gun)
{
	msstring &t = const_cast<msstring &>(Type);
	if (!t.len())
		return NULL;
	if (t == "pierce")
		return Gun ? "ballistic" : "piercing";
	if (t == "lightning")
		return "shock";
	if (t == "fire")
		return "thermal";
	if (t == "cold")
		return "cryo";
	if (t == "slash")
		return "slashing";
	if (t == "blunt")
		return "blunt";
	return t.c_str();
}

const char *MSItem_HitType(const msitemkind_t *pKind, int bitsDamageType)
{
	if (!pKind || pKind->Type != MSITEM_WEAPON || !const_cast<msitemkind_t *>(pKind)->Element.len())
		return NULL;
	if (bitsDamageType & (1 << 26)) // TS's kung fu (DMG_TSCLOSECOMBAT: punches, kicks, a gun's butt): Martial Arts' blunt
		return NULL;
	bool Gun = pKind->TSWeapon > 0;
	int Bits = Gun ? (DMG_BULLET | DMG_BLAST) : (DMG_SLASH | DMG_CLUB);
	return (bitsDamageType & Bits) ? const_cast<msitemkind_t *>(pKind)->Element.c_str() : NULL;
}

const msitemkind_t *MSItem_Kind(const char *pszScript)
{
	std::string Key = Lower(pszScript);
	if (Key.compare(0, 6, "items/") == 0)
		Key.erase(0, 6);
	if (Key.empty())
		return NULL;
	std::map<std::string, msitemkind_t *>::iterator Found = s_Kinds.find(Key);
	if (Found != s_Kinds.end())
		return Found->second;

	std::string Path = "items/" + Key;
	std::string Text;
	msitemkind_t *pKind = NULL;
	if (MSScript_ReadText(Path.c_str(), Text))
	{
		fields_t Fields;
		ReadFields(Path.c_str(), Fields, 0);
		std::string Name = Fields.count("name") ? Fields["name"] : Key;
		size_t Bar = Name.find('|'); // Classic's "an|Apple": the article, then the name
		if (Bar != std::string::npos)
			Name = Name.substr(Bar + 1);
		std::string Desc = Fields.count("desc") ? Fields["desc"] : "No description.";
		const char *pszOurName, *pszOurDesc; // HAVOC 9's setting: our name for a Classic item (itemmodels.cpp)
		if (MSItemModels_Text(Key.c_str(), &pszOurName, &pszOurDesc))
			Name = pszOurName, Desc = pszOurDesc;
		pKind = new msitemkind_t;
		pKind->Script = Key.c_str();
		pKind->Name = Name.substr(0, 32).c_str(); // the window's limits: names 32, descriptions 120
		pKind->Desc = Desc.substr(0, 120).c_str();
		pKind->Stack = max(1, min((int)Number(Fields, "groupable", 1), 999));
		pKind->Number = s_Numbered.size() + 1;
		pKind->EquippedNumber = 0;

		// What it is, by what its script sets: a weapon names the skill it is used with, armour its protection,
		// a drink what it gives
		pKind->Type = MSITEM_OTHER;
		pKind->Skill = Word(Fields, "MELEE_STAT");
		pKind->DamageType = Word(Fields, "MELEE_DMG_TYPE");
		pKind->Damage = Number(Fields, "MELEE_DMG");
		pKind->DamageRange = Number(Fields, "MELEE_DMG_RANGE");
		pKind->LevelReq = (int)Number(Fields, "BASE_LEVEL_REQ");
		pKind->Protection = Number(Fields, "BARMOR_PROTECTION");
		pKind->DrinkType = Word(Fields, "DRINK_TYPE");
		pKind->DrinkAmount = Number(Fields, "DRINK_EFFECTAMT") * max(1.0f, Number(Fields, "DRINK_AMOUNT", 1));
		pKind->WorldModel = Fields.count("MODEL_WORLD") ? Fields["MODEL_WORLD"].c_str() : "";
		pKind->WorldBody = (int)Number(Fields, "MODEL_BODY_OFS");
		pKind->TSWeapon = (int)Number(Fields, "TS_WEAPON", -1);
		pKind->Blade = (int)Number(Fields, "BLADE_WEAPON", 0);
		// Classic's drain of a blow, 0.4 for a short sword and 1 for a club: 1 and 1.3 times the katana's
		pKind->BladeStamina = Number(Fields, "BLADE_STAMINA", Fields.count("MELEE_ENERGY") ? 0.8f + 0.5f * Number(Fields, "MELEE_ENERGY") : 1.0f);
		pKind->Ammo = Word(Fields, "GUN_AMMO");
		pKind->GunClass = Word(Fields, "GUN_CLASS");
		pKind->ArmorLook = Word(Fields, "ARMOR_LOOK");
		pKind->Belonging = Fields.count("BELONGING") ? Fields["BELONGING"].c_str() : "";
		// an implant's (implants.h): its script names its slot
		pKind->ImplantSlot = Fields.count("IMPLANT_SLOT") ? MSImplant_SlotById(Word(Fields, "IMPLANT_SLOT").c_str()) : -1;
		pKind->ImplantCost = max(1, (int)Number(Fields, "IMPLANT_COST", 1));
		pKind->ImplantActive = Number(Fields, "IMPLANT_ACTIVE") != 0;
		pKind->ImplantEffect = Word(Fields, "IMPLANT_EFFECT");
		pKind->ImplantLoad = max(0.0f, Number(Fields, "IMPLANT_LOAD"));
		pKind->ImplantCooldown = max(0.0f, Number(Fields, "IMPLANT_COOLDOWN"));
		pKind->ImplantDuration = max(0.0f, Number(Fields, "IMPLANT_DURATION"));
		if (Fields.count("IMPLANT_SLOT") && pKind->ImplantSlot < 0)
			ALERT(at_console, "msscript: items/%s names no slot msscript knows (IMPLANT_SLOT %s)\n", Key.c_str(), Fields["IMPLANT_SLOT"].c_str());
		if (pKind->TSWeapon > 0)
		{
			pKind->Skill = Word(Fields, "GUN_STAT");
			if (!pKind->Skill.len())
			{
				int GunSkill = SkillOfGunClass(pKind->GunClass);
				pKind->Skill = SkillStatList[(GunSkill >= 0 ? GunSkill : SKILL_PRIMARIES) - SKILL_FIRSTSKILL].DllName;
			}
		}
		if (pKind->ImplantSlot >= 0)
			pKind->Type = MSITEM_IMPLANT;
		else if (pKind->Skill.len() && pKind->Skill != "unused")
			pKind->Type = MSITEM_WEAPON;
		else if (pKind->Protection > 0)
			pKind->Type = MSITEM_ARMOR;
		else if (pKind->DrinkType.len())
			pKind->Type = MSITEM_DRINK;
		// Its element (MSItem_HitType): a gun's GUN_ELEMENT, a melee item's from our table; told at the description's end,
		// after its level (BASE_LEVEL_REQ: under it the item's hits do 60%, plugin/equip.cpp), so the player sees why
		if (pKind->Type == MSITEM_WEAPON)
		{
			const char *pszOurs = pKind->TSWeapon > 0 ? NULL : MSItemModels_Element(Key.c_str());
			pKind->Element = pszOurs ? msstring(pszOurs) : Word(Fields, "GUN_ELEMENT");
			std::string Said;
			int Skill = GetSkillStatByName(pKind->Skill);
			if (pKind->LevelReq > 0 && Skill >= 0)
				Said = std::string(" Needs ") + GetSkillName(Skill) + " " + GetSubSkillName(Skill, STATPROP_SKILL) + " " + std::to_string(pKind->LevelReq) + ".";
			if (const char *pszWord = ElementWord(pKind->Element, pKind->TSWeapon > 0))
				Said += std::string(" Deals ") + pszWord + " damage.";
			if (Said.size())
			{
				if (Desc.size() && !strchr(".!?", Desc[Desc.size() - 1])) // Classic's descriptions often end with no stop
					Desc += ".";
				pKind->Desc = (Desc.substr(0, 120 - Said.size()) + Said).c_str();
			}
		}
		// An implant's slot and cost, and an active's load and wait, at the description's end (implants.cpp)
		if (pKind->Type == MSITEM_IMPLANT)
		{
			std::string Said = std::string(" ") + MSImplant_KindText(pKind).c_str();
			if (Desc.size() && !strchr(".!?", Desc[Desc.size() - 1]))
				Desc += ".";
			pKind->Desc = (Desc.substr(0, Said.size() < 120 ? 120 - Said.size() : 0) + Said).substr(0, 120).c_str();
		}
		// What its copies may roll (rolls.cpp): ROLL_STATS, ROLL_PERKS, ROLL_EXOTIC, ROLL_BASE
		MSRoll_ReadKind(pKind, Word(Fields, "ROLL_STATS"), Word(Fields, "ROLL_PERKS"), Word(Fields, "ROLL_EXOTIC"), (int)Number(Fields, "ROLL_BASE"));
		s_Numbered.add(pKind);
	}
	s_Kinds[Key] = pKind;
	return pKind;
}

// An equipped item's own entry in the window's catalog: the same item, "(equipped)" after its name. H9's window has
// no places for what is held and worn, so an equipped item keeps its cell and shows as this
int MSItem_EquippedNumber(const msitemkind_t *pConstKind)
{
	msitemkind_t *pKind = const_cast<msitemkind_t *>(pConstKind);
	if (!pKind)
		return 0;
	if (!pKind->EquippedNumber)
	{
		msitemkind_t *pShown = new msitemkind_t(*pKind);
		std::string Name = pKind->Name.c_str();
		pShown->Name = (Name.substr(0, 32 - 11) + " (equipped)").c_str();
		pShown->Number = s_Numbered.size() + 1;
		pShown->EquippedNumber = pShown->Number;
		s_Numbered.add(pShown);
		pKind->EquippedNumber = pShown->Number;
	}
	return pKind->EquippedNumber;
}
const msitemkind_t *MSItem_ByNumber(int Number)
{
	// a plain kind numbered past MSINV_ROLLED_FIRST would be taken for a rolled cell's entry: not shown
	return Number >= 1 && Number < MSINV_ROLLED_FIRST && Number <= (int)s_Numbered.size() ? s_Numbered[Number - 1] : NULL;
}

//
// The cells
//
// msstring has no const c_str
static const char *Str(const msstring &s) { return const_cast<msstring &>(s).c_str(); }
static int StackOf(const char *Kind)
{
	const msitemkind_t *pKind = MSItem_Kind(Kind);
	return pKind ? pKind->Stack : 1;
}
static bool Valid(CBasePlayer *pPlayer, int Cell) { return Cell >= 0 && Cell < (int)pPlayer->m_Inventory.size(); }
static void Empty(CBasePlayer::invcell_t &Cell)
{
	Cell.Kind = "";
	Cell.Count = 0;
	Cell.Roll = Cell.State = 0;
	Cell.Shared = 0;
}

int MSItem_Slot(const msitemkind_t *pConstKind)
{
	if (!pConstKind || pConstKind->Type != MSITEM_WEAPON)
		return -1;
	msitemkind_t *pKind = const_cast<msitemkind_t *>(pConstKind);
	if (pKind->TSWeapon > 0)
	{
		if (pKind->GunClass == "special" || pKind->GunClass == "energy")
			return MSSLOT_SPECIAL;
		if (pKind->GunClass == "heavy")
			return MSSLOT_HEAVY;
		return MSSLOT_PRIMARY; // sidearm, primary, or a class not known
	}
	if (pKind->Skill == "archery" || pKind->Skill == "spellcasting" || pKind->Skill == "parry")
		return -1;
	return MSSLOT_MELEE;
}

int MSInv_SlotOf(CBasePlayer *pPlayer, int Cell)
{
	for (int s = 0; Cell >= 0 && s < MSSLOTS; s++)
		if (pPlayer->m_SlotCell[s] == Cell)
			return s;
	return -1;
}

int MSInv_FreeSlot(CBasePlayer *pPlayer, const msitemkind_t *pKind)
{
	int Slot = MSItem_Slot(pKind);
	if (Slot < 0 || pPlayer->m_SlotCell[Slot] < 0)
		return Slot;
	for (int s = MSSLOT_EXTRA; s < MSSLOTS; s++)
		if (pPlayer->m_SlotCell[s] < 0)
			return s;
	return -1;
}

unsigned MSInv_State(CBasePlayer *pPlayer, int Cell)
{
	return Valid(pPlayer, Cell) && pPlayer->m_Inventory[Cell].Count > 0 ? pPlayer->m_Inventory[Cell].State : 0;
}

msstring MSState_Text(const msitemkind_t *pKind, unsigned State)
{
	static const char *Mounted[4] = {"silencer", "laser sight", "flashlight", "scope"};
	std::string Text;
	if (pKind && pKind->Type == MSITEM_IMPLANT) // no wear, no attachments: bit 0 is whether it is installed
		return MSState_Installed(pKind, State) ? "Installed. " : "";
	if (pKind && MSSTATE_WEAR(State))
		Text = "Condition " + std::to_string(MSState_Condition(State)) + "%. ";
	std::string With;
	for (int b = 0; b < 4 && pKind && pKind->TSWeapon > 0; b++)
		if (State & (1u << b))
			With += (With.empty() ? "With " : ", ") + std::string(Mounted[b]);
	if (!With.empty())
		Text += With + ". ";
	return Text.c_str();
}

bool MSInv_Installed(CBasePlayer *pPlayer, int Cell)
{
	return Valid(pPlayer, Cell) && pPlayer->m_Inventory[Cell].Count > 0 && MSState_Installed(MSItem_Kind(pPlayer->m_Inventory[Cell].Kind), pPlayer->m_Inventory[Cell].State);
}

bool MSInv_Equipped(CBasePlayer *pPlayer, int Cell)
{
	return Cell >= 0 && (MSInv_SlotOf(pPlayer, Cell) >= 0 || pPlayer->m_WornCell == Cell);
}

void MSInv_New(CBasePlayer *pPlayer)
{
	for (int s = 0; s < MSSLOTS; s++)
		pPlayer->m_SlotCell[s] = -1;
	pPlayer->m_WornCell = -1;
	pPlayer->m_Inventory.clearitems();
	for (int i = 0; i < MSINV_CELLS; i++)
	{
		CBasePlayer::invcell_t Cell;
		Empty(Cell);
		pPlayer->m_Inventory.add(Cell);
	}
}

void MSInv_Grow(CBasePlayer *pPlayer, int Cells)
{
	while ((int)pPlayer->m_Inventory.size() < min(Cells, MSINV_CELLS_MAX))
	{
		CBasePlayer::invcell_t Cell;
		Empty(Cell);
		pPlayer->m_Inventory.add(Cell);
	}
}

int (*g_pfnMSGiveBelonging)(CBasePlayer *pPlayer, const char *pszItem, int Count) = NULL;
int (*g_pfnMSGearGive)(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count) = NULL;
void (*g_pfnMSGearTake)(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count) = NULL;
bool g_MSGearOn = false;

int MSInv_Give(CBasePlayer *pPlayer, const char *pszKind, int Count)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	if (!pKind || Count <= 0)
		return 0;
	if (Str(pKind->Belonging)[0])
	{
		int Got = g_pfnMSGiveBelonging ? g_pfnMSGiveBelonging(pPlayer, Str(pKind->Belonging), Count) : 0; // max is a macro: it would give twice
		return max(0, Got);
	}
	int Given = g_pfnMSGearGive ? g_pfnMSGearGive(pPlayer, Str(pKind->Script), 0, 0, Count) : -1;
	if (Given >= 0)
		return Given;
	Given = 0;
	// partial stacks of the kind first, in cell order, then empty cells
	for (int pass = 0; pass < 2 && Given < Count; pass++)
		for (int i = 0; i < (int)pPlayer->m_Inventory.size() && Given < Count; i++)
		{
			CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
			bool Ours = Cell.Count > 0 && !Cell.Roll && !Cell.State && Cell.Kind == Str(pKind->Script); // a rolled copy never takes more
			if (pass == 0 ? !Ours : Cell.Count > 0)
				continue;
			if (pass == 1)
			{
				Empty(Cell);
				Cell.Kind = pKind->Script;
			}
			int Put = min(Count - Given, pKind->Stack - Cell.Count);
			Cell.Count += Put;
			Given += Put;
		}
	return Given;
}

int MSInv_GiveRolled(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	if (!pKind)
		return -1;
	int Given = g_pfnMSGearGive ? g_pfnMSGearGive(pPlayer, Str(pKind->Script), Roll, State, 1) : -1;
	if (Given == 0)
		return -1;
	if (Given > 0)
	{
		// the copy it is: one that is not equipped, the last one there is
		int Cell = -1;
		for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		{
			CBasePlayer::invcell_t &C = pPlayer->m_Inventory[i];
			if (C.Count > 0 && C.Roll == Roll && C.State == State && C.Kind == Str(pKind->Script) && (Cell < 0 || !MSInv_Equipped(pPlayer, i)))
				Cell = i;
		}
		return max(Cell, 0);
	}
	if (!Roll && !State)
	{
		for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
			if (pPlayer->m_Inventory[i].Count > 0 && !pPlayer->m_Inventory[i].Roll && !pPlayer->m_Inventory[i].State && pPlayer->m_Inventory[i].Kind == Str(pKind->Script) &&
				pPlayer->m_Inventory[i].Count < pKind->Stack)
			{
				pPlayer->m_Inventory[i].Count++;
				return i;
			}
	}
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		if (!pPlayer->m_Inventory[i].Count)
		{
			pPlayer->m_Inventory[i].Kind = pKind->Script;
			pPlayer->m_Inventory[i].Count = 1;
			pPlayer->m_Inventory[i].Roll = Roll;
			pPlayer->m_Inventory[i].State = State;
			pPlayer->m_Inventory[i].Shared = 0;
			return i;
		}
	return -1;
}

unsigned MSInv_Roll(CBasePlayer *pPlayer, int Cell)
{
	return Valid(pPlayer, Cell) && pPlayer->m_Inventory[Cell].Count > 0 ? pPlayer->m_Inventory[Cell].Roll : 0;
}

// The window's entries for rolled cells: per player and cell, built when asked (a few at a time: the callers use one
// at once), named by tier and described by the roll
int MSInv_ShownNumber(CBasePlayer *pPlayer, int i)
{
	if (!Valid(pPlayer, i) || pPlayer->m_Inventory[i].Count < 1 || i >= MSINV_CELLS)
		return 0;
	CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
	const msitemkind_t *pKind = MSItem_Kind(Cell.Kind);
	if (!pKind)
		return 0;
	if (MSRoll_Tier(Cell.Roll) >= 0)
		return MSINV_ROLLED_FIRST + i + (MSInv_Equipped(pPlayer, i) ? MSINV_CELLS : 0);
	int Number = MSInv_Equipped(pPlayer, i) ? MSItem_EquippedNumber(pKind) : pKind->Number;
	return Number < MSINV_ROLLED_FIRST ? Number : 0;
}
const msitemkind_t *MSInv_Shown(CBasePlayer *pPlayer, int Number)
{
	if (Number < MSINV_ROLLED_FIRST || Number >= MSINV_ROLLED_FIRST + 2 * MSINV_CELLS)
		return MSItem_ByNumber(Number);
	int i = (Number - MSINV_ROLLED_FIRST) % MSINV_CELLS;
	bool Equipped = Number >= MSINV_ROLLED_FIRST + MSINV_CELLS;
	if (!pPlayer || !Valid(pPlayer, i) || pPlayer->m_Inventory[i].Count < 1)
		return NULL;
	CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
	const msitemkind_t *pKind = MSItem_Kind(Cell.Kind);
	if (!pKind || MSRoll_Tier(Cell.Roll) < 0)
		return NULL;
	static msitemkind_t *s_Ring[4];
	static int s_Next;
	msitemkind_t *&pShown = s_Ring[s_Next++ & 3];
	if (!pShown)
		pShown = new msitemkind_t(*pKind);
	else
		*pShown = *pKind;
	pShown->Name = MSRoll_Name(pKind, Cell.Roll, Equipped ? 11 : 0) + (Equipped ? " (equipped)" : "");
	pShown->Desc = MSRoll_Desc(pKind, Cell.Roll);
	pShown->Number = Number;
	pShown->EquippedNumber = Equipped ? Number : 0;
	pShown->Stack = 1;
	return pShown;
}

int MSInv_Count(CBasePlayer *pPlayer, const char *pszKind)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	int Count = 0;
	for (int i = 0; pKind && i < (int)pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0 && pPlayer->m_Inventory[i].Kind == Str(pKind->Script))
			Count += pPlayer->m_Inventory[i].Count;
	return Count;
}

bool MSInv_Move(CBasePlayer *pPlayer, int From, int To, msstring &Why)
{
	if (!Valid(pPlayer, From) || !Valid(pPlayer, To) || From == To || !pPlayer->m_Inventory[From].Count)
	{
		Why = "That cannot be moved there.";
		return false;
	}
	CBasePlayer::invcell_t &A = pPlayer->m_Inventory[From], &B = pPlayer->m_Inventory[To];
	// a rolled copy, or a kind that does not stack, never combines: it swaps
	if (B.Count && B.Kind == A.Kind.c_str() && !A.Roll && !B.Roll && !A.State && !B.State && StackOf(B.Kind) > 1)
	{
		int Put = min(A.Count, StackOf(B.Kind) - B.Count);
		if (Put <= 0)
		{
			Why = "That stack is full.";
			return false;
		}
		int Shared = min(A.Shared, Put);
		B.Count += Put;
		B.Shared += Shared;
		A.Count -= Put;
		A.Shared -= Shared;
		if (!A.Count)
			Empty(A);
		return true;
	}
	CBasePlayer::invcell_t Was = B; // an empty cell takes it, another kind swaps
	B = A;
	A = Was;
	// what is held or worn goes with its item
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int &Held = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		Held = Held == From ? To : Held == To ? From : Held;
	}
	return true;
}

bool MSInv_Split(CBasePlayer *pPlayer, int Cell, int Count, int To, msstring &Why)
{
	if (!Valid(pPlayer, Cell) || Count < 1 || Count >= pPlayer->m_Inventory[Cell].Count)
	{
		Why = "That cannot be split.";
		return false;
	}
	if (To < 0 || To == 255)
		for (int i = 0; i < (int)pPlayer->m_Inventory.size() && (To < 0 || To == 255); i++)
			if (!pPlayer->m_Inventory[i].Count)
				To = i;
	if (!Valid(pPlayer, To) || pPlayer->m_Inventory[To].Count)
	{
		Why = To < 0 || To == 255 ? "Your inventory is full." : "That cell is not empty.";
		return false;
	}
	pPlayer->m_Inventory[To].Kind = pPlayer->m_Inventory[Cell].Kind;
	pPlayer->m_Inventory[To].Count = Count;
	pPlayer->m_Inventory[To].Roll = pPlayer->m_Inventory[To].State = 0; // only stacks split, and a rolled copy is never one
	pPlayer->m_Inventory[To].Shared = min(pPlayer->m_Inventory[Cell].Shared, Count);
	pPlayer->m_Inventory[Cell].Count -= Count;
	pPlayer->m_Inventory[Cell].Shared -= pPlayer->m_Inventory[To].Shared;
	return true;
}

void MSInv_Tidy(CBasePlayer *pPlayer)
{
	// each plain kind's total, in the order the kinds first appear, and each rolled copy on its own (From: its cell);
	// then full stacks and the rest, from cell 0
	mslist<CBasePlayer::invcell_t> Totals;
	mslist<int> From;
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
	{
		CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
		if (!Cell.Count)
			continue;
		if (Cell.Roll || Cell.State)
		{
			Totals.add(Cell);
			From.add(i);
			continue;
		}
		int t = 0;
		while (t < (int)Totals.size() && (Totals[t].Roll || Totals[t].State || Totals[t].Kind != Cell.Kind.c_str()))
			t++;
		if (t == (int)Totals.size())
		{
			CBasePlayer::invcell_t Total = Cell;
			Total.Count = Total.Shared = 0;
			Totals.add(Total);
			From.add(-1);
		}
		Totals[t].Count += Cell.Count;
		Totals[t].Shared += Cell.Shared;
	}
	// what is held and worn: a rolled copy follows its cell; a plain one is found again by its kind (a weapon and
	// armour never stack, so the first plain one of its kind)
	int WasSlot[MSSLOTS], WasWorn = pPlayer->m_WornCell;
	msstring Wielded[MSSLOTS];
	for (int s = 0; s < MSSLOTS; s++)
	{
		WasSlot[s] = pPlayer->m_SlotCell[s];
		Wielded[s] = Valid(pPlayer, WasSlot[s]) && !pPlayer->m_Inventory[WasSlot[s]].Roll && !pPlayer->m_Inventory[WasSlot[s]].State ? pPlayer->m_Inventory[WasSlot[s]].Kind : msstring("");
	}
	msstring Worn = Valid(pPlayer, WasWorn) && !pPlayer->m_Inventory[WasWorn].Roll && !pPlayer->m_Inventory[WasWorn].State ? pPlayer->m_Inventory[WasWorn].Kind : msstring("");
	int Cells = pPlayer->m_Inventory.size();
	MSInv_New(pPlayer);
	MSInv_Grow(pPlayer, Cells);
	int Next = 0;
	for (int t = 0; t < (int)Totals.size() && Next < Cells; t++)
	{
		if (From[t] >= 0)
		{
			pPlayer->m_Inventory[Next] = Totals[t];
			for (int s = 0; s < MSSLOTS; s++)
				if (WasSlot[s] == From[t])
					pPlayer->m_SlotCell[s] = Next;
			if (WasWorn == From[t])
				pPlayer->m_WornCell = Next;
			Next++;
			continue;
		}
		for (int Left = Totals[t].Count, Stack = StackOf(Totals[t].Kind); Left > 0 && Next < Cells; Next++)
		{
			pPlayer->m_Inventory[Next].Kind = Totals[t].Kind;
			pPlayer->m_Inventory[Next].Count = min(Left, Stack);
			pPlayer->m_Inventory[Next].Shared = min(Totals[t].Shared, pPlayer->m_Inventory[Next].Count);
			Totals[t].Shared -= pPlayer->m_Inventory[Next].Shared;
			Left -= pPlayer->m_Inventory[Next].Count;
		}
	}
	for (int i = Cells - 1; i >= 0; i--)
	{
		if (pPlayer->m_Inventory[i].Roll || pPlayer->m_Inventory[i].State)
			continue;
		for (int s = 0; s < MSSLOTS; s++)
			if (Wielded[s].len() && pPlayer->m_Inventory[i].Kind == Str(Wielded[s]))
				pPlayer->m_SlotCell[s] = i;
		if (Worn.len() && pPlayer->m_Inventory[i].Kind == Str(Worn))
			pPlayer->m_WornCell = i;
	}
}

// Takes some of a cell (used, dropped): what is held or worn and is gone, is no longer
void MSInv_TakeCell(CBasePlayer *pPlayer, int Cell, int Count)
{
	if (!Valid(pPlayer, Cell) || Count < 1 || pPlayer->m_Inventory[Cell].Count < 1)
		return;
	CBasePlayer::invcell_t Was = pPlayer->m_Inventory[Cell];
	MSInv_LowerCell(pPlayer, Cell, Count);
	if (g_pfnMSGearTake)
		g_pfnMSGearTake(pPlayer, Was.Kind, Was.Roll, Was.State, min(Count, Was.Count));
}
// The quest that keeps what was equipped among Apollo RP's items while they are away (QUEST_EQUIP_AWAY)
static msstring *AwayQuest(CBasePlayer *pPlayer, bool Make)
{
	for (int q = 0; q < pPlayer->m_Quests.size(); q++)
		if (pPlayer->m_Quests[q].Name == QUEST_EQUIP_AWAY)
			return &pPlayer->m_Quests[q].Data;
	if (!Make)
		return NULL;
	quest_t Quest;
	Quest.Name = QUEST_EQUIP_AWAY;
	Quest.Data = "";
	pPlayer->m_Quests.add(Quest);
	return &pPlayer->m_Quests[pPlayer->m_Quests.size() - 1].Data;
}
// Its entries, place by place: what is kept for a place that has none keeps
static void AwayRead(CBasePlayer *pPlayer, msstring Kept[MSSLOTS + 1])
{
	for (int e = 0; e <= MSSLOTS; e++)
		Kept[e] = "";
	msstring *pData = AwayQuest(pPlayer, false);
	if (!pData)
		return;
	char sz[512];
	_snprintf(sz, sizeof(sz) - 1, "%s", pData->c_str());
	sz[sizeof(sz) - 1] = 0;
	for (char *p = strtok(sz, " "); p; p = strtok(NULL, " "))
	{
		char *pEq = strchr(p, '=');
		int e = pEq ? atoi(p) : -1;
		if (e >= 0 && e <= MSSLOTS && pEq[1] && strchr(pEq + 1, '#'))
			Kept[e] = pEq + 1;
	}
}
msstring MSInv_Away(CBasePlayer *pPlayer, int Place, unsigned &Roll, unsigned &State)
{
	Roll = State = 0;
	msstring Kept[MSSLOTS + 1];
	AwayRead(pPlayer, Kept);
	if (Place < 0 || Place > MSSLOTS || !Kept[Place].len())
		return "";
	char sz[96];
	_snprintf(sz, sizeof(sz) - 1, "%s", Kept[Place].c_str());
	sz[sizeof(sz) - 1] = 0;
	char *pHash = strchr(sz, '#');
	*pHash = 0;
	char *pEnd = NULL;
	Roll = (unsigned)strtoul(pHash + 1, &pEnd, 16);
	State = pEnd && *pEnd == '-' ? (unsigned)strtoul(pEnd + 1, NULL, 16) & 255 : 0;
	return sz;
}
void MSInv_AwayClear(CBasePlayer *pPlayer)
{
	if (msstring *pData = AwayQuest(pPlayer, false))
		*pData = "";
}
msstring MSInv_EquipSig(CBasePlayer *pPlayer)
{
	msstring Sig;
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int Cell = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		if (!Valid(pPlayer, Cell) || pPlayer->m_Inventory[Cell].Count < 1)
			continue;
		char sz[96];
		_snprintf(sz, sizeof(sz) - 1, "%d=%s#%x ", e, pPlayer->m_Inventory[Cell].Kind.c_str(), pPlayer->m_Inventory[Cell].Roll);
		sz[sizeof(sz) - 1] = 0;
		if (Sig.len() + strlen(sz) < MSSTRING_SIZE - 1)
			Sig += sz;
	}
	return Sig;
}

void MSInv_DropShared(CBasePlayer *pPlayer)
{
	// what is equipped among them is kept, place by place, for when they are back
	msstring Kept[MSSLOTS + 1];
	AwayRead(pPlayer, Kept);
	bool Any = false;
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int Cell = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		if (!Valid(pPlayer, Cell) || pPlayer->m_Inventory[Cell].Count < 1 || pPlayer->m_Inventory[Cell].Shared < 1)
			continue;
		char sz[96];
		_snprintf(sz, sizeof(sz) - 1, "%s#%x-%x", pPlayer->m_Inventory[Cell].Kind.c_str(), pPlayer->m_Inventory[Cell].Roll, pPlayer->m_Inventory[Cell].State & 255);
		sz[sizeof(sz) - 1] = 0;
		Kept[e] = sz;
		Any = true;
	}
	if (Any)
	{
		msstring Data;
		for (int e = 0; e <= MSSLOTS; e++)
			if (Kept[e].len() && Data.len() + Kept[e].len() + 4 < MSSTRING_SIZE - 1) // a quest's data is an msstring
			{
				char sz[8];
				_snprintf(sz, sizeof(sz) - 1, "%d=", e);
				sz[sizeof(sz) - 1] = 0;
				Data += (Data.len() ? msstring(" ") : msstring("")) + sz + Kept[e].c_str();
			}
		*AwayQuest(pPlayer, true) = Data;
	}
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0 && pPlayer->m_Inventory[i].Shared > 0)
			MSInv_LowerCell(pPlayer, i, pPlayer->m_Inventory[i].Shared);
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		pPlayer->m_Inventory[i].Shared = 0;
}
void MSInv_LowerCell(CBasePlayer *pPlayer, int Cell, int Count)
{
	if (!Valid(pPlayer, Cell))
		return;
	CBasePlayer::invcell_t &C = pPlayer->m_Inventory[Cell];
	C.Count -= min(Count, C.Count);
	C.Shared = min(C.Shared, C.Count);
	if (C.Count > 0)
		return;
	Empty(C);
	for (int s = 0; s < MSSLOTS; s++)
		if (pPlayer->m_SlotCell[s] == Cell)
			pPlayer->m_SlotCell[s] = -1;
	if (pPlayer->m_WornCell == Cell)
		pPlayer->m_WornCell = -1;
}

//
// The character file
//
static void Restore(CBasePlayer *pPlayer, genericitem_full_t &Item)
{
	msstring Kind = Item.Name.c_str();
	int Count = FBitSet(Item.Properties, ITEM_GROUPABLE) ? max((int)Item.Quantity, 1) : 1;
	int Cell = (int)Item.ID;
	// A rolled copy (rolls.h): its roll in Classic's quality fields, saved with ITEM_PERISHABLE. Anything else (an old
	// save, a Classic character's items, a roll this code cannot read) is plain
	unsigned Roll = 0;
	if (FBitSet(Item.Properties, ITEM_PERISHABLE) && !FBitSet(Item.Properties, ITEM_GROUPABLE))
	{
		Roll = (unsigned)(unsigned short)Item.Quality | ((unsigned)(unsigned short)Item.MaxQuality << 16);
		if (MSRoll_Tier(Roll) < 0)
			Roll = 0;
	}
	// Its state, in Classic's hand byte, which is at most 4 in a file of Classic's: only a gun has attachments
	const msitemkind_t *pSaved = MSItem_Kind(Kind);
	unsigned State = FBitSet(Item.Properties, ITEM_GROUPABLE) ? 0 : (unsigned)Item.Hand;
	if (!FBitSet(Item.Location, MSINV_SAVED_OURS) || (pSaved && pSaved->TSWeapon <= 0 && pSaved->Type != MSITEM_IMPLANT))
		State &= ~(unsigned)MSSTATE_ATTACH; // an implant keeps bit 0, installed (MSSTATE_INSTALLED)
	int Shared = FBitSet(Item.Location, MSINV_SAVED_OURS) ? min((Item.Location >> MSINV_SAVED_SHARED_SHIFT) & MSINV_SAVED_SHARED_MAX, Count) : 0;
	if (Roll)
	{
		Count = 1;
		if (!Valid(pPlayer, Cell) || pPlayer->m_Inventory[Cell].Count)
		{
			Cell = MSInv_GiveRolled(pPlayer, Kind, Roll, State); // a cell taken twice: the first empty one
			if (Cell < 0)
				ALERT(at_console, "msscript: %s's %s did not fit in the inventory\n", STRING(pPlayer->pev->netname), Kind.c_str());
			else
			{
				pPlayer->m_Inventory[Cell].Shared = min(Shared, 1);
				int Slot = MSInv_FreeSlot(pPlayer, MSItem_Kind(Kind));
				if (FBitSet(Item.Location, MSINV_SAVED_WIELDED) && Slot >= 0)
					pPlayer->m_SlotCell[Slot] = Cell;
				if (FBitSet(Item.Location, MSINV_SAVED_WORN))
					pPlayer->m_WornCell = Cell;
			}
			return;
		}
	}
	if (Valid(pPlayer, Cell) && !pPlayer->m_Inventory[Cell].Count && Kind.len())
	{
		pPlayer->m_Inventory[Cell].Kind = Kind; // as it was left: kept even when its script is gone, so a save loses nothing
		pPlayer->m_Inventory[Cell].Count = Count;
		pPlayer->m_Inventory[Cell].Roll = Roll;
		pPlayer->m_Inventory[Cell].State = State;
		pPlayer->m_Inventory[Cell].Shared = Shared;
		int Slot = MSInv_FreeSlot(pPlayer, MSItem_Kind(Kind)); // a saved weapon in hand: back in its slot, or in an extra one
		if (FBitSet(Item.Location, MSINV_SAVED_WIELDED) && Slot >= 0)
			pPlayer->m_SlotCell[Slot] = Cell;
		if (FBitSet(Item.Location, MSINV_SAVED_WORN))
			pPlayer->m_WornCell = Cell;
	}
	else if (MSInv_Give(pPlayer, Kind, Count) < Count) // a Classic character's items, or a cell taken twice
		ALERT(at_console, "msscript: %s's %s did not fit in the inventory\n", STRING(pPlayer->pev->netname), Kind.c_str());
	for (int i = 0; i < Item.ContainerItems.size(); i++) // what a Classic pack held is carried loose
		Restore(pPlayer, Item.ContainerItems[i]);
}
void MSInv_FromSave(CBasePlayer *pPlayer, mslist<genericitem_full_t> &Items)
{
	MSInv_New(pPlayer);
	for (int i = 0; i < Items.size(); i++)
	{
		genericitem_full_t &Item = Items[i];
		Item.ID = FBitSet(Item.Properties, ITEM_CONTAINER) ? (ulong)-1 : Item.ID;
		if (FBitSet(Item.Location, MSINV_SAVED_OURS) && Item.ID < MSINV_CELLS_MAX)
			MSInv_Grow(pPlayer, (int)Item.ID + 1);
		Restore(pPlayer, Item);
	}
}

// Classic's ReadItem1 for CHARDATA_ITEMS2, written: name, properties, location, hand, id, the group's amount
void MSInv_WriteSave(CPlayer_DataBuffer &File, CBasePlayer *pPlayer)
{
	int Items = 0;
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		Items += pPlayer->m_Inventory[i].Count > 0 ? 1 : 0;
	File.WriteByte(min(Items, 255)); //[BYTE]
	for (int i = 0, Written = 0; i < (int)pPlayer->m_Inventory.size() && Written < 255; i++)
	{
		CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
		if (Cell.Count <= 0)
			continue;
		bool Rolled = MSRoll_Tier(Cell.Roll) >= 0; // a rolled copy: one, its roll in the quality fields
		bool Group = !Rolled && (Cell.Count > 1 || StackOf(Cell.Kind) > 1);
		File.WriteString(Cell.Kind);					 //[STRING]
		File.WriteShort(Group ? ITEM_GROUPABLE : Rolled ? ITEM_PERISHABLE : 0); //[SHORT] properties
		File.WriteShort((short)(MSINV_SAVED_OURS | (MSInv_SlotOf(pPlayer, i) >= 0 ? MSINV_SAVED_WIELDED : 0) | (i == pPlayer->m_WornCell ? MSINV_SAVED_WORN : 0) |
								(max(0, min(Cell.Shared, MSINV_SAVED_SHARED_MAX)) << MSINV_SAVED_SHARED_SHIFT))); //[SHORT] location: carried, held, worn; how many are Apollo RP's
		File.WriteByte(Group ? 0 : Cell.State & 255);	 //[BYTE] hand: here its state
		File.WriteInt(i);								 //[INT] the item's id: here its cell
		if (Rolled)
		{
			File.WriteShort((short)(Cell.Roll & 0xFFFF)); //[SHORT] Quality: the roll's low half
			File.WriteShort((short)(Cell.Roll >> 16));	  //[SHORT] MaxQuality: its high half
		}
		if (Group)
			File.WriteShort(Cell.Count); //[SHORT]
		Written++;
	}
}
