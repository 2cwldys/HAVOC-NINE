#include "votedefs.h"

//The client calls this once, on DLL load
//The server calls this every map change, at CWorld::Precache
void MSGlobalItemInit();

#ifndef _WINDEF_
typedef void *HANDLE;
typedef HANDLE HINSTANCE;
typedef HINSTANCE HMODULE; /* HMODULEs can be used in place of HINSTANCEs */
#endif

enum gametype_e
{
	GAMETYPE_ADVENTURE, //Normal map, saving allowed
	GAMETYPE_CHALLENGE, //Special scenario.  Can be a custom map. Only played for fun... character is never saved.
	GAMETYPE_NUM,
};

enum clperments_e
{
	CLPERMENT_INSET,
	CLPERMENT_LEFTVIEW,
	CLPERMENT_RIGHTVIEW,
	CLPERMENT_TOTAL,
};

//A calling: what a new character can begin as (docs/CALLINGS.md). Read from global.script's
//reg.calling.<id>.* by registerdefaults, on the server and on the client alike.
#define CALLING_COMMONER "commoner" //the start of before: a weapon of DefaultWeapons, DefaultFreeItems, DefaultGold
//A character's calling is kept in its save as quest data of this name (as "BODY" is): a save of before has
//none and is a Commoner, and a server of before keeps it without knowing it. Not written for a Commoner.
#define CALLING_QUEST "CALLING"
struct calling_t
{
	msstring Id, Name, Line, Words; //Words: a few sentences for the screen where it is chosen
	msstringlist Skills;			//"skill:level" (every part) or "skill.part:level" (one part)
	msstringlist Hands;				//held, in order
	msstringlist Worn;				//put on, in order
	msstringlist Packs;				//"pack:item:count", put in the worn pack of that name
	msstringlist Spells;			//the spells' item names
	int Gold;
	//Its passive: one thing for good that only this calling has (reg.calling.<id>.passive.*; asked through
	//CBasePlayer::CallingPassive). The kinds are code, the number is the table's.
	msstring PassiveName, PassiveWords; //Words: one sentence for the screens; "<by>" in it is shown as the number
	msstring PassiveKind;				//damage, parry, guard, manablow, spellcrit, learn; none: no passive
	mslist<int> PassiveSkills;			//the skills it counts for (SKILL_*); none: whatever the kind itself asks for
	float PassiveBy;					//in hundredths of what the kind changes, or in points of a crit's chance
};

class MSGlobals
{
public:
	static bool PKAllowed,					 //Pk and stealing allowed outside of town
		PKAllowedinTown,					 //PK and stealing allowed anywhere
		IsLanGame,							 //Lan game
		CentralEnabled,						 //Thothie attempting to fix FN upload sploit
		DevModeEnabled,						 //MiB JUL2010_13 - Making it so dev-mode makes it so you can't save.
		CanCreateCharOnMap,					 //Can create character on this map
		ServerSideChar,						 //Whether characters are saved/loaded server-side
		InvertTownAreaPKFlag,				 //Town areas work opposite - PK is only allowed _in_ the townarea
		IsServer,							 //This is the server (not client)
		InPrecache;							 //Dll is loading and precaching (The client doesn't precache, but this prevents spawn from being called on items)
	static gametype_e GameType;				 //Regular game (allows saving) or custom map (no saving allowed)
	static vote_t CurrentVote;				 //Current vote
	static msstring ServerName;				 //Client - Server name
	static msstring MapName;				 //Client - Map name
	static msstring MapTitle;				 //Thothie SEP2007a
	static msstring MapDesc;				 //Thothie SEP2007a
	static msstring map_addparams;			 //Thothie DEC2014_17 - global addparams
	static msstring map_flags;				 //Thothie DEC2014_17 - global map flags
	static msstring map_music_idle_file;	 //Thothie JAN2013_10 - dynamic music settings
	static msstring map_music_idle_length;	 //Thothie JAN2013_10 - dynamic music settings
	static msstring map_music_combat_file;	 //Thothie JAN2013_10 - dynamic music settings
	static msstring map_music_combat_length; //Thothie JAN2013_10 - dynamic music settings

	static msstring MapWeather;	  //Thothie SEP2007a
	static msstring HPWarn;		  //Thothie SEP2007a
	static float maxviewdistance; //Thothie JAN2010_23
	//static int FakeHP;				//DEC2007a - AUG2011_17 Thothie - Switched to cvar
	static msstring DllFileName;			//Dll filename
	static msstring DllPath;				//Dll path
	static int DefaultGold,					//Starting gold
		FXLimit;							//Server FX Limit
	static msstringlist DefaultWeapons;		//Default starting weapons
	static msstringlist DefaultFreeItems;	//Free items that come with a new character
	static mslist<calling_t> Callings;		//The callings a new character can begin as, the Commoner among them, in the screen's order
	static calling_t *FindCalling(msstring_ref Id); //NULL for an id that is not in the table
	static string_i DefaultSpawnBoxModel;	//Model surrounding the player when he first spawns in
	static class IScripted *GameScript;		//Controls global events, like weather, etc
	static char Buffer[32768];				//A huge buffer for text or anything else
	static int ClEntities[CLPERMENT_TOTAL]; //Index of the permanent client entities.  Must be allocated on server & client

	static void DLLAttach(HINSTANCE hinstDLL); //Client & Server - Called on dll load
	static void DLLDetach();				   //Client & Server - Called on new unload
	static void NewMap();					   //Client & Server - Called on new level
	static void SharedThink();				   //Client & Server - Called each frame
	static void EndMap();					   //Client & Server - Called when map ends
	static int gSoundPrecacheCount;
};

class MemMgr
{
public:
	static int m_TotalAllocations;
	static int m_HighestAllocations;
	static float m_TimePrintAllocations;

	static void NewAllocation(void *pAddr, size_t size);
	static void NewDeallocation(void *pAddr);
	static void Think();
	static void EndMap();
};