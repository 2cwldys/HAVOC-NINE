// msscript: the ammo economy of an adventure map (adv_ maps only: roleplay and survival maps are left as they were).
//
// TS keeps a player's rounds in two places (reTS: CTSGun, through rets_api.h): each weapon's clip, and one reserve per
// caliber that every weapon of that caliber reloads from, never above the caliber's cap (s_ammo_info iMaxCarry, which the
// ammocount cvar sets). On an adventure map a gun is a character's item held as a TS weapon (equip.cpp), and its reserve is
// one of two things:
//   - a gun whose item names an ammo item (GUN_AMMO: ammo_special, ammo_heavy) is fed: its reserve shows the rounds of that
//     item carried (up to the cap), and a reload takes them out of the inventory. Its ammo is given as that item;
//   - any other gun's reserve is TS's own, given here up to the cap. (equip.cpp keeps a primary-slot gun's reserve full
//     for now; see the note at MSAmmo_PrimaryFinite.)
// A gun's class is its item's slot (inventory.cpp: sidearm and primary guns the primary slot, special and energy the special,
// heavy the heavy); a TS weapon held without an item has the class of s_Weapons below, the one table of TS's guns.
//
// What it does:
//   - a monster a player kills may drop ammo pickups, by class and by how tough it was (s_KillChance);
//   - a pickup is taken by touching it: each of the toucher's guns of its class gets a share of its caliber's cap
//     (s_Share), never past the cap. Nobody else's. A pickup nobody can use stays where it is. It vanishes after
//     AMMO_LIFETIME seconds (blinking the last AMMO_BLINK), and at most AMMO_MAX_LIVE lie at once;
//   - a primary gun whose clip and reserve are both empty gets one magazine back every AMMO_NET_EVERY seconds, once the
//     player is out of the fight (not hurt and not firing for AMMO_NET_CALM seconds);
//   - a new life (a respawn at a checkpoint, death.cpp, or the first one) starts with at least s_StartMags magazines in
//     each gun;
//   - a cleared wave and each boss phase change put pickups around the players in the fight (strike.cpp's hooks).
// Primary ammo is unlimited for now (PRIMARY_UNLIMITED, the owner's choice): the primary drops, the safety net and the
// primary top-up above stay in the code, off, until it is false.
// Classic's own drops are separate: gold stays on the body (pickups.cpp), health items and the strike's gear are pickups.cpp's
// and difficulty.cpp's (a kill drops no gear on an adventure map).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "rets_api.h"
#include "in_buttons.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();

//
// The numbers: the owner's to change
//
enum
{
	AMMO_PRIMARY,
	AMMO_SPECIAL,
	AMMO_HEAVY,
	AMMO_CLASSES
};
enum
{
	AMMO_FODDER, // a monster under AMMO_TOUGH_HP
	AMMO_TOUGH,	 // under AMMO_BOSS_HP
	AMMO_BOSS,
	AMMO_KINDS
};
// Primary ammo never runs out (the owner, 2026-12-06): equip.cpp keeps a primary-slot gun's TS reserve full, so a primary
// pickup would give nothing. While this is true there are no primary drops (kills, waves, boss phases), no safety net and no
// new-life top-up of primary guns; special and heavy are as below. False brings all of it back (equip.cpp must then stop
// refilling primary guns: see MSAmmo_PrimaryFinite)
static const bool PRIMARY_UNLIMITED = true;
// With primary unlimited, a cleared wave gives each player in the fight at least this many special pickups, so that every
// wave still drops something for everyone (its primary pickup's place)
#define AMMO_WAVE_SPECIAL_UNLIMITED 1.0f
#define AMMO_TOUGH_HP 200.0f	   // a monster with at least this much health (its most) is tough: rats 28, bats 40, spider 450, zombie 650+
#define AMMO_BOSS_HP 3000.0f	   // and with this much a boss (the mech 9000)
// A kill's drop: the chance in 100 of each class's pickup, by the monster's kind, and how many pickups then
static const int s_KillChance[AMMO_KINDS][AMMO_CLASSES] = {
	/* fodder */ {30, 8, 1},
	/* tough  */ {70, 30, 8},
	/* boss   */ {100, 100, 100}};
static const int s_KillCount[AMMO_KINDS][AMMO_CLASSES] = {
	/* fodder */ {1, 1, 1},
	/* tough  */ {1, 1, 1},
	/* boss   */ {2, 2, 1}};
// What one pickup gives each matching gun: this share of its caliber's cap (TS's iMaxCarry), at least one round
static const float s_Share[AMMO_CLASSES] = {0.25f, 0.25f, 0.30f};
// A new life holds at least this many magazines in each gun, the loaded one counted (never past the cap)
static const int s_StartMags[AMMO_CLASSES] = {4, 3, 2};
// The fights' drops (strike.cpp), pickups for each living player in the fight, rounded up
static const float s_WaveDrop[AMMO_CLASSES] = {1.0f, 0.5f, 0.0f};	  // a cleared wave
static const float s_LastWaveDrop[AMMO_CLASSES] = {1.0f, 0.5f, 0.5f}; // the arena's last wave
static const float s_PhaseDrop[AMMO_CLASSES] = {1.0f, 1.0f, 1.0f};	  // a boss's phase change
#define AMMO_LIFETIME 30.0f		  // seconds a kill's pickup lies before it vanishes
#define AMMO_FIGHT_LIFETIME 45.0f // a fight's (a wave's, a boss phase's)
#define AMMO_BLINK 5.0f			  // it blinks for its last seconds
#define AMMO_MAX_LIVE 32		  // pickups at once: a new one takes the oldest one's place
#define AMMO_NET_EVERY 10.0f	  // an empty primary gun gets one magazine back this often
#define AMMO_NET_CALM 5.0f		  // once nothing has hurt the player, and they have not fired, for this long
#define AMMO_RESPAWN_WINDOW 4.0f  // a new life's guns are filled within this many seconds of it (equip.cpp gives them in 0.5)
// How each class's pickup looks (TS's own models) and its glow shell (0 0 0: none)
static const char *s_Model[AMMO_CLASSES] = {"models/generic_clip.mdl", "models/generic_clip.mdl", "models/ammopack.mdl"};
static const int s_Glow[AMMO_CLASSES][3] = {{0, 0, 0}, {40, 200, 200}, {255, 90, 30}};
static const char *s_ClassName[AMMO_CLASSES] = {"primary", "special", "heavy"};
static const char *s_Sound = "items/9mmclip1.wav";

