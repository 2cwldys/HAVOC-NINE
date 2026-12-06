// msscript: Classic's projectiles (server/Weapons/giprojectile.cpp, GPLv3, BerntA/MasterSwordClassic): what a monster's
// tossprojectile throws. In Classic a projectile is an item (CGenericItem) made from its item script (items/proj_*); TS has
// no Master Sword items, so this is the one item that is made here: an entity of the host's (MSHost_GameEntity) running
// the item script with the item commands a projectile's scripts use, thrown, flying and hitting as Classic's does
// (projectile.cpp). Its scripts' models and sounds are precached with the monster that tosses it (MSProjectile_Precache).
#pragma once

struct projectiledata_t // Classic's, whole
{
	float Damage;
	float flDamageAOERange;
	float flDamageAOEAttn;
	string_i sDamageType;
	bool CollideHitBox; //Collide with hitboxes instead of just bboxes
	//Dynamic Data
	int StatPower, PropPower;
	int StatExp, PropExp; //Stat and prop that receives exp from this attack
	entityinfo_t OriginalOwner;
	float Speed;
	bool IgnoreNPC;	  //Ignore NPCs, collide with world only
	bool IgnoreWorld; //Float through walls
};

class CMSProjectile : public CGenericItem
{
public:
	// What Classic's CGenericItem keeps for a projectile (GenericItem.h)
	int Properties, lProperties;
	float ExpireTime, m_TimeExpire, m_TimeRemove;
	float m_TimeTossed; // msscript: for the console's word on its flight
	msstring ItemName, WorldModel;
	projectiledata_t m_Data; // ProjectileData points here once registerprojectile is run

	bool IsMSItem() { return true; }
	int MSProperties() { return Properties; }
	void Script_Setup();
	int Script_ParseLine(CScript *Script, msstring_ref pszCommandLine, scriptcmd_t &Cmd) { return IScripted::Script_ParseLine(Script, pszCommandLine, Cmd); }
	bool Script_ExecuteCmd(CScript *Script, SCRIPT_EVENT &Event, scriptcmd_t &Cmd, msstringlist &Params);
	void Think();
	void Touch(CBaseEntity *pOther);
	void DelayedRemove();
	void CounterEffect(CBaseEntity *pInflictor, int iEffect, void *pExtraData = NULL);

	// Classic's (giprojectile.cpp)
	void RegisterProjectile();
	void TossProjectile(CBaseEntity *pTossDevice, Vector &vOrigin, Vector &vVelocity, float flDamage);
	void ProjectileTouch(CBaseEntity *pOther);
	void Projectile_Move();
	void Projectile_CheckHit();

	static scriptcmdname_list m_ScriptCommands;
};

// Classic's NewGenericItem for a projectile: the item script items/<name> on a new entity, its game_spawn run. NULL when
// the script is missing or the host has no entity to give
CMSProjectile *MSProjectile_New(msstring_ref ItemName);
// While the map precaches: the projectile scripts a monster's scripts name in tossprojectile, precached as Classic
// precaches every item at its start (CGenericItemMgr::GenericItemPrecache)
void MSProjectile_Precache(IScripted *pMonster);
