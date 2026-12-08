// msscript: Master Sword's world in TS: Classic's monster, and stand-ins for its player and items.
//
// Monsters are Classic's CMSMonster, whole (MSMonster.h here, its methods in src/monsters/, fenced where TS differs).
// A TS player is a CBasePlayer stand-in on top of it, with only the members the interpreter and the monsters use,
// with neutral values: a TS player has no skills, gold, spells or quests, can always move, attack and jump. Items
// are never made in TS; CGenericItem is here for the compiler. The stand-ins' methods are in host/msworld.cpp.
#pragma once

#include "MSItemDefs.h"	// Classic's, whole
extern Vector g_vecAttackDir; // Classic's combat.cpp
// bullet types
typedef enum
{
	BULLET_NONE = 0,
	BULLET_PLAYER_9MM,		// glock
	BULLET_PLAYER_MP5,		// mp5
	BULLET_PLAYER_357,		// python
	BULLET_PLAYER_BUCKSHOT, // shotgun
	BULLET_PLAYER_CROWBAR,	// crowbar swipe

	BULLET_MONSTER_9MM,
	BULLET_MONSTER_MP5,
	BULLET_MONSTER_12MM,
} Bullet;
void DecalGunshot(TraceResult *pTrace, int iBulletType);

// From Classic's Weapons.h: the damage of a blow is gathered, then given (host/weapons_classic.cpp)
extern void ClearMultiDamage(void);
extern void ApplyMultiDamage(entvars_t *pevInflictor, entvars_t *pevAttacker);
extern void AddMultiDamage(entvars_t *pevInflictor, CBaseEntity *pEntity, float flDamage, int bitsDamageType);

extern void DecalGunshot(TraceResult *pTrace, int iBulletType);
extern void SpawnBlood(Vector vecSpot, int bloodColor, float flDamage);
extern int DamageDecal(CBaseEntity *pEntity, int bitsDamageType);
extern void RadiusDamage(Vector vecSrc, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, float flRadius, int iClassIgnore, int bitsDamageType);

typedef struct
{
	CBaseEntity *pEntity;
	float amount;
	int type;
} MULTIDAMAGE;

extern MULTIDAMAGE gMultiDamage;

#include "MSMonster.h"	// Classic's monster, whole (its methods are src/monsters/)

// From Classic's Weapons.h: a blow finds what it hits and deals its damage (host/weapons_classic.cpp)
void G_SolidifyEnts(bool fEnable, bool fSolidShields, bool fEnableCorpses, bool fEnlargeboxes);

#define MSTRACE_SOLIDSHIELDS (1 << 0)
#define MSTRACE_LARGEHITBOXES (1 << 1)
#define MSTRACE_HITCORPSES (1 << 2)

void MSTraceLine(const Vector &vecSrc, const Vector &vecEnd, IGNORE_MONSTERS igmon, edict_t *pentIgnore, TraceResult &tr, int flags);

struct hitent_t
{
	float Dist;
	CBaseEntity *pEntity;
	hitent_t() {}
	hitent_t(float dist, CBaseEntity *pentity)
	{
		Dist = dist;
		pEntity = pentity;
	}
};
class hitent_list : public mslist<hitent_t>
{
public:
	CBaseEntity *ClosestHit()
	{
		CBaseEntity *pClosest = NULL;
		float ClosestDist = 9999999;
		for (int h = 0; h < size(); h++)
		{
			hitent_t &Hit = operator[](h);
			if (Hit.Dist < ClosestDist)
			{
				pClosest = Hit.pEntity;
				ClosestDist = Hit.Dist;
			}
		}
		return pClosest;
	}
};

void DoDamage(damage_t &Damage, hitent_list &HitList /* Out */);
CBaseEntity *DoDamage(damage_t &Damage, CBaseEntity *pTarget);