//
// TS's guns, the one table: id, name, caliber (reTS ts_weapon_info.cpp kCaliber, H9's 39..41), clip (iClip), class.
// The owner's classes: primary pistols, SMGs, rifles and shotguns; special snipers and the like; heavy belt-fed guns and
// launchers. A gun held as a character's item has its item's class instead (its slot).
//
struct tsgun_t
{
	int Id;
	const char *Name;
	int Caliber, Clip, Class;
};
#define P AMMO_PRIMARY
#define S AMMO_SPECIAL
#define H AMMO_HEAVY
static const tsgun_t s_Weapons[] = {
	{1, "Glock-18", 1, 17, P},
	{2, "Beretta 92F", 1, 15, P},
	{3, "Mini-Uzi", 1, 32, P},
	{4, "Benelli M3", 3, 7, P},
	{5, "M4A1", 4, 30, P},
	{6, "MP5SD", 1, 30, P},
	{7, "MP5K", 1, 30, P},
	{8, "Akimbo Berettas", 1, 30, P},
	{9, "SOCOM-MK23", 2, 12, P},
	{10, "Akimbo MK23", 2, 24, P},
	{11, "USAS-12", 3, 20, P},
	{12, "Desert Eagle", 5, 7, P},
	{13, "AK47", 6, 30, P},
	{14, "Five-seveN", 7, 20, P},
	{15, "STEYR-AUG", 4, 30, P},
	{16, "Akimbo Mini-Uzi", 1, 64, P},
	{17, "Skorpion", 12, 20, P},
	{18, "Barrett M82A1", 8, 5, S},
	{19, "MP7-PDW", 7, 40, P},
	{20, "SPAS-12", 3, 8, P},
	{21, "Golden Colts", 2, 16, P},
	{22, "Glock-20C", 9, 15, P},
	{23, "UMP", 2, 25, P},
	{26, "Mossberg 500", 3, 8, P},
	{27, "M16A4", 4, 18, P},
	{28, "Ruger-MK1", 10, 17, P},
	{30, "Akimbo Five-seveN", 7, 40, P},
	{31, "Raging Bull", 11, 5, P},
	{32, "M60E3", 4, 100, H},
	{33, "Sawed-off", 3, 2, P},
	{36, "Contender G2", 13, 1, S},
	{37, "Akimbo Skorpions", 12, 40, P},
	{39, "PPSh-41", 14, 71, P},
	{40, "Laser Rifle", 15, 35, S},
	{41, "Mech Rocket", 8, 4, H},
	{42, "Red Laser MG42", 16, 100, H},
	{43, "Smart Pistol", 1, 17, P},
	{44, "Smart SMG", 7, 40, P},
	{45, "Mining Laser", 17, 100, S},
};
#undef P
#undef S
#undef H
#define AMMO_TSW_MAX 64 // TS's ids 0..63 (54 to 63 Strategy's army guns, never on an adventure; 24 the grenade, 25 and 35 knives, 29 the flag, 34 the katana, 46 the flashlight, 47 to 51 Strategy's tools, 52 EntMod's entity mover, 53 Strategy's teleporter kit: no rounds)
#define AMMO_GUNS (sizeof(s_Weapons) / sizeof(s_Weapons[0]))

static const tsgun_t *TSGun(int Id)
{
	for (unsigned i = 0; i < AMMO_GUNS; i++)
		if (s_Weapons[i].Id == Id)
			return &s_Weapons[i];
	return NULL;
}

//
// The maths, kept apart so that msscript_ammo test can check it
//
// The rounds one pickup gives a gun whose caliber holds Cap: Share of it, at least one (none when the caliber holds none)
static int ShareRounds(int Cap, float Share)
{
	if (Cap <= 0 || Share <= 0)
		return 0;
	int n = (int)ceilf(Cap * Share - 0.0001f);
	return max(1, min(n, Cap));
}
// How many of Amount fit on top of Have under Cap
static int RefillRounds(int Have, int Cap, int Amount)
{
	return max(0, min(Amount, Cap - max(Have, 0)));
}
// A new life's reserve: Mags magazines, the loaded one not counted, never past the cap
static int StartReserve(int Clip, int Cap, int Mags)
{
	return max(0, min(Cap, Clip * (Mags - 1)));
}
// The kind of monster, by its most health
static int KindOf(float MaxHP)
{
	return MaxHP >= AMMO_BOSS_HP ? AMMO_BOSS : MaxHP >= AMMO_TOUGH_HP ? AMMO_TOUGH : AMMO_FODDER;
}
// A monster's kind for the others (difficulty.cpp's health drops): AMMO_FODDER, AMMO_TOUGH or AMMO_BOSS
int MSAmmo_KindOf(CMSMonster *pMonster)
{
	return pMonster ? KindOf(max(pMonster->MaxHP(), pMonster->pev->max_health)) : AMMO_FODDER;
}
// Whether a drop of this chance comes, for a roll of 1..100
static bool Drops(int Chance, int Roll)
{
	return Roll <= Chance;
}
// Pickups for a fight: Per for each player, rounded up; none without players
static int FightCount(float Per, int Players)
{
	return Per > 0 && Players > 0 ? (int)ceilf(Per * Players - 0.0001f) : 0;
}
// Whether this economy gives a class at all (primary not while PRIMARY_UNLIMITED)
static bool ClassGiven(int Class)
{
	return !(PRIMARY_UNLIMITED && Class == AMMO_PRIMARY);
}
// A fight's pickups of a class for each player: the table's, none of a class not given, and on a wave at least
// AMMO_WAVE_SPECIAL_UNLIMITED special in primary's place
static float FightPer(const float *Per, int Class, bool Wave)
{
	if (!ClassGiven(Class))
		return 0;
	if (Wave && PRIMARY_UNLIMITED && Class == AMMO_SPECIAL)
		return max(Per[Class], AMMO_WAVE_SPECIAL_UNLIMITED);
	return Per[Class];
}

