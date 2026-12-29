/*
 * ApolloRP_H9Spot.inc - whether a player can be put on a place of the map, and a free place beside somebody
 *
 * ARP_H9Stuck (/stuck) and ARP_H9Admin (arp_bring, arp_goto) put a player where these say he fits.
 */

#if defined _ApolloRP_H9Spot_included
	#endinput
#endif
#define _ApolloRP_H9Spot_included

#include <amxmodx>
#include <fakemeta>
#include <ApolloRP_Const>

#define ST_STAND  36.0          // a standing origin is this far above the floor
#define ST_EYE    28.0          // his eyes above his origin
#define ST_GROUND 128.0         // how far below him there must be ground
#define ST_NEAR   40.0          // another player this near (across) stands on the place
#define ST_TALL   72.0          // and this near up or down

// His body fits there (no wall, no player, no NPC), nobody else stands on it, his head is not in water or a wall nor his feet in slime or lava, and there is ground under him
stock bool:spot_free(id,const Float:at[3])
{
	new tr = create_tr2(),Float:p[3],Float:part,bool:ok,c
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,id,tr)
	ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
	if(ok)
	{
		p[0] = at[0]
		p[1] = at[1]
		p[2] = at[2] + ST_EYE
		c = engfunc(EngFunc_PointContents,p)
		ok = c != CONTENTS_WATER && c != CONTENTS_SLIME && c != CONTENTS_LAVA && c != CONTENTS_SOLID && c != CONTENTS_SKY
		p[2] = at[2] - ST_STAND + 4.0
		c = engfunc(EngFunc_PointContents,p)
		ok = ok && c != CONTENTS_SLIME && c != CONTENTS_LAVA
	}
	if(ok)
	{
		p[0] = at[0]
		p[1] = at[1]
		p[2] = at[2] - ST_GROUND
		engfunc(EngFunc_TraceHull,at,p,IGNORE_MONSTERS,HULL_HUMAN,id,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part < 1.0
		if(ok)
		{
			get_tr2(tr,TR_vecEndPos,p)
			p[2] -= ST_STAND + 2.0
			ok = engfunc(EngFunc_PointContents,p) != CONTENTS_SKY
		}
	}
	free_tr2(tr)

	for(new o = 1;ok && o <= MAX_PLAYERS;o++)
	{
		if(o == id || !is_user_alive(o))
			continue
		pev(o,pev_origin,p)
		if(floatabs(p[2] - at[2]) < ST_TALL && floatsqroot((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1])) < ST_NEAR)
			ok = false
	}

	return ok
}

// A free place beside a point where somebody stands: near him, on his floor or a step up or down, with nothing between him and it. id is put there
stock bool:spot_beside(id,const Float:from[3],Float:yaw,Float:out[3])
{
	static const Float:turns[] = {0.0,45.0,315.0,90.0,270.0,135.0,225.0,180.0}
	static const Float:steps[] = {1.0,19.0,-17.0,37.0}
	new tr = create_tr2(),Float:part,bool:found
	for(new Float:dist = 48.0;!found && dist <= 144.0;dist += 32.0)
		for(new i;!found && i < sizeof turns;i++)
			for(new s;!found && s < sizeof steps;s++)
			{
				out[0] = from[0] + floatcos(yaw + turns[i],degrees) * dist
				out[1] = from[1] + floatsin(yaw + turns[i],degrees) * dist
				out[2] = from[2] + steps[s]
				if(!spot_free(id,out))
					continue
				engfunc(EngFunc_TraceLine,from,out,IGNORE_MONSTERS,0,tr)
				get_tr2(tr,TR_flFraction,part)
				found = part >= 1.0
			}
	free_tr2(tr)

	return found
}
