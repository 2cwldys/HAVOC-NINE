// msscript: Classic's projectiles, thrown by monsters (msprojectile.h). The functions marked "From Classic's" are copies of
// server/Weapons/giprojectile.cpp and genericitem.cpp (GPLv3, BerntA/MasterSwordClassic, Copyright (c) 2000, Kenneth
// "Dogg" Early, and Master Sword's later authors); each place they differ is marked "msscript:".
#include "MSDLLHeaders.h"
#include "Script.h"
#include "msworld.h"
#include "Stats/statdefs.h"
#include "Stats/Stats.h"
#include "MSItemDefs.h"
#include "logfile.h"
#include "animation.h"
#include "msprojectile.h"

void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);

#define ERROR_MISSING_PARMS MSErrorConsoleText("CGenericItem::ExecuteScriptCmd", UTIL_VarArgs("Script: %s, %s - not enough parameters!\n", Script->m.ScriptFile.c_str(), Cmd.Name().c_str()))
#define TypeCheck        \
	if (!ProjectileData) \
	return

// GenericItem.h's lProperties bit: the item was made this frame
#define GI_JUSTSPAWNED (1 << 0)

// An item's script by its name, as Classic's items.txt names them (items/<name>)
static msstring ItemScript(msstring_ref ItemName)
{
	msstring Name = ItemName;
	return Name.contains("/") ? Name : msstring("items/") + Name;
}

scriptcmdname_list CMSProjectile::m_ScriptCommands;

// From Classic's CGenericItemMgr::GenericItemPrecache (genericitem.cpp:251): the item commands. A projectile's scripts
// use registerprojectile, setworldmodel, expiretime, playanim, solidifyprojectile and projectiletouch; the others an
// item in a hand or a pack would use are known, so that their lines are read as Classic reads them, and do nothing
void CMSProjectile::Script_Setup()
{
	if (!m_ScriptCommands.size())
	{
		const char *Names[] = {"wipespells", "callownerevent", "playanim", "playowneranim", "playviewanim", "setanimext", "sethudsprite",
							   "setholdmodel", "setmodelskin", "value", "wearable", "groupable", "useable", "quality", "expiretime",
							   "playermessage", "playermessagecl", "registerattack", "registercontainer", "registerdrink", "registerarmor",
							   "registerprojectile", "registerspell", "cancelattack", "wield", "sethand", "attachlight", "setviewmodel",
							   "playsound", "svpplaysound", "playsoundcl", "playrandomsound", "playrandomsoundcl", "setworldmodel",
							   "setpmodel", "setshield", "attachsprite", "learnspell", "solidifyprojectile", "projectiletouch",
							   "listcontents", "fall", "setdmg"};
		for (int i = 0; i < ARRAYSIZE(Names); i++)
			m_ScriptCommands.add(scriptcmdname_t(Names[i]));
	}
	m_pScriptCommands = &m_ScriptCommands;
}