//
// The pickups
//
struct ammopickup_t
{
	edict_t *pEdict;
	void *pPrivate; // the TS object it was given, to tell a freed and reused edict from ours
	int Class;
	float Born, Dies;
	bool Blinking;
};
static ammopickup_t s_Live[AMMO_MAX_LIVE];
static bool s_On;	   // this map is an adventure's and the models are precached
static float s_NextThink;

// What each player is doing, for the safety net and a new life
struct ammostate_t
{
	void *pBound; // the stand-in this state is for: a new one starts afresh
	bool WasAlive;
	float LifeAt;		// the life began
	unsigned Topped[2]; // the guns (by TS id) given their start this life
	float LastHealth;
	float LastBusy; // hurt or firing
	float NetAt;	// the next magazine back (0: not counting)
	float NextSay;
};
static ammostate_t s_State[MAXPLAYERS + 1];

// The boss phases seen (strike.cpp's bosses, by index)
#define AMMO_BOSSES 8
static void *s_BossMonster[AMMO_BOSSES];
static int s_BossPhase[AMMO_BOSSES];

static bool On() { return s_On && MSHost_Mode() == MSMODE_ADVENTURE; }

static bool Gone(const ammopickup_t &p)
{
	return !p.pEdict || p.pEdict->free || p.pEdict->pvPrivateData != p.pPrivate || (p.pEdict->v.flags & FL_KILLME);
}

static void Remove(ammopickup_t &p)
{
	if (!Gone(p))
		p.pEdict->v.flags |= FL_KILLME;
	p.pEdict = NULL;
}

static int LiveCount(int Class = -1)
{
	int n = 0;
	for (int i = 0; i < AMMO_MAX_LIVE; i++)
		if (s_Live[i].pEdict && !Gone(s_Live[i]) && (Class < 0 || s_Live[i].Class == Class))
			n++;
	return n;
}

static ammopickup_t *NewPickup(int Class, const Vector &Origin, const Vector &Velocity, float Life)
{
	if (!On() || Class < 0 || Class >= AMMO_CLASSES)
		return NULL;
	ammopickup_t *p = NULL, *pOldest = NULL;
	for (int i = 0; i < AMMO_MAX_LIVE && !p; i++)
	{
		if (!s_Live[i].pEdict || Gone(s_Live[i]))
			p = &s_Live[i];
		else if (!pOldest || s_Live[i].Born < pOldest->Born)
			pOldest = &s_Live[i];
	}
	if (!p)
	{
		Remove(*pOldest);
		p = pOldest;
	}
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return NULL;
	pEdict->v.classname = ALLOC_STRING("msscript_ammo");
	SET_MODEL(pEdict, s_Model[Class]);
	pEdict->v.solid = SOLID_TRIGGER;
	pEdict->v.movetype = MOVETYPE_TOSS;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.angles = Vector(0, RANDOM_FLOAT(0, 360), 0);
	pEdict->v.velocity = Velocity;
	if (s_Glow[Class][0] || s_Glow[Class][1] || s_Glow[Class][2])
	{
		pEdict->v.renderfx = kRenderFxGlowShell;
		pEdict->v.rendermode = kRenderNormal;
		pEdict->v.rendercolor = Vector((float)s_Glow[Class][0], (float)s_Glow[Class][1], (float)s_Glow[Class][2]);
		pEdict->v.renderamt = 12; // a thin shell
	}
	SET_SIZE(pEdict, Vector(-16, -16, 0), Vector(16, 16, 16)); // touched a little before it is reached
	SET_ORIGIN(pEdict, Origin);
	p->pEdict = pEdict;
	p->pPrivate = pEdict->pvPrivateData;
	p->Class = Class;
	p->Born = gpGlobals->time;
	p->Dies = gpGlobals->time + Life;
	p->Blinking = false;
	return p;
}

//
// A player's guns
//
struct gun_t
{
	int Weapon;	  // TS's id
	int Caliber, Clip, Class;
	const char *Name;
	const char *Ammo; // the inventory item it is fed from, NULL: TS's own reserve
	bool Owned;		  // TS has given it (a new life's guns come a moment after it begins)
};
#define AMMO_MAX_GUNS 16

static CBasePlayer *AmmoPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// A human with a character, alive: the one whose guns these rules fill
static bool Ours(CBasePlayer *pPlayer)
{
	return pPlayer && !FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && pPlayer->m_CharacterState == CHARSTATE_LOADED && Alive(pPlayer);
}

static const char *Str(const msstring &s) { return const_cast<msstring &>(s).c_str(); }

static int ClassOfSlot(int Slot)
{
	return Slot == MSSLOT_SPECIAL ? AMMO_SPECIAL : Slot == MSSLOT_HEAVY ? AMMO_HEAVY : AMMO_PRIMARY;
}

static bool Owns(const rets_interface_t *pReTS, CBasePlayer *pPlayer, int Weapon)
{
	return pReTS && pReTS->GetWeaponOwned && pReTS->GetWeaponOwned(pPlayer->edict(), Weapon) != 0;
}

