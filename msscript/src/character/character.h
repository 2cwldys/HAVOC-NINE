// msscript: a player's character slots (character.cpp). Host-free: the harness and the plugin share it; the window that
// chooses among them is the plugin's (src/plugin/charwindow.cpp).
#pragma once

#define MSCHAR_SLOTS 3 // characters a player keeps, as Classic's three

struct mscharslot_t
{
	bool Exists;   // a file is there
	bool Readable; // and it reads
	int Level;	   // as the sheet's (SkillAvg)
	int Class;	   // MSCLASS_*, MSCLASS_NONE for a character made before classes
	msstring Title;
	// For the client's character screen (charwindow.cpp): the character's own name (Classic's m_DisplayName, the save's
	// Name), the map it was last saved on, the armour it wears and the weapons it holds (item scripts)
	msstring Name, Map;
	msstring Worn;
	msstringlist Wielded;
};
class CBasePlayer;
bool MSChar_SlotsOn();												 // the character window chooses (the plugin); else the first slot is loaded at once
bool MSChar_SlotInfo(CBasePlayer *pPlayer, int Slot, mscharslot_t &Info); // false: empty (or no id)
bool MSChar_LoadSlot(CBasePlayer *pPlayer, int Slot);					 // false: empty or unreadable, nothing changed
void MSChar_NewInSlot(CBasePlayer *pPlayer, int Slot, const char *pszName = NULL); // a new character there, saved; its name (NULL or "": the player's)
bool MSChar_DeleteSlot(CBasePlayer *pPlayer, int Slot);					 // its file (and backup) removed; never the loaded one's
extern bool g_MSCharSlotsOn;
