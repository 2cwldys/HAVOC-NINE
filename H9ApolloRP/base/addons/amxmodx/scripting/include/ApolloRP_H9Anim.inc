/*
 * ApolloRP_H9Anim.inc -- H9: a menu of Apollo RP says that it is one (docs\CONTEXT_ANIMATIONS.txt).
 *
 * Included by ApolloRP.inc before everything else of Apollo RP, so in every plugin that has ApolloRP.inc the names show_menu and menu_display mean the two
 * functions here: they do what AMX Mod X's do and then tell ARP_H9Anim that an Apollo RP menu is up for that player. A plugin's author does nothing for it.
 * A server without ARP_H9Anim has the menus as they were.
 */

#if defined _ApolloRP_H9Anim_included
	#endinput
#endif

#define _ApolloRP_H9Anim_included

#include <amxmodx>
#include <newmenus>

// an Apollo RP menu has just been put up for the player (0: for everyone), for so many seconds (-1: until it is answered)
stock h9anim_menu_up(id,time)
{
	if(callfunc_begin("H9Anim_MenuUp","ARP_H9Anim.amxx") != 1)
		return

	callfunc_push_int(id)
	callfunc_push_int(time)
	callfunc_end()
}

// a menu with no keys is how an open one is taken away
stock h9anim_show_menu(index,keys,const menu[],time = -1,const title[] = "")
{
	new Result = show_menu(index,keys,menu,time,title)
	if(keys)
		h9anim_menu_up(index,time)

	return Result
}

stock h9anim_menu_display(id,menu,page = 0,time = -1)
{
	new Result = menu_display(id,menu,page,time)
	h9anim_menu_up(id,time)

	return Result
}

#define show_menu h9anim_show_menu
#define menu_display h9anim_menu_display