// From Classic's CGenericItem::Script_ExecuteCmd (genericitem.cpp:1590), the projectile's commands. Any other item
// command does nothing here (false: the interpreter's own commands, playsound among them, still run)
bool CMSProjectile::Script_ExecuteCmd(CScript *Script, SCRIPT_EVENT &Event, scriptcmd_t &Cmd, msstringlist &Params)
{
	if (Cmd.Name() == "registerprojectile")
		RegisterProjectile();
	else if (Cmd.Name() == "expiretime")
	{
		if (Params.size() >= 1)
		{
			ExpireTime = atof(Params[0]);
			if (!m_pOwner)
				m_TimeExpire = gpGlobals->time + ExpireTime;
		}
		else
			ERROR_MISSING_PARMS;
	}
	else if (Cmd.Name() == "setworldmodel")
	{
		if (Params.size() >= 1)
		{
			if (Params[0] == "none")
				WorldModel = "";
			else
				WorldModel = msstring("models/") + Params[0];
		}
		else
			ERROR_MISSING_PARMS;
	}
	else if (Cmd.Name() == "playanim")
	{
		if (Params.size() >= 1)
		{
			// msscript: Classic's CBaseAnimating::LookupSequence and ResetSequenceInfo, on the item's own model; before
			// the projectile is thrown it has none, and the sequence is 0 as in Classic
			void *pModel = pev->model ? GET_MODEL_PTR(edict()) : NULL;
			pev->sequence = pModel ? ::LookupSequence(pModel, Params[0]) : -1;
			if (pev->sequence < 0)
			{
				pev->sequence = 0;
				if (pModel)
					MSErrorConsoleText("CGenercItem::Script_ExecuteCmd()", UTIL_VarArgs("Script: %s:\n  %s - Sequence %s NOT FOUND!\n", Script->m.ScriptFile.c_str(), Cmd.Name().c_str(), Params[0].c_str()));
			}
			pev->frame = 0;
			pev->animtime = gpGlobals->time;
			pev->framerate = 1.0f;
		}
		else
			ERROR_MISSING_PARMS;
	}
	else if (Cmd.Name() == "solidifyprojectile")
	{
		// From Classic's CGenericItem::Projectile_Solidify (giprojectile.cpp:340): an arrow stuck in a wall becomes
		// something to stand on
		float Width = 6, Height = 6;
		Vector vForward, vecEnd;
		TraceResult tr;
		UTIL_MakeVectorsPrivate(Vector(-pev->angles.x, pev->angles.y, pev->angles.z), vForward, NULL, NULL);
		gpGlobals->trace_flags |= FTRACE_SIMPLEBOX;
		vecEnd = pev->origin - vForward * sqrt(pow(Width * 4, 2) + pow(Height * 4, 2));
		UTIL_TraceLine(pev->origin + vForward * 16, vecEnd, dont_ignore_monsters, edict(), &tr);
		if (tr.flFraction == 1.0)
		{
			pev->solid = SOLID_BBOX;
			UTIL_SetSize(pev, Vector(-(Width / 2), -(Width / 2), 0), Vector((Width / 2), (Width / 2), Height));
		}
		MSMoveType = MOVETYPE_NORMAL;
		m_HandleTouch = true;
	}
	else if (Cmd.Name() == "projectiletouch")
		m_HandleTouch = Params.size() >= 1 && atoi(Params[0]) ? true : false;
	else
		return false;
	return true;
}

// From Classic's CGenericItem::RegisterProjectile (giprojectile.cpp:37)
void CMSProjectile::RegisterProjectile()
{
	ProjectileData = &m_Data; // msscript: kept in the item, not allocated
	memset(&m_Data, 0, sizeof(m_Data));
	projectiledata_t *Data = &m_Data;

	Data->Damage = atof(GetFirstScriptVar("reg.proj.dmg"));
	Data->flDamageAOERange = atof(GetFirstScriptVar("reg.proj.aoe.range"));
	Data->flDamageAOEAttn = atof(GetFirstScriptVar("reg.proj.aoe.falloff"));
	Data->CollideHitBox = atoi(GetFirstScriptVar("reg.proj.collidehitbox")) ? true : false;
	Data->sDamageType = GetFirstScriptVar("reg.proj.dmgtype");
	Data->IgnoreNPC = atoi(GetFirstScriptVar("reg.proj.ignorenpc")) ? true : false;		//Thothie DEC2007a - for certain magic projectiles that pass through models
	Data->IgnoreWorld = atoi(GetFirstScriptVar("reg.proj.ignoreworld")) ? true : false; //Thothie FEB2009_16 - float through walls
}