// From Classic's player.h
#define VAR_NPC_ANIM_TORSO "game.monster.torso_anim"
#define VAR_NPC_ANIM_LEGS "game.monster.legs_anim"
enum netmsg_e
{
	NETMSG_SETPROP,		//MiB Nov/Dec2007 NETMSG_ANIM, MiB DEC2007 wierdness
	NETMSG_STATUSICONS, //Drigien MAY2008
	NETMSG_ANIM,
	NETMSG_FATIGUE,
	NETMSG_MUSIC,
	NETMSG_HANDS,
	NETMSG_SETSTAT,
	NETMSG_SPELLS,
	NETMSG_HP,
	NETMSG_MP,
	NETMSG_PLAYEVENT,
	NETMSG_CLDLLFUNC,
	NETMSG_VGUIMENU,
	NETMSG_ENTINFO,
	NETMSG_STOREITEM,
	NETMSG_VOTE,
	NETMSG_HUDMSG,
	NETMSG_CHARINFO,
	NETMSG_ITEM,
	NETMSG_EXP,
	NETMSG_CLXPLAY,	   //MAR2012_28 - client side sound message
	NETMSG_LOCALPANEL, // MiB MAR2015_01 [LOCAL_PANEL] - Index of local panel message
	NETMSG_NUM,
};
extern int g_netmsg[NETMSG_NUM];
enum hudevent_e
{
	HUDEVENT_NORMAL,
	HUDEVENT_UNABLE,
	HUDEVENT_ATTACK,
	HUDEVENT_ATTACKED,
	HUDEVENT_GREEN,
	HUDEVENT_BLUE,
};
enum charstate_e
{
	CHARSTATE_UNLOADED,
	CHARSTATE_LOADED,
	CHARSTATE_LOADING,
};
struct PlayerButtonStruct
{
	int ButtonsDown; // msscript: the TS player's pev->button, copied every frame
	int MoreBTNSDown;
	float fMaxForwardPressTime;
	int BlockButtons;
};
struct scoreinfo_t
{
	int TitleIndex;
	int SkillLevel;
	bool IsElite, InTransition;
};
struct companion_t
{
	bool Active;
	entityinfo_t Entity;
	string_i ScriptName;
	msstringlist SaveVarName, SaveVarValue;
};
struct quest_t
{
	msstring Name;
	msstring Data;
};

// From Classic's GenericItem.h
enum hand_e
{
	LEFT_HAND,
	RIGHT_HAND,
	HAND_PLAYERHANDS, //Special undroppable item -- Player hands

	ANY_HAND,
	BOTH_HANDS,
};
enum
{
	ITEMPOS_HANDS = (1 << 0),
};

// A character's file (Classic's player.h): read and written whole on the server (src/character). Items, storage,
// companions and quick slots are read as data and never made in TS.
#include "MSCharacter.h"
enum quickslottype_e
{
	QS_ITEM,
	QS_SPELL,
	QS_ARROW, //MIB Arrow Selection JUN2010_17
};
struct quickslot_t //Quickslots for items, spells
{
	bool Active;
	quickslottype_e Type;
	uint ID;
};
#define MAX_QUICKSLOTS 24 //MiB MAR2012 - Increase quickslots
struct createchar_t
{
	bool ServerSide;  //Client or server-side character (affects file naming scheme, directory, etc.)
	int iChar;		  //Index of char
	msstring Name;	  //Name
	int Gender;		  //Gender
	msstring Race;	  // MIB FEB2015_21 [RACE_MENU] - Race name
	msstring Weapon;  //Starting Wepaon
	msstring Calling; //The calling: an id of MSGlobals::Callings; "commoner" begins with Weapon
	msstring SteamID; //SteamID (server-side characters)
};
struct genericitem_full_t : genericitem_t
{
	genericitem_full_t() : genericitem_t() {}
	~genericitem_full_t() { ContainerItems.clear(); }

