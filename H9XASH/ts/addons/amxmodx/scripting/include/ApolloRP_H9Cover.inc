/*
 * ApolloRP_H9Cover.inc -- H9: who a player passes for (docs\ARP_UNIFORMS.txt). A disguise of ARP_Uniforms hides the name, the job and the faction of
 * its wearer from the people around him. Whatever shows one player to another asks here. Logs, out of character chat and the scoreboard keep the real name.
 *
 * Without ARP_Uniforms nobody is disguised: the forward has no one to answer it.
 */

#if defined _ApolloRP_H9Cover_included
	#endinput
#endif

#define _ApolloRP_H9Cover_included

// Answered by ARP_Uniforms: the name he passes for goes into name, the faction he passes for (ARP_H9_TEAM_*) is returned, 0 when he is not disguised.
forward ARP_H9_CoverAsk(id,name[33])

// The faction he passes for, with the name in name; 0 and name as it was when he is not disguised.
stock h9_cover(id,name[],len)
{
	static fwd = -1
	if(fwd < 0)
		fwd = CreateMultiForward("ARP_H9_CoverAsk",ET_CONTINUE,FP_CELL,FP_ARRAY)

	new cover[33],faction
	if(fwd < 0 || !ExecuteForward(fwd,faction,id,PrepareArray(cover,33,1)) || faction < 1)
		return 0

	copy(name,len,cover)

	return faction
}

// The name others know him by: his own, or his disguise's.
stock h9_seen_name(id,name[],len)
{
	get_user_name(id,name,len)
	h9_cover(id,name,len)
}