// The guns a player holds or is about to: the character's equipped guns first, then any other TS gun in hand
static int Guns(CBasePlayer *pPlayer, gun_t *Out)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	int n = 0;
	bool Listed[AMMO_TSW_MAX] = {};
	for (int s = 0; s < MSSLOTS && n < AMMO_MAX_GUNS; s++)
	{
		int Cell = pPlayer->m_SlotCell[s];
		if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
			continue;
		const msitemkind_t *pKind = MSItem_Kind(pPlayer->m_Inventory[Cell].Kind);
		const tsgun_t *pGun = pKind && pKind->Type == MSITEM_WEAPON ? TSGun(pKind->TSWeapon) : NULL;
		if (!pGun || Listed[pGun->Id])
			continue;
		gun_t &G = Out[n++];
		G.Weapon = pGun->Id;
		G.Caliber = pGun->Caliber;
		G.Clip = pGun->Clip;
		G.Class = ClassOfSlot(MSItem_Slot(pKind));
		G.Name = Str(pKind->Name);
		// equip.cpp feeds a gun that names its ammo item from the inventory (a primary-slot one only once MSAmmo_PrimaryFinite is asked there)
		G.Ammo = pKind->Ammo.len() ? Str(pKind->Ammo) : NULL;
		G.Owned = Owns(pReTS, pPlayer, pGun->Id);
		Listed[pGun->Id] = true;
	}
	for (unsigned i = 0; i < AMMO_GUNS && n < AMMO_MAX_GUNS; i++)
	{
		const tsgun_t &W = s_Weapons[i];
		if (Listed[W.Id] || !Owns(pReTS, pPlayer, W.Id))
			continue;
		gun_t &G = Out[n++];
		G.Weapon = W.Id;
		G.Caliber = W.Caliber;
		G.Clip = W.Clip;
		G.Class = W.Class;
		G.Name = W.Name;
		G.Ammo = NULL;
		G.Owned = true;
		Listed[W.Id] = true;
	}
	return n;
}

static int Cap(int Caliber)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	return pReTS && pReTS->GetAmmoMaxCarry ? pReTS->GetAmmoMaxCarry(Caliber) : 0;
}

// The rounds a gun has in reserve: the ammo item carried (as equip.cpp shows it), or TS's reserve
static int Reserve(CBasePlayer *pPlayer, const gun_t &G)
{
	if (G.Ammo)
		return MSInv_Count(pPlayer, G.Ammo);
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	return pReTS && pReTS->GetAmmoReserve ? pReTS->GetAmmoReserve(pPlayer->edict(), G.Caliber) : 0;
}

static int ClipNow(CBasePlayer *pPlayer, const gun_t &G)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	return G.Owned && pReTS && pReTS->GetWeaponClip ? max(0, pReTS->GetWeaponClip(pPlayer->edict(), G.Weapon)) : 0;
}

// Rounds into a gun's reserve, never past its caliber's cap: the rounds that went in
static int AddRounds(CBasePlayer *pPlayer, const gun_t &G, int Amount)
{
	int Limit = Cap(G.Caliber);
	int Add = RefillRounds(Reserve(pPlayer, G), Limit, Amount);
	if (Add <= 0)
		return 0;
	if (G.Ammo)
		return MSInv_Give(pPlayer, G.Ammo, Add);
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!G.Owned || !pReTS || !pReTS->SetAmmoReserve)
		return 0;
	pReTS->SetAmmoReserve(pPlayer->edict(), G.Caliber, Reserve(pPlayer, G) + Add);
	return Add;
}

// One pickup of a class for a player: each matching gun its share, once a reserve (two guns fed from one ammo item, or of
// one caliber, share it). The rounds given in all
static int Refill(CBasePlayer *pPlayer, int Class)
{
	gun_t Gun[AMMO_MAX_GUNS];
	int n = Guns(pPlayer, Gun), Given = 0;
	for (int i = 0; i < n; i++)
	{
		if (Gun[i].Class != Class)
			continue;
		bool Done = false; // a reserve an earlier gun filled
		for (int j = 0; j < i && !Done; j++)
			Done = Gun[j].Class == Class && (Gun[i].Ammo ? Gun[j].Ammo && !stricmp(Gun[i].Ammo, Gun[j].Ammo) : !Gun[j].Ammo && Gun[j].Caliber == Gun[i].Caliber);
		if (Done)
			continue;
		// the reserve's share: the biggest of the guns that share it
		int Amount = 0;
		for (int j = i; j < n; j++)
			if (Gun[j].Class == Class && (Gun[i].Ammo ? Gun[j].Ammo && !stricmp(Gun[i].Ammo, Gun[j].Ammo) : !Gun[j].Ammo && Gun[j].Caliber == Gun[i].Caliber))
				Amount = max(Amount, ShareRounds(Cap(Gun[j].Caliber), s_Share[Class]));
		Given += AddRounds(pPlayer, Gun[i], Amount);
	}
	return Given;
}

//
// The plugin's calls
//
// The worldspawn (plugin.cpp), after the map's mode is decided: the pickups' models, while the engine takes precaches
void MSAmmo_MapStart()
{
	memset(s_Live, 0, sizeof(s_Live));
	memset(s_State, 0, sizeof(s_State));
	memset(s_BossMonster, 0, sizeof(s_BossMonster));
	memset(s_BossPhase, 0, sizeof(s_BossPhase));
	s_NextThink = 0;
	s_On = false;
	if (MSHost_Mode() != MSMODE_ADVENTURE)
		return;
	for (int c = 0; c < AMMO_CLASSES; c++)
		PRECACHE_MODEL((char *)s_Model[c]);
	PRECACHE_SOUND((char *)s_Sound);
	s_On = true;
}

// equip.cpp's question (the owner's to wire): whether a primary-slot gun's TS reserve is left to this economy instead of
// being kept full. True on an adventure map unless PRIMARY_UNLIMITED
bool MSAmmo_PrimaryFinite()
{
	return On() && !PRIMARY_UNLIMITED;
}

// A player touches something: one of our pickups is taken when it gives the player anything (true: it was ours)
bool MSAmmo_Touch(edict_t *pTouched, edict_t *pOther)
{
	if (!s_On)
		return false;
	ammopickup_t *p = NULL;
	edict_t *pToucher = NULL;
	for (int i = 0; i < AMMO_MAX_LIVE && !p; i++)
	{
		if (!s_Live[i].pEdict || Gone(s_Live[i]))
			continue;
		if (s_Live[i].pEdict == pTouched)
			p = &s_Live[i], pToucher = pOther;
		else if (s_Live[i].pEdict == pOther)
			p = &s_Live[i], pToucher = pTouched;
	}
	if (!p)
		return false;
	int idx = pToucher ? ENTINDEX(pToucher) : 0;
	CBasePlayer *pPlayer = AmmoPlayer(idx);
	if (!On() || !Ours(pPlayer))
		return true;
	int Given = Refill(pPlayer, p->Class);
	ammostate_t &St = s_State[idx];
	if (Given <= 0)
	{
		// nothing of this class to fill: it stays for someone who can use it
		if (gpGlobals->time >= St.NextSay)
		{
			St.NextSay = gpGlobals->time + 3.0f;
			MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, UTIL_VarArgs("Your %s ammo is full", s_ClassName[p->Class]));
		}
		return true;
	}
	MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, UTIL_VarArgs("You pick up %d rounds of %s ammo", Given, s_ClassName[p->Class]));
	EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_ITEM, s_Sound, 1.0f, ATTN_NORM, 0, PITCH_NORM);
	ALERT(at_console, "msscript: %s takes %s ammo, %d rounds\n", STRING(pPlayer->pev->netname), s_ClassName[p->Class], Given);
	Remove(*p);
	return true;
}