	unsigned short Location;
	byte Hand;
	float Spell_TimePrepare;
	byte Spell_CastSuccess;
	mslist<genericitem_full_t> ContainerItems;
};
struct storage_t
{
	msstring Name;
	mslist<genericitem_full_t> Items;
};
struct chardata_t : savedata_t
{
	msstringlist m_VisitedMaps;			//All the maps I've visited
	statlist m_Stats;					//All stats.  Natural stats and Skill-based stats
	msstringlist m_Spells;				//All known spells
	mslist<genericitem_full_t> m_Items; //All carried items
	mslist<storage_t> m_Storages;		//Storage places where I have items
	mslist<companion_t> m_Companions;	//Companions
	msstringlist m_ViewedHelpTips;		//List of all help tips the player has already viewed
	mslist<quest_t> m_Quests;			//All the quests I've completed
	mslist<quickslot_t> m_QuickSlots;	//All the quickslots (based on the item IDs of the last save)

	bool ReadData(void *pData, ulong Size);
	bool ReadHeader1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadMaps1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadSkills1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadSpells1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadItems1(byte DataID, CPlayer_DataBuffer &m_File);
	bool ReadItem1(byte DataID, CPlayer_DataBuffer &Data, genericitem_full_t &outItem);
	void ReadStorageItems1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadCompanions1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadHelpTips1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadQuests1(byte DataID, CPlayer_DataBuffer &m_File);
	void ReadQuickSlots1(byte DataID, CPlayer_DataBuffer &m_File);
};

class CBasePlayer : public CMSMonster
{
public:
	CBasePlayer();

	PlayerButtonStruct pbs;
	int m_CharacterNum;
	char m_cEnterMap[64];
	char m_NextMap[32], m_OldTransition[32], m_NextTransition[32];
	char *m_SpawnTransition;
	char m_szAnimTorso[32], m_szAnimLegs[32];
	CGenericItem *m_ChosenArrow;
	mslist<companion_t> m_Companions;
	scoreinfo_t m_ScoreInfoCache;
	float m_TimeTillSuicide, m_fNextSuicideTime, m_GaitFramerateGauge;

