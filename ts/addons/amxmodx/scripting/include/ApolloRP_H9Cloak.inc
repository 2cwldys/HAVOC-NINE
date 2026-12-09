/*
 * ApolloRP_H9Cloak.inc -- H9: whether a player is under the cloaking device (ARP_H9Cloak, docs\ARP_CLOAK.txt). Whatever shows one player to another asks here.
 *
 * The cloak's look on the player is the sign: the Recon's of ts_matchmode, a colour that nothing else gives a translucent player. It needs fakemeta and no other plugin.
 */

#if defined _ApolloRP_H9Cloak_included
	#endinput
#endif

#define _ApolloRP_H9Cloak_included

#define H9_CLOAK_MODE 2          // kRenderTransTexture

stock const Float:H9_CLOAK_COLOUR[3] = {40.0,120.0,255.0}

stock bool:h9_cloaked(id)
{
	if(pev(id,pev_rendermode) != H9_CLOAK_MODE)
		return false

	new Float:colour[3]
	pev(id,pev_rendercolor,colour)

	return colour[0] == H9_CLOAK_COLOUR[0] && colour[1] == H9_CLOAK_COLOUR[1] && colour[2] == H9_CLOAK_COLOUR[2]
}