// A monster a player killed (pickups.cpp's MonsterDied): its ammo, by its kind. False off an adventure map, where
// pickups.cpp's own drop stays
bool MSAmmo_MonsterDied(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	if (!On())
		return false;
	if (!pMonster || !pevAttacker || !(pevAttacker->flags & FL_CLIENT))
		return true;
	int Kind = KindOf(max(pMonster->MaxHP(), pMonster->pev->max_health));
	int Made[AMMO_CLASSES] = {};
	for (int c = 0; c < AMMO_CLASSES; c++)
	{
		if (!ClassGiven(c) || !Drops(s_KillChance[Kind][c], RANDOM_LONG(1, 100)))
			continue;
		for (int k = 0; k < s_KillCount[Kind][c]; k++)
			if (NewPickup(c, pMonster->pev->origin + Vector(0, 0, 16), Vector(RANDOM_FLOAT(-70, 70), RANDOM_FLOAT(-70, 70), 170), AMMO_LIFETIME))
				Made[c]++;
	}
	if (Made[0] || Made[1] || Made[2])
		ALERT(at_console, "msscript: %s drops ammo (%d primary, %d special, %d heavy)\n", pMonster->DisplayName(), Made[0], Made[1], Made[2]);
	return true;
}

// Pickups for a fight: Per[class] for each living player within Reach of Center (flat, and 256 up or down), each near a
// player, thrown up a little; at Center when nobody is there
static void FightDrop(const Vector &Center, float Reach, const float *Per, bool Wave, const char *pszWhy)
{
	if (!On())
		return;
	CBasePlayer *pIn[MAXPLAYERS];
	int Players = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = AmmoPlayer(idx);
		if (!Ours(pPlayer))
			continue;
		Vector d = pPlayer->pev->origin - Center;
		if (d.Make2D().Length() <= Reach + 64 && fabs(d.z) <= 256)
			pIn[Players++] = pPlayer;
	}
	int Made[AMMO_CLASSES] = {}, Next = 0;
	for (int c = 0; c < AMMO_CLASSES; c++)
		for (int k = FightCount(FightPer(Per, c, Wave), max(Players, 1)); k > 0; k--)
		{
			Vector From = Center + Vector(0, 0, 16);
			if (Players)
			{
				CBasePlayer *pNear = pIn[Next++ % Players];
				From = pNear->pev->origin;
				// a step or two away from the player, not through a wall
				float Yaw = RANDOM_FLOAT(0, 6.2831853f), Dist = RANDOM_FLOAT(48, 112);
				Vector To = From + Vector(cosf(Yaw) * Dist, sinf(Yaw) * Dist, 0);
				TraceResult tr;
				UTIL_TraceLine(From, To, ignore_monsters, pNear->edict(), &tr);
				From = tr.vecEndPos - Vector(cosf(Yaw), sinf(Yaw), 0) * 16;
			}
			if (NewPickup(c, From, Vector(RANDOM_FLOAT(-30, 30), RANDOM_FLOAT(-30, 30), 140), AMMO_FIGHT_LIFETIME))
				Made[c]++;
		}
	ALERT(at_console, "msscript: %s, ammo for %d players (%d primary, %d special, %d heavy)\n", pszWhy, Players, Made[0], Made[1], Made[2]);
}

// strike.cpp: an arena's wave is cleared (Last: its last one)
void MSAmmo_WaveCleared(const Vector &Center, float Reach, bool Last)
{
	FightDrop(Center, Reach, Last ? s_LastWaveDrop : s_WaveDrop, true, Last ? "the last wave cleared" : "a wave cleared");
}

// strike.cpp, every frame of a running boss fight: the boss's script phase (NPC_BOSS_PHASE). A rise is a phase change
void MSAmmo_BossPhase(int Boss, void *pMonster, int Phase, const Vector &Center, float Reach)
{
	if (Boss < 0 || Boss >= AMMO_BOSSES || !pMonster || Phase <= 0)
		return;
	if (s_BossMonster[Boss] != pMonster)
	{
		s_BossMonster[Boss] = pMonster; // a new fight: its first phase drops nothing
		s_BossPhase[Boss] = Phase;
		return;
	}
	if (Phase <= s_BossPhase[Boss])
		return;
	s_BossPhase[Boss] = Phase;
	FightDrop(Center, Reach, s_PhaseDrop, false, UTIL_VarArgs("boss phase %d", Phase));
}

// strike.cpp's supply cache (info_ms_cache): what one pickup of each class this economy gives would give this player,
// straight into their guns. The rounds given
int MSAmmo_Topup(CBasePlayer *pPlayer)
{
	if (!On() || !pPlayer)
		return 0;
	int Given = 0;
	for (int c = 0; c < AMMO_CLASSES; c++)
		if (ClassGiven(c))
			Given += Refill(pPlayer, c);
	return Given;
}