	virtual BOOL IsPlayer(void) { return TRUE; }
	virtual BOOL IsNetClient(void) { return TRUE; }
	virtual const char *DisplayName() { return STRING(pev->netname); } // the TS player's own name
	// Damage the scripts' monsters do reaches the TS player through TS's own TakeDamage (armor, death, scoring);
	// the stand-in never changes the player's health itself. Each host supplies MSHost_PlayerTakeDamage.
	int TakeDamage(entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);
	void Killed(entvars_t *pevAttacker, int iGib) {}
	void Attacked(CBaseEntity *pAttacker, damage_t &Damage); // a blow at the player is over: g_pfnMSPlayerStruck
	msstring AuthID();
	// The character (Classic's player.h): its stats are the monster's (m_Stats), learnt as Classic's player learns
	// them and kept in Classic's character file on the server (src/character)
	charstate_e m_CharacterState;
	msstringlist m_ViewedHelpTips; //help tips already seen
	mslist<quest_t> m_Quests;	   //quests completed
	msstringlist m_Maps;		   //maps visited
	bool m_fIsElite;
	int m_PlayersKilled;
	float m_TimeWaitedToForgetKill, m_TimeWaitedToForgetSteal;
	float m_TimeNextSave; //MSChar_Interface::AutoSave
	// What the character carries, as the cells of H9's inventory window (src/character/inventory.cpp): an item's
	// script name (items/<Kind>.script) and how many, "" and 0 for an empty cell. Saved as Classic's items.
	struct invcell_t
	{
		msstring Kind;
		int Count;
		unsigned Roll; // a rolled copy's roll (src/character/rolls.h), 0: plain. Rolled cells hold one and never stack
		unsigned State; // a weapon's or armour's own: MSSTATE_* (src/character/inventory.h). 0: as new. Such a cell holds one too
		int Shared;		// how many of Count are Apollo RP's (plugin/gearshare.cpp); the rest is this character's alone
	};
	mslist<invcell_t> m_Inventory;
	// The weapons equipped, one cell for each slot (MSSLOT_*, inventory.h: primary, special, heavy, melee, and the four
	// more of a roleplay map), all held as TS weapons the player switches between with TS's own menu; and the armour
	// worn (-1: none)
	int m_SlotCell[8], m_WornCell;
	// One inventory with Apollo RP (plugin/gearshare.cpp): the cells are a copy of its items, m_Gold of its wallet
	bool m_GearLinked;
	int m_GoldShared; // the wallet, as Apollo RP last said it: m_Gold differs from it by what was won or paid since
	bool m_GearFresh; // made in this session: all it has is its starting kit
	void SetNewCharSkills(struct calling_t *pCalling); //A new character's skills: the least, then its calling's (NULL: none)
	const char *GetTitle(); //Calculate title
	int SkillAvg();
	bool LearnSkill(int iStat, int iStatType, int EnemySkillLevel);
	bool LearnSkill(int iStat, int EnemySkillLevel);
	int NumItems() { return 0; }
	CGenericItem *ActiveItem() { return NULL; }
	bool IsInAttackStance() { return false; }
	bool IsActive() { return true; }
	float MaxStamina() { return 0; }
	float ManaHoldGet(const char *pszName) { return 0; }
	float ManaHeld() { return 0; }
	float ManaCeiling() { return m_MaxMP; }
	bool ArmorResistsStun() { return false; }
	void CritNoteManaSpent(float flAmount) {}
	// What a monster's blow asks of its target (Classic's player.h): a TS player has no shield, calling or mana
	enum { CALLING_ANYSKILL = -1, CALLING_BOTHHANDS = -2 };
	float CallingPassive(msstring_ref Kind, int Skill = CALLING_ANYSKILL) { return 0; }
	float ShieldParryFloor() { return 0; }
	float ShieldParryShare() { return 1; }
	void ShieldOnDefend(CBaseEntity *pAttacker, float flDamage, int Margin) {}
	void ManaFightMark() {}
	// What a blow asks of a player who deals it (Classic's player.h): no crits, armour or mana in TS
	enum { CRIT_SPELL = 0, CRIT_WEAPON, CRIT_KINDS };
	int CritKindOf(damage_t &Damage, CBaseEntity *pTarget) { return -1; }
	bool CritRoll(int Kind, int ExpStat) { return false; }
	float CritMultiplier(int Kind) { return 1; }
	void CritLanded(int Kind) {}
	int WornArmorClass(CGenericItem **ppArmor = NULL) { return -1; }
	float ArmorSpellBonus() { return 1; }
	float GiveManaBack(float flAmount) { return 0; }
	bool m_Gagged;
	float m_TimeResetLegs;
	bool InMenu;
	void SendEventMsg(msstring_ref Text);
	void SendEventMsg(hudevent_e HudEvent, msstring_ref Text);
	void SendEventMsg(COLOR &color, msstring_ref Text);
	void SendHUDMsg(msstring_ref Title, msstring_ref Text);
	void SendInfoMsg(char *msg, ...);
};

class CGenericItem : public CScriptedEnt
{
public:
	// Never made in TS (no entity is an item), so none of this is read; it is here for the compiler.
	int m_Location, m_Hand, m_PrefHand, m_Value, iQuantity;
	short Quality, MaxQuality;
	CMSMonster *m_pOwner;
	struct attackstub_t
	{
		int StatExp, PropExp;
	} *CurrentAttack;
	void *DrinkData, *SpellData, *ProjectileData;
	damage_t *m_CurrentDamage;
	msstring m_AnimExt, m_AnimExtLegs;
	bool IsWorn() { return m_Location > ITEMPOS_HANDS; }
	int DrinkGetAmt() { return 0; }
	bool Container_IsOpen() { return false; }
	int Container_ItemCount() { return 0; }
	void CancelAttack() {}
};

// Classic's Bodyparts.h: monsters with body parts are not made in TS (Body stays NULL)
class CBaseBody
{
public:
	void Delete() {}
};

#include "mshost.h" // what the interpreter asks of the plugin or the harness