// From Classic's CGenericItem::TossProjectile (giprojectile.cpp:56). msscript: only a monster tosses one here (Classic's
// bows and crossbows, items tossing projectiles, are a player's)
void CMSProjectile::TossProjectile(CBaseEntity *pTossDevice, Vector &vOrigin, Vector &vVelocity, float flDamage)
{
	TypeCheck;
	if (!pTossDevice)
		return;

	if (pTossDevice->IsMSMonster())
	{
		CBaseEntity *pOwner = pTossDevice->RetrieveEntity(ENT_EXPOWNER);
		if (pOwner)
			StoreEntity(pOwner, ENT_EXPOWNER);
		else
			StoreEntity(pTossDevice, ENT_EXPOWNER);
	}
	pev->owner = pTossDevice->edict();

	ClearBits(lProperties, GI_JUSTSPAWNED);
	SetBits(Properties, ITEM_PROJECTILE);
	if (WorldModel.len())
		SET_MODEL(edict(), WorldModel);
	pev->origin = vOrigin;
	pev->velocity = vVelocity;
	m_Data.Speed = vVelocity.Length();
	pev->angles = UTIL_VecToAngles(pev->velocity);
	pev->movetype = MOVETYPE_TOSS;
	pev->solid = SOLID_TRIGGER;
	if (flDamage != -99999.0f)
		m_Data.Damage = flDamage;
	m_TimeExpire = gpGlobals->time + ExpireTime;
	float Width = CBaseEntity::Volume(), Height = CBaseEntity::Volume();
	UTIL_SetSize(pev, Vector(-(Width / 2), -(Width / 2), 0), Vector((Width / 2), (Width / 2), Height));
	UTIL_SetOrigin(pev, pev->origin);
	pTossDevice->StoreEntity(this, ENT_LASTPROJECTILE);
	m_TimeTossed = gpGlobals->time;
	MSSlow_Update(this);
	ALERT(at_console, "msscript: %s tosses %s (#%d) from (%.0f %.0f %.0f) at %.0f units/s, %.1f damage\n", pTossDevice->DisplayName(), ItemName.c_str(),
		  entindex(), vOrigin.x, vOrigin.y, vOrigin.z, m_Data.Speed, m_Data.Damage);
	CallScriptEvent("game_tossprojectile");
	Think(); //Check the first frame
}