// A new life: each gun at least its start (the clip in the gun counted), within AMMO_RESPAWN_WINDOW, once a gun
static void StartLife(CBasePlayer *pPlayer, ammostate_t &St)
{
	gun_t Gun[AMMO_MAX_GUNS];
	int n = Guns(pPlayer, Gun);
	for (int i = 0; i < n; i++)
	{
		const gun_t &G = Gun[i];
		unsigned Bit = 1u << (G.Weapon & 31);
		unsigned &Mask = St.Topped[G.Weapon >> 5];
		if (Mask & Bit)
			continue;
		if (!ClassGiven(G.Class))
			continue; // primary while PRIMARY_UNLIMITED: equip.cpp keeps it full
		if (!G.Ammo && !G.Owned)
			continue; // TS's own reserve: once TS has given the gun
		int Want = StartReserve(G.Clip, Cap(G.Caliber), s_StartMags[G.Class]);
		// a fed gun not yet given loads its clip from what is carried (equip.cpp's LoadGun): that clip is wanted too
		if (G.Ammo)
			Want += G.Owned ? max(0, G.Clip - ClipNow(pPlayer, G)) : G.Clip;
		int Have = Reserve(pPlayer, G);
		if (Have < Want)
		{
			int Add = G.Ammo ? MSInv_Give(pPlayer, G.Ammo, Want - Have) : AddRounds(pPlayer, G, Want - Have);
			ALERT(at_console, "msscript: %s's new life, %s +%d rounds\n", STRING(pPlayer->pev->netname), G.Name, Add);
		}
		Mask |= Bit;
	}
}

// The safety net: an empty primary gun gets one magazine back now and then, out of the fight
static void SafetyNet(CBasePlayer *pPlayer, ammostate_t &St)
{
	if (!ClassGiven(AMMO_PRIMARY) || gpGlobals->time - St.LastBusy < AMMO_NET_CALM) // off while primary is unlimited
	{
		St.NetAt = 0;
		return;
	}
	gun_t Gun[AMMO_MAX_GUNS];
	int n = Guns(pPlayer, Gun);
	const gun_t *pEmpty = NULL;
	for (int i = 0; i < n && !pEmpty; i++)
		if (Gun[i].Class == AMMO_PRIMARY && Gun[i].Owned && ClipNow(pPlayer, Gun[i]) <= 0 && Reserve(pPlayer, Gun[i]) <= 0)
			pEmpty = &Gun[i];
	if (!pEmpty)
	{
		St.NetAt = 0;
		return;
	}
	if (!St.NetAt)
	{
		St.NetAt = gpGlobals->time + AMMO_NET_EVERY;
		return;
	}
	if (gpGlobals->time < St.NetAt)
		return;
	St.NetAt = 0;
	int Add = AddRounds(pPlayer, *pEmpty, pEmpty->Clip);
	if (Add > 0)
	{
		MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, UTIL_VarArgs("You get a magazine back for the %s", pEmpty->Name));
		EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_ITEM, s_Sound, 0.6f, ATTN_NORM, 0, PITCH_NORM);
		ALERT(at_console, "msscript: %s's empty %s gets a magazine back (%d rounds)\n", STRING(pPlayer->pev->netname), pEmpty->Name, Add);
	}
}

// Every frame (plugin.cpp): pickups age, players are watched four times a second
void MSAmmo_Think()
{
	if (!On())
		return;
	for (int i = 0; i < AMMO_MAX_LIVE; i++)
	{
		ammopickup_t &p = s_Live[i];
		if (!p.pEdict)
			continue;
		if (Gone(p))
		{
			p.pEdict = NULL;
			continue;
		}
		if (gpGlobals->time >= p.Dies)
			Remove(p);
		else if (!p.Blinking && gpGlobals->time >= p.Dies - AMMO_BLINK)
		{
			p.Blinking = true;
			p.pEdict->v.renderfx = kRenderFxStrobeFast;
			p.pEdict->v.rendermode = kRenderTransTexture;
			p.pEdict->v.renderamt = 255;
		}
	}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = AmmoPlayer(idx);
		ammostate_t &St = s_State[idx];
		if (St.pBound != (void *)pPlayer)
		{
			memset(&St, 0, sizeof(St));
			St.pBound = pPlayer;
		}
		if (!pPlayer)
			continue;
		bool Living = Ours(pPlayer);
		if (Living && !St.WasAlive)
		{
			St.LifeAt = gpGlobals->time;
			St.Topped[0] = St.Topped[1] = 0;
			St.LastHealth = pPlayer->pev->health;
			St.LastBusy = gpGlobals->time;
			St.NetAt = 0;
		}
		St.WasAlive = Living;
		if (!Living)
			continue;
		// in the fight: hurt, or firing
		if (pPlayer->pev->health < St.LastHealth - 0.01f || (pPlayer->pev->button & IN_ATTACK))
			St.LastBusy = gpGlobals->time;
		St.LastHealth = pPlayer->pev->health;
		if (gpGlobals->time < s_NextThink)
			continue;
		if (gpGlobals->time - St.LifeAt <= AMMO_RESPAWN_WINDOW)
			StartLife(pPlayer, St);
		SafetyNet(pPlayer, St);
	}
	if (gpGlobals->time >= s_NextThink)
		s_NextThink = gpGlobals->time + 0.25f;
}

void MSAmmo_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_State[idx], 0, sizeof(ammostate_t));
}

//
// msscript_ammo: for tests
//
// One check's line (the text is copied first: it may be UTIL_VarArgs's own buffer)
static void Report(bool Ok, const char *pszWhat, int &Pass, int &Fail)
{
	char What[160];
	strncpy(What, pszWhat, sizeof(What) - 1);
	What[sizeof(What) - 1] = 0;
	(Ok ? Pass : Fail)++;
	char Line[200];
	_snprintf(Line, sizeof(Line) - 1, "msscript_ammo test: %s %s\n", Ok ? "PASS" : "FAIL", What);
	Line[sizeof(Line) - 1] = 0;
	SERVER_PRINT(Line);
}

