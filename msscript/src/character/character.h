// msscript: a player's character slots (character.cpp). Host-free: the harness and the plugin share it; the window that
// chooses among them is the plugin's (src/plugin/charwindow.cpp).
#pragma once

#define MSCHAR_SLOTS 3	   // characters a player keeps on this server, as Classic's three
#define MSCHAR_SLOTS_MAX 8 // and the most a central player can have (h9web arp.js)

struct mscharslot_t
{
	bool Exists;   // a file is there
	bool Readable; // and it reads
	int Level;	   // as the sheet's (SkillAvg)
	int Class;	   // MSCLASS_*, MSCLASS_NONE for a character made before classes
	int Gender;	   // gender_e
	int Base;	   // its base look: 0 or 1 (classes.h MSClass_PlainModel)
	msstring Title;
	// For the client's character screen (charwindow.cpp): the character's own name (Classic's m_DisplayName, the save's
	// Name), the map it was last saved on, the armour it wears and the weapons it holds (item scripts)
	msstring Name, Map;
	msstring Worn;
	msstringlist Wielded;
	msstring Id;   // which character it is, for good (MSChar_Id); "" for a central one
	msstring Hand; // the third-person model in its hands when it was last saved, "-" for empty hands, "" when that is not known
	msstring Look; // the player model it wore in the world when last saved (MSChar_SetLook), "" when that is not known
};
class CBasePlayer;
bool MSChar_SlotsOn();												 // the character window chooses (the plugin); else the first slot is loaded at once
bool MSChar_SlotInfo(CBasePlayer *pPlayer, int Slot, mscharslot_t &Info); // false: empty (or no id)
bool MSChar_LoadSlot(CBasePlayer *pPlayer, int Slot);					 // false: empty or unreadable, nothing changed
void MSChar_NewInSlot(CBasePlayer *pPlayer, int Slot, const char *pszName = NULL, int Gender = 0, int Base = 0); // a new character there, saved; its name (NULL or "": the player's), its gender_e, its base look
bool MSChar_DeleteSlot(CBasePlayer *pPlayer, int Slot);					 // its file (and backup) removed; never the loaded one's
extern bool g_MSCharSlotsOn;

// Central characters. On a server that keeps its players' characters in HAVOC 9's central database (ARP_H9Central, docs/ARP_CENTRAL.txt), the plugin
// owns them: it tells this one a player's slots, which the character window shows, and hands it the adventure part of the one that was claimed. Such a
// character is never read from or written to msscript/save: its part goes back to the plugin in msscript/central/p<player>.txt, at every save:
//   the token the part was loaded with
//   its level, gold and gender
//   its title, the map, the armour worn and the weapons held, a line each: "@" and the model in the hands, then item scripts, with commas
//   the character file in base64, in lines of at most 1000, and "end"
//   "look " and the player model it wore (MSChar_Look), after "end", where a reader that stops at "end" never takes it for the file; "look " alone when not known
//   "base " and its base look, 0 or 1 (classes.h MSClass_BaseOf)
// and comes in msscript/central/p<player>.in: base64 in lines; no file, or an empty one, is a character that was never on an adventure.
struct mscharcentral_t
{
	bool On;	// this player's characters are central
	bool Keep;	// the part loaded goes back at a save (not when it could not be read: what is in the database then stays)
	int Count;	// slots
	char Token[40];
	char Account[32]; // the havoc9.org account
	char Where[MSCHAR_SLOTS_MAX][48]; // the server a character is in play on, "" for none
	mscharslot_t Slot[MSCHAR_SLOTS_MAX];
};
extern bool g_MSCharCentral; // the server's characters are central: none of its own is loaded or offered
mscharcentral_t *MSChar_Central(CBasePlayer *pPlayer); // NULL: this player's are the server's own
mscharcentral_t *MSChar_CentralBegin(CBasePlayer *pPlayer); // they are central from now on; a character of the server's own is saved and let go
int MSChar_CentralLoad(CBasePlayer *pPlayer, int Slot, const char *pszToken, const char *pszName, int Gender, int Gold, int Base = -1); // 1 loaded, 2 new to the adventure, 0 could not be read; Base: the database's base look, -1 the part's own
void MSChar_CentralEnd(CBasePlayer *pPlayer); // no character in play, and the player's are the server's own again
int MSChar_Slots(CBasePlayer *pPlayer);
void MSChar_Unload(CBasePlayer *pPlayer); // no character in play; the one that was is saved by the caller, and not loaded again by itself

#define QUEST_ID "h9_char" // kept with the character's quests: 8 hex digits, given to each character of the server's own once
const char *MSChar_Id(CBasePlayer *pPlayer); // the loaded character's, "" for none

#define QUEST_HAND "H9HAND" // kept with the character's quests
void MSChar_KeepHand(CBasePlayer *pPlayer); // at every save: what a living player has in the hands. A dead one's stays as it was

#define QUEST_LOOK "H9LOOK" // kept with the character's quests
const char *MSChar_Look(CBasePlayer *pPlayer); // the player model the loaded character wears in the world, "" for none or not known
void MSChar_SetLook(CBasePlayer *pPlayer, const char *pszModel); // the character screen keeps it (plugin/charwindow.cpp); it goes with the next save