// From Classic's CGenericItem::ProjectileTouch (giprojectile.cpp:122)
void CMSProjectile::ProjectileTouch(CBaseEntity *pOther)
{
	TypeCheck;

	if (pev->owner == pOther->edict() || pOther->MSMoveType == MOVETYPE_ARROW || !FBitSet(MSProperties(), ITEM_PROJECTILE))
		return;

	float dmgMultiplier = 1.0f;

	//Thothie - trying to fix sounds of arrows always coming from 0x0x0
	Vector old_location;
	old_location = pev->origin;

	Vector vForward;
	if (pev->velocity.Length())
		vForward = pev->velocity;
	else
	{
		UTIL_MakeVectorsPrivate(Vector(-pev->angles.x, pev->angles.y, pev->angles.z), pev->velocity, NULL, NULL);
		pev->velocity = pev->velocity * m_Data.Speed;
	}

	if ((pOther->MyMonsterPointer() && !pOther->IsAlive()))
		return; //Hit a dead monster, keep going

	damage_t Damage;
	CBaseEntity *pDamageEnt = NULL;

	CBaseEntity *pOwner = RetrieveEntity(ENT_EXPOWNER);
	if (pOwner && !m_Data.IgnoreNPC)
	{
		if (pOwner->IsPlayer())
		{
			CMSMonster *pMonsterOwner = (CMSMonster *)pOwner;
			dmgMultiplier = pMonsterOwner->GetSkillStat(m_Data.StatPower, m_Data.PropPower) / STATPROP_MAX_VALUE;
			dmgMultiplier = max(dmgMultiplier, 0.001f);
		}

		clrmem(Damage);
		Damage.pInflictor = this;
		Damage.pAttacker = pOwner;
		Damage.vecSrc = pev->origin;
		Damage.vecEnd = pev->origin + vForward;
		Damage.flRange = m_Data.flDamageAOERange;
		Damage.flDamage = m_Data.Damage * dmgMultiplier;
		Damage.iDamageType = DMG_NEVERGIB | DMG_NOSKIN;
		Damage.flHitPercentage = 100.0f;
		Damage.sDamageType = m_Data.sDamageType;
		Damage.flAOERange = m_Data.flDamageAOERange;
		Damage.flAOEAttn = m_Data.flDamageAOEAttn;
		Damage.ExpUseProps = true;
		Damage.ExpStat = m_Data.StatExp;
		Damage.ExpProp = m_Data.PropExp;

		hitent_list Hits;
		DoDamage(Damage, Hits);
		pDamageEnt = Hits.ClosestHit();
	}

	//Thothie DEC2010_06 - trying to fix projectiles vs. big beasts (commented this out)
	if (pOther->IsMSMonster() && m_Data.CollideHitBox && !pDamageEnt)
	{
		//Just keep going if I hit a npc bounding box but not an actual hitbox
		return;
	}

	ALERT(at_console, "msscript: %s (#%d) lands at (%.0f %.0f %.0f) after %.2f s on %s%s\n", ItemName.c_str(), entindex(), pev->origin.x, pev->origin.y,
		  pev->origin.z, gpGlobals->time - m_TimeTossed, pOther->edict() == INDEXENT(0) ? "the world" : pOther->DisplayName(),
		  pDamageEnt ? UTIL_VarArgs(", hits %s", pDamageEnt->DisplayName()) : "");

	pev->origin = old_location; //Thothie AUG2011_15 - move back to location so sound plays from right spot
	CallScriptEvent("game_projectile_landed");

	if (!m_Data.IgnoreNPC)
		pev->origin = Damage.outTraceResult.vecEndPos;

	if (pDamageEnt &&
		pDamageEnt->pev->takedamage && !m_Data.IgnoreWorld)
	{
		if (FBitSet(pDamageEnt->pev->flags, FL_GODMODE) && !m_Data.IgnoreNPC) //Monster has godmode
		{
			//Delay removal, so further arrow code doesn't crash
			DelayedRemove();
			return;
		}

		static msstringlist Params;
		Params.clearitems();
		Params.add(EntToString(pDamageEnt));
		pev->origin = old_location; //Thothie AUG2011_15 - move back to location so sound plays from right spot
		CallScriptEvent("game_projectile_hitnpc", &Params);
		if (m_Data.IgnoreNPC)
			return;
		else
		{
			pev->solid = SOLID_NOT;
			MSMoveType = MOVETYPE_STUCKARROW;
		}
	}
	else
	{
		//No monster or monster I hit is dead or doesn't take damage
		pev->owner = NULL;
		pev->origin = old_location; //Thothie AUG2010_26 - move back to location so sound plays from right spot
		CallScriptEvent("game_projectile_hitwall");
	}

	m_TimeExpire = gpGlobals->time + ExpireTime;
	ClearBits(Properties, ITEM_PROJECTILE);

	pev->movetype = MOVETYPE_NONE;
	SetTouch(NULL);
}

// From Classic's CGenericItem::Projectile_Move (giprojectile.cpp:256)
void CMSProjectile::Projectile_Move()
{
	TypeCheck;

	if (MSMoveType == MOVETYPE_ARROW)
	{
		//Arrow flying through the air
		// msscript: one its script set spinning (setprop ent_me avelocity: the crystal chunk) keeps the engine's turn; the rest face their way
		if (pev->avelocity == g_vecZero)
			pev->angles = UTIL_VecToAngles(pev->velocity);

		if (FBitSet(MSProperties(), ITEM_PROJECTILE))
		{
			//Arrow that was shot - check for a hit
			pev->nextthink = gpGlobals->time;
			Projectile_CheckHit();
		}
	}
	else if (MSMoveType == MOVETYPE_STUCKARROW)
	{
		//Arrow stuck in a monster
		CBaseEntity *pOwner = m_AttachToEnt.Entity();
		if (!pOwner || !pOwner->IsAlive())
		{
			//Drop
			pev->movetype = MOVETYPE_TOSS;
			MSMoveType = MOVETYPE_NORMAL;
		}
	}
}