// The maths and the odds, without the game: PASS or FAIL for each
static void SelfTest()
{
	int Pass = 0, Fail = 0;
#define CHECK(cond, what) Report((cond), (what), Pass, Fail)
	// a pickup's share: the AK47's 7.62x39 (cap 90) a quarter, the Mech Rocket's 50BMG (30) three tenths, never under one round
	CHECK(ShareRounds(90, 0.25f) == 23, "share of 90 at 0.25 is 23");
	CHECK(ShareRounds(30, 0.30f) == 9, "share of 30 at 0.30 is 9");
	CHECK(ShareRounds(1, 0.25f) == 1, "share of 1 is at least 1");
	CHECK(ShareRounds(0, 0.25f) == 0, "no cap, no rounds");
	CHECK(ShareRounds(120, 2.0f) == 120, "a share never above the cap");
	// never past the cap
	CHECK(RefillRounds(0, 120, 36) == 36, "an empty reserve takes it all");
	CHECK(RefillRounds(100, 120, 36) == 20, "a near-full reserve takes what fits");
	CHECK(RefillRounds(120, 120, 36) == 0, "a full reserve takes none");
	CHECK(RefillRounds(150, 120, 36) == 0, "an overfull reserve takes none");
	// a new life's reserve: the loaded magazine not counted, never past the cap
	CHECK(StartReserve(30, 90, 4) == 90, "AK47 start reserve 90");
	CHECK(StartReserve(15, 210, 4) == 45, "Beretta start reserve 45");
	CHECK(StartReserve(100, 120, 2) == 100, "M60 start reserve 100");
	CHECK(StartReserve(7, 60, 3) == 14, "M3 start reserve 14");
	CHECK(StartReserve(4, 30, 2) == 4, "Mech Rocket start reserve 4");
	// kinds of monster
	CHECK(KindOf(28) == AMMO_FODDER && KindOf(450) == AMMO_TOUGH && KindOf(9000) == AMMO_BOSS, "rat fodder, spider tough, mech boss");
	CHECK(FightCount(0.5f, 3) == 2 && FightCount(1.0f, 3) == 3 && FightCount(0.0f, 3) == 0 && FightCount(1.0f, 0) == 0, "a fight's count rounds up");
	// the odds: a seeded roll many times, each class's rate within a point of its table's, and the order primary > special > heavy
	unsigned Seed = 12345;
	const int Tries = 200000;
	for (int k = 0; k < AMMO_KINDS; k++)
	{
		int Got[AMMO_CLASSES] = {};
		for (int t = 0; t < Tries; t++)
			for (int c = 0; c < AMMO_CLASSES; c++)
			{
				Seed = Seed * 1103515245u + 12345u;
				Got[c] += Drops(s_KillChance[k][c], (int)((Seed >> 16) % 100) + 1) ? 1 : 0;
			}
		for (int c = 0; c < AMMO_CLASSES; c++)
		{
			float Rate = Got[c] * 100.0f / Tries;
			CHECK(fabs(Rate - s_KillChance[k][c]) < 1.0f, UTIL_VarArgs("kind %d %s drops %.1f%% (table %d%%)", k, s_ClassName[c], Rate, s_KillChance[k][c]));
		}
		CHECK(s_KillChance[k][0] >= s_KillChance[k][1] && s_KillChance[k][1] >= s_KillChance[k][2], "primary at least special at least heavy");
	}
	CHECK(s_KillChance[AMMO_TOUGH][AMMO_HEAVY] > s_KillChance[AMMO_FODDER][AMMO_HEAVY] && s_KillChance[AMMO_BOSS][AMMO_HEAVY] > s_KillChance[AMMO_TOUGH][AMMO_HEAVY],
		  "heavy more from tough monsters and bosses");
	// the primary switch: no primary from kills, fights, the net or a new life while it is on; every wave still drops for each player
	CHECK(ClassGiven(AMMO_PRIMARY) == !PRIMARY_UNLIMITED && ClassGiven(AMMO_SPECIAL) && ClassGiven(AMMO_HEAVY),
		  UTIL_VarArgs("primary %s, special and heavy given", PRIMARY_UNLIMITED ? "unlimited (not given)" : "given"));
	if (PRIMARY_UNLIMITED)
	{
		CHECK(FightPer(s_WaveDrop, AMMO_PRIMARY, true) == 0 && FightPer(s_LastWaveDrop, AMMO_PRIMARY, true) == 0 && FightPer(s_PhaseDrop, AMMO_PRIMARY, false) == 0,
			  "no primary pickups from waves or boss phases");
		CHECK(FightCount(FightPer(s_WaveDrop, AMMO_SPECIAL, true), 3) >= 3 && FightCount(FightPer(s_LastWaveDrop, AMMO_SPECIAL, true), 3) >= 3,
			  "a cleared wave gives each of 3 players a special pickup");
		CHECK(FightPer(s_PhaseDrop, AMMO_SPECIAL, false) == s_PhaseDrop[AMMO_SPECIAL] && FightPer(s_PhaseDrop, AMMO_HEAVY, false) == s_PhaseDrop[AMMO_HEAVY],
			  "boss phases' special and heavy as the table");
	}
	else
		CHECK(FightPer(s_WaveDrop, AMMO_PRIMARY, true) == s_WaveDrop[AMMO_PRIMARY], "primary pickups from waves as the table");
	// the table: every gun has a caliber and a clip
	bool TableOk = true;
	for (unsigned i = 0; i < AMMO_GUNS; i++)
		TableOk = TableOk && s_Weapons[i].Caliber > 0 && s_Weapons[i].Caliber <= 17 && s_Weapons[i].Clip > 0 && s_Weapons[i].Id < AMMO_TSW_MAX;
	CHECK(TableOk, "every gun in the table has a caliber and a clip");
	// with the game: each caliber's cap from reTS
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (pReTS && pReTS->GetAmmoMaxCarry)
		CHECK(Cap(6) > 0 && Cap(4) > 0 && Cap(8) > 0, UTIL_VarArgs("reTS's caps: 7.62x39 %d, 5.56 %d, 50BMG %d", Cap(6), Cap(4), Cap(8)));
	SERVER_PRINT(UTIL_VarArgs("msscript_ammo test: %d of %d pass\n", Pass, Pass + Fail));
#undef CHECK
}

static int ClassByName(const char *psz)
{
	for (int c = 0; c < AMMO_CLASSES; c++)
		if (!stricmp(psz, s_ClassName[c]))
			return c;
	return isdigit((unsigned char)psz[0]) && atoi(psz) < AMMO_CLASSES ? atoi(psz) : -1;
}

