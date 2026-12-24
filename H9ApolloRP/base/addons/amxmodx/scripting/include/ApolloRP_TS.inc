#if defined _ApolloRP_TS_included
	#endinput
#endif

#define _ApolloRP_TS_included

#define TS_MAX_WEAPONS 54   // H9: 39 the PPSh-41, 40 the laser rifle, 41 the Mech rocket launcher, 42 the red laser MG42, 43 the smart pistol, 44 the smart SMG, 45 the mining laser, 46 the flashlight and 47 to 51 Strategy's Sapper's Torch, construction kit, medpack, sentry kit and satchel of H9's reTS, after TS 3.0's own

stock ts_giveweapon(id,weapon,clip,extra)
{
	new weaponid[10],extraclip[10],extraflags[10]

	num_to_str(weapon,weaponid,9)
	num_to_str(clip,extraclip,9)
	num_to_str(extra,extraflags,9)

	new ent = ts_weaponspawn(weaponid,"5",extraclip,extraflags,Float:{0.0,0.0,0.0})
	if(!ent)
		return PLUGIN_CONTINUE

	force_use(id,ent)

	remove_entity(ent)

	return PLUGIN_HANDLED
}