// From Classic's CGenericItem::Projectile_CheckHit (giprojectile.cpp:283): 36 units ahead of a flying projectile
void CMSProjectile::Projectile_CheckHit()
{
	if (m_Data.IgnoreNPC)
		return;

	TraceResult tr;
	Vector vecEnd = pev->origin + pev->velocity.Normalize() * 36;
	int trflags = MSTRACE_LARGEHITBOXES;
	MSTraceLine(pev->origin, vecEnd, dont_ignore_monsters, edict(), tr, trflags);

	if (tr.flFraction < 1.0)
	{
		CBaseEntity *pEntity = MSInstance(tr.pHit);
		if (pEntity)
			ProjectileTouch(pEntity);
#ifdef MSSCRIPT // msscript: a brush of the game's own (a func_wall, a door) is no object of the interpreter's: it is hit as the world is
		else if (tr.pHit && tr.pHit->v.solid == SOLID_BSP && MSInstance(INDEXENT(0)))
			ProjectileTouch(MSInstance(INDEXENT(0)));
#endif
	}
}

// From Classic's CGenericItem::Think (genericitem.cpp:1380): what a projectile does of it, every tenth of a second, and
// every frame while it flies
void CMSProjectile::Think()
{
	if (m_TimeRemove && gpGlobals->time >= m_TimeRemove)
	{
		m_TimeRemove = 0;
		ALERT(at_console, "msscript: %s (#%d) removed\n", ItemName.c_str(), entindex());
		SUB_Remove(); // the engine frees the edict, and this object with it (MSHost_EntityFreed)
		return;
	}
	if (!m_pOwner && m_TimeExpire && gpGlobals->time >= m_TimeExpire)
	{
		m_TimeExpire = 0;
		DelayedRemove();
	}

	RunScriptEvents();
	if (FBitSet(Properties, ITEM_PROJECTILE)) // msscript: in flight
		MSSlow_Update(this);

	pev->nextthink = gpGlobals->time + 0.1;
	Projectile_Move();
}
// From Classic's CGenericItem::DelayedRemove (genericitem.cpp:1536)
void CMSProjectile::DelayedRemove()
{
	if (!m_TimeRemove)
		m_TimeRemove = gpGlobals->time + 0.1;
	pev->nextthink = gpGlobals->time + 0.1;
}
// From Classic's CGenericItem::CounterEffect (genericitem.cpp:715): what the item hit answers (a shield's blow is a
// player's, none here). Without it CBaseEntity's and the monster's would answer each other for ever
void CMSProjectile::CounterEffect(CBaseEntity *pInflictor, int iEffect, void *pExtraData)
{
	switch (iEffect)
	{
	case CE_HITWORLD: //I hit a wall
		CallScriptEvent("hitwall"); //old
		CallScriptEvent("game_hitworld");
		break;
	case CE_HITMONSTER: //I hit an npc
		CallScriptEvent("game_hitnpc");
		break;
	}
}
// The engine's touch (a brush it flies into): Classic's touch is ProjectileTouch while the projectile flies, then
// CGenericItem::Touch (game_touch, when the script asked for it with projectiletouch)
void CMSProjectile::Touch(CBaseEntity *pOther)
{
	if (!pOther || m_TimeRemove)
		return;
	if (FBitSet(Properties, ITEM_PROJECTILE))
	{
		ProjectileTouch(pOther);
		return;
	}
	if (m_HandleTouch && (pOther->IsPlayer() || pOther->IsMSMonster()))
	{
		msstringlist Parameters;
		Parameters.add(EntToString(pOther));
		CallScriptEvent("game_touch", &Parameters);
	}
}

// From Classic's CGenericItemMgr::NewGenericItem (genericitem.cpp:93) and CGenericItem::Spawn (genericitem.cpp:511)
CMSProjectile *MSProjectile_New(msstring_ref ItemName)
{
	edict_t *pEdict = MSHost_GameEntity();
	if (!pEdict)
		return NULL;
	CMSProjectile *pItem = new CMSProjectile;
	MSHost_Bind(pEdict, pItem);
	pItem->ItemName = ItemName;
	pItem->StoreEntity(pItem, ENT_ME);
	pItem->ExpireTime = MSITEM_TIME_EXPIRE;
	SetBits(pItem->Properties, ITEM_GENERIC);
	if (!pItem->Script_Add(ItemScript(ItemName), pItem))
	{
		ALERT(at_console, "msscript: tossprojectile: no script %s\n", ItemScript(ItemName).c_str());
		pItem->SUB_Remove();
		return NULL;
	}
	pEdict->v.classname = MAKE_STRING("ms_item");
	pItem->CallScriptEvent("game_precache");
	pItem->CallScriptEvent("spawn"); //old
	pItem->CallScriptEvent("game_spawn");
	SetBits(pItem->lProperties, GI_JUSTSPAWNED);
	pEdict->v.nextthink = gpGlobals->time + 0.1;
	return pItem;
}