// msscript_ammo status|test|drop <player index|all> <primary|special|heavy> [<count>]|fight <x> <y> <z> [<reach>]
static void Cmd_Ammo()
{
	const char *pszOp = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "status";
	if (!stricmp(pszOp, "test"))
	{
		SelfTest();
		return;
	}
	if (!On())
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_ammo: %s is no adventure map (adv_), the ammo economy is off\n", STRING(gpGlobals->mapname)));
		return;
	}
	if (!stricmp(pszOp, "fight"))
	{
		// a boss phase's pickups around the players near a point (at the point when nobody is there)
		if (CMD_ARGC() < 5)
		{
			SERVER_PRINT("usage: msscript_ammo fight <x> <y> <z> [<reach>]\n");
			return;
		}
		Vector At((float)atof(CMD_ARGV(2)), (float)atof(CMD_ARGV(3)), (float)atof(CMD_ARGV(4)));
		FightDrop(At, CMD_ARGC() >= 6 ? (float)atof(CMD_ARGV(5)) : 512.0f, s_PhaseDrop, false, "msscript_ammo fight");
		return;
	}
	if (!stricmp(pszOp, "drop"))
	{
		int Class = CMD_ARGC() >= 4 ? ClassByName(CMD_ARGV(3)) : -1;
		if (CMD_ARGC() < 4 || Class < 0)
		{
			SERVER_PRINT("usage: msscript_ammo drop <player index|all> <primary|special|heavy> [<count>]\n");
			return;
		}
		int Count = CMD_ARGC() >= 5 ? max(1, min(atoi(CMD_ARGV(4)), AMMO_MAX_LIVE)) : 1;
		bool All = !stricmp(CMD_ARGV(2), "all");
		int One = atoi(CMD_ARGV(2));
		for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
		{
			CBasePlayer *pPlayer = AmmoPlayer(idx);
			if (!pPlayer || (!All && idx != One))
				continue;
			UTIL_MakeVectors(Vector(0, pPlayer->pev->v_angle.y, 0));
			for (int k = 0; k < Count; k++)
				NewPickup(Class, pPlayer->pev->origin + gpGlobals->v_forward * 96 + Vector(0, 0, 16), gpGlobals->v_forward * 40 + Vector(RANDOM_FLOAT(-40, 40), RANDOM_FLOAT(-40, 40), 120),
						  AMMO_LIFETIME);
			SERVER_PRINT(UTIL_VarArgs("msscript: %d %s ammo pickups in front of %s\n", Count, s_ClassName[Class], STRING(pPlayer->pev->netname)));
		}
		return;
	}
	SERVER_PRINT(PRIMARY_UNLIMITED ? "msscript: primary ammo is unlimited (equip.cpp keeps it full): no primary drops, safety net or new-life top-up\n"
								   : "msscript: primary ammo is finite: primary drops, the safety net and the new-life top-up are on\n");
	SERVER_PRINT(UTIL_VarArgs("msscript: ammo pickups lying %d of %d (%d primary, %d special, %d heavy)\n", LiveCount(), AMMO_MAX_LIVE, LiveCount(AMMO_PRIMARY),
							  LiveCount(AMMO_SPECIAL), LiveCount(AMMO_HEAVY)));
	for (int i = 0; i < AMMO_MAX_LIVE; i++)
		if (s_Live[i].pEdict && !Gone(s_Live[i]))
		{
			const Vector &O = s_Live[i].pEdict->v.origin;
			SERVER_PRINT(UTIL_VarArgs("msscript:   %s at %.0f %.0f %.0f, %.0f s left%s\n", s_ClassName[s_Live[i].Class], O.x, O.y, O.z, s_Live[i].Dies - gpGlobals->time,
									  s_Live[i].Blinking ? ", blinking" : ""));
		}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = AmmoPlayer(idx);
		if (!pPlayer)
			continue;
		ammostate_t &St = s_State[idx];
		char Net[48] = ""; // UTIL_VarArgs has one buffer: not twice in one line
		if (St.NetAt)
			_snprintf(Net, sizeof(Net) - 1, ", a magazine back in %.0f s", St.NetAt - gpGlobals->time);
		SERVER_PRINT(UTIL_VarArgs("msscript:   %d %s%s%s\n", idx, STRING(pPlayer->pev->netname), Ours(pPlayer) ? "" : " (not in play)", Net));
		gun_t Gun[AMMO_MAX_GUNS];
		int n = Guns(pPlayer, Gun);
		for (int i = 0; i < n; i++)
		{
			char Line[160];
			_snprintf(Line, sizeof(Line) - 1, "msscript:     %s (TS %d, %s): clip %d, reserve %d of %d%s%s%s\n", Gun[i].Name, Gun[i].Weapon, s_ClassName[Gun[i].Class],
					  ClipNow(pPlayer, Gun[i]), Reserve(pPlayer, Gun[i]), Cap(Gun[i].Caliber), Gun[i].Ammo ? ", fed from " : "", Gun[i].Ammo ? Gun[i].Ammo : "",
					  Gun[i].Owned ? "" : ", not given yet");
			Line[sizeof(Line) - 1] = 0;
			SERVER_PRINT(Line);
		}
	}
}

// Once, as the plugin attaches
void MSAmmo_Register()
{
	REG_SVR_COMMAND("msscript_ammo", Cmd_Ammo);
}

// A player's slow motion as reTS keeps it, for host/slowmo.cpp: the rate he slows others to while his own runs
// (m_flSlowMotionRamp), and the rate he is brought to himself (m_flSlowMotionTarget)
static void ReadSlowMotion(edict_t *pPlayer, float &Others, float &Own)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!pReTS || !pReTS->GetSlowMotionScale || !pReTS->GetSlowMotionRamp || !pReTS->GetSlowMotionTarget)
		return;
	if (pReTS->GetSlowMotionScale(pPlayer) != 0)
		Others = pReTS->GetSlowMotionRamp(pPlayer);
	Own = pReTS->GetSlowMotionTarget(pPlayer);
}
void MSAmmo_ReadSlowMotion() { MSSlow_SetReader(ReadSlowMotion); }
