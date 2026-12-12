/*
 * ApolloRP_H9Uniform.inc -- H9: the uniforms (ARP_Uniforms, docs\ARP_UNIFORMS.txt) and the model force they wear through (ARP_ForceModel).
 *
 * ARP_ForceModel owns the player's model key while the force runs: it keeps each faction's players in a model of the faction's list. A uniform
 * is a model the force keeps in place of that rule while it is worn: ARP_Uniforms asks for it with ARP_H9_UniformModelOn and gives it back with
 * ARP_H9_UniformModelOff, and the force writes the models. Nothing else writes the key, so the two never fight.
 *
 * The natives are ARP_ForceModel's (library arp_forcemodel). A plugin that may run without it filters them (set_native_filter) and checks
 * LibraryExists("arp_forcemodel",LibType_Library) before it calls one.
 */

#if defined _ApolloRP_H9Uniform_included
	#endinput
#endif

#define _ApolloRP_H9Uniform_included

// Whether a uniform may be worn now: arp_h9_forcemodel 1 and Apollo RP's team play running (arp_teamplay_on; on an adventure map the force alone). 1 or 0.
// A sealed uniform (a space suit, always 1 below) needs no rule.
native ARP_H9_UniformRule()

// The player's faction as the force reads it (ApolloRP_H9Teams.inc): his team field; on an adventure map the faction his character had on the last
// roleplay map. 0 for none.
native ARP_H9_UniformTeam(id)

// Puts a uniform's model on a player and has the force keep it, whatever his faction's list says, until ARP_H9_UniformModelOff. The model he had
// before the first uniform is remembered (a second uniform over the first keeps that memory). A model the player sets himself while he wears it becomes
// the one he gets back, and the uniform's model is put on again. Returns 1 when it is on, 0 when the rule does not hold, the player is a bot or
// not in the game, or the name is empty. The caller checks that the model is installed. always 1: a sealed uniform (a space suit), put on and kept
// whatever the rule says, until ARP_H9_UniformModelOff.
native ARP_H9_UniformModelOn(id,const model[],always = 0)

// The model he had before his uniform (the one he gets back when he takes it off) into out: 1 when he wears one, else 0 and out is "".
native ARP_H9_UniformBefore(id,out[],len)

// Takes the uniform's model off: the model he had before it when his faction's list still holds it, else the force's own rule (his own model when the
// list has it, else one of the list); with the force off, his own model. Returns 1 when he wore one, 0 when not.
native ARP_H9_UniformModelOff(id)