// The scripts a command names in a list of commands, and in the lists under its conditions: tossprojectile's projectile
// (its fifth parameter), applyeffect's effect (its second). A constant is a name by now; a name in a variable is only
// known as the command runs, and is reported where it is precached
static void FindNamed(scriptcmd_list &Cmds, msstring_ref Command, int Param, msstringlist &Names)
{
	for (int c = 0; c < Cmds.m_Cmds.size(); c++)
	{
		scriptcmd_t &Cmd = Cmds.m_Cmds[c];
		if (Cmd.Name() == Command && Cmd.Params() >= Param)
		{
			msstring &Name = Cmd.m_Params[Param];
			bool Known = false;
			for (int n = 0; n < Names.size(); n++)
				Known = Known || Names[n] == Name;
			if (!Known)
				Names.add(Name);
		}
		FindNamed(Cmd.m_IfCmds, Command, Param, Names);
		for (int e = 0; e < Cmd.m_ElseCmds.size(); e++)
			FindNamed(Cmd.m_ElseCmds[e], Command, Param, Names);
	}
}
static void FindNamed(CScript &Script, msstring_ref Command, int Param, msstringlist &Names)
{
	for (int e = 0; e < Script.m.Events.size(); e++)
		FindNamed(Script.m.Events[e].Commands, Command, Param, Names);
}
void MSProjectile_Precache(IScripted *pMonster)
{
	static msstringlist s_Done; // a script is precached once a map; the engine keeps its precaches until the next
	static float s_DoneTime = -1;
	if (gpGlobals->time < s_DoneTime)
		s_Done.clearitems(); // a new map: its clock starts again
	s_DoneTime = gpGlobals->time;

	msstringlist Names;
	for (int s = 0; s < pMonster->m_Scripts.size(); s++)
		FindNamed(*pMonster->m_Scripts[s], "tossprojectile", 5, Names);
	for (int n = 0; n < Names.size(); n++)
	{
		msstring Script = ItemScript(Names[n]);
		bool Done = false;
		for (int d = 0; d < s_Done.size(); d++)
			Done = Done || s_Done[d] == Script;
		if (Done)
			continue;
		s_Done.add(Script);
		// Read whole (its models and sounds are precached as it is read), so that the effects it applies to what it hits
		// are found and precached too (proj_poison's effects/effect_poison). Casual: a name in a variable finds no file
		CScript ProjScript;
		if (!ProjScript.Spawn(Script, NULL, NULL, false, true))
		{
			ALERT(at_console, "msscript: tossprojectile names %s, which is no projectile's script (a variable is only known as it is thrown)\n", Names[n].c_str());
			continue;
		}
		ALERT(at_console, "msscript: precaching projectile %s\n", Script.c_str());
		msstringlist Effects;
		FindNamed(ProjScript, "applyeffect", 2, Effects);
		for (int f = 0; f < Effects.size(); f++)
		{
			Done = false;
			for (int d = 0; d < s_Done.size(); d++)
				Done = Done || s_Done[d] == Effects[f];
			if (Done)
				continue;
			s_Done.add(Effects[f]);
			CScript EffectScript;
			if (EffectScript.Spawn(Effects[f], NULL, NULL, true, true))
				ALERT(at_console, "msscript: precaching %s, which %s applies\n", Effects[f].c_str(), Script.c_str());
			else
				ALERT(at_console, "msscript: %s applies %s, which is no script here\n", Script.c_str(), Effects[f].c_str());
		}
	}
}
