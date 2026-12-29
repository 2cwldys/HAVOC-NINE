/*
 * ApolloRP_H9Cfg.inc -- H9: a number or a text that configs\arp\arp.cfg gives a cvar, read from the file.
 *
 * Apollo RP registers its items in the core's precache (the forward ARP_RegisterItems), and the server executes arp.cfg only after the plugins'
 * precache, so on a server's first map a cvar that arp.cfg sets is still its default when an item is registered. A plugin that registers an item
 * only when a switch is on reads the switch here. When arp.cfg does not name the cvar, `def` is the answer.
 *
 * g_H9Off is every cvar of H9's additions: its name and the value that is stock Apollo RP, or H9OFF_DETAIL for one that only shapes an addition
 * another switch turns off. arp_h9 0 (ARP_H9Switch) holds them there, and h9_cfg_num and h9_cfg_text answer the stock value then.
 */

#if defined _ApolloRP_H9Cfg_included
	#endinput
#endif

#define _ApolloRP_H9Cfg_included

#include <amxmodx>

#define H9OFF_DETAIL "-"

enum _:H9OFF_ROW
{
	H9OFF_NAME[32],
	H9OFF_STOCK[8]
}

stock const g_H9Off[][H9OFF_ROW] =
{
	{"arp_h9_vgui","0"},
	{"arp_h9_adventure","0"},
	{"arp_h9_adventure_teams","0"},
	{"arp_h9_adventure_guns","0"},
	{"msscript_mutants","0"},
	{"tsrp_roambots_halt","0"},
	{"tsrp_roambots_seize","0"},
	{"tsrp_roambots_shove","0"},
	{"arp_hud_panel","0"},
	{"arp_h9_plaque","0"},
	{"arp_h9_plaque_level","0"},
	{"arp_h9_zone_hint","0"},
	{"arp_h9_zone_face","0"},
	{"arp_h9_itemhover","0"},
	{"arp_h9_itemicon","0"},
	{"arp_h9_itemglow","0"},
	{"arp_h9_itemmodels","0"},
	{"arp_h9_toast","0"},
	{"arp_h9_hidenames","0"},
	{"arp_h9_hideteamdots","0"},
	{"arp_h9_credits","0"},
	{"arp_h9_ships","0"},
	{"arp_h9_factions","0"},
	{"arp_h9_factions_relations","0"},
	{"arp_h9_faction_window","0"},
	{"arp_h9_faction_models",""},
	{"arp_h9_bank_window","0"},
	{"arp_h9_ships_room_wait","0"},
	{"arp_h9_ships_smuggle","0"},
	{"arp_h9_ships_cruise","0"},
	{"arp_h9_ships_ambience","0"},
	{"arp_h9_ships_flight_sounds","0"},
	{"arp_h9_ships_sound_reach","0"},
	{"arp_h9_ships_shake","100"},
	{"arp_h9_ships_from_sky","0"},
	{"arp_h9_ships_ramp","0"},
	{"arp_h9_ships_space_fuel","-1"},
	{"arp_h9_payday_clock","0"},
	{"arp_h9_logout_wait","0"},
	{"arp_h9_uniform_sounds","0"},
	{"arp_h9_law_contraband_stars","0"},
	{"arp_h9_law_player_seize","0"},
	{"arp_h9_ships_stash_space","0"},
	{"arp_h9_ships_own_game","0"},
	{"arp_h9_ships_keep_course","0"},
	{"arp_h9_ships_password","0"},
	{"arp_h9_gate","0"},
	{"arp_h9_gate_wait",H9OFF_DETAIL},
	{"arp_h9_gate_home",H9OFF_DETAIL},
	{"arp_h9_tags","0"},
	{"arp_h9_tags_max",H9OFF_DETAIL},
	{"arp_h9_tags_ask",H9OFF_DETAIL},
	{"arp_h9_tax","0"},
	{"arp_h9_tax_manual","0"},
	{"arp_h9_tax_evict","0"},
	{"arp_h9_tax_treasury","0"},
	{"arp_h9_pay_percent","100"},
	{"arp_h9_payday","0"},
	{"arp_h9_piecepay","0"},
	{"arp_h9_recruit","0"},
	{"arp_h9_shopbuy","0"},
	{"arp_h9_npcmove","0"},
	{"arp_h9_salesmen","0"},
	{"arp_h9_salesmen_respawn",H9OFF_DETAIL},
	{"arp_h9_salesmen_models",H9OFF_DETAIL},
	{"arp_h9_market","0"},
	{"arp_thirst_enabled","0"},
	{"arp_h9_thirst_keep","0"},
	{"arp_h9_inv_window","0"},
	{"arp_h9_inv_slots","0"},
	{"arp_h9_inv_persist","0"},
	{"arp_h9_search","0"},
	{"arp_h9_search_money","0"},
	{"arp_h9_deathloot","0"},
	{"arp_h9_botloot","0"},
	{"arp_h9_gear","0"},
	{"arp_h9_gear_repair",H9OFF_DETAIL},
	{"arp_h9_boxglow","0"},
	{"arp_h9_restraints","0"},
	{"arp_h9_cuffsprite","0"},
	{"arp_h9_ctxmenu","0"},
	{"arp_h9_wrist","0"},
	{"arp_teamplay","0"},
	{"arp_h9_team_inplay","0"},
	{"arp_h9_propclip","0"},
	{"arp_h9_doorlock","0"},
	{"arp_h9_panels","0"},
	{"arp_h9_spawnprotect","0"},
	{"arp_h9_marks","0"},
	{"arp_h9_marks_wanted",H9OFF_DETAIL},
	{"arp_h9_marks_npcs",H9OFF_DETAIL},
	{"arp_h9_marks_stars","0"},
	{"arp_h9_forcemodel","0"},
	{"arp_h9_bot_jobs",""},
	{"arp_h9_siege","0"},
	{"arp_h9_siege_cmd","0"},
	{"arp_h9_siege_writ","0"},
	{"arp_h9_town_hand","0"},
	{"arp_h9_claim","0"},
	{"arp_h9_claimant_job",""},
	{"arp_h9_claimant_right",""},
	{"arp_h9_siege_doors","0"},
	{"arp_h9_holder_doors","0"},
	{"arp_h9_holder_names","0"},
	{"arp_h9_holder_hud","0"},
	{"arp_h9_holder_hire","0"},
	{"arp_h9_holder_recruit","0"},
	{"arp_h9_siege_alarm","0"},
	{"arp_h9_siege_bots","0"},
	{"arp_h9_stories","0"},
	{"arp_h9_npcvoice","0"},
	{"arp_h9_siege_places","0"},
	{"arp_h9_uniforms","0"},
	{"arp_h9_guns","0"},
	{"arp_h9_guns_held","0"},
	{"arp_h9_attach_price","0"},
	{"arp_h9_homes","0"},
	{"arp_h9_vault","0"},
	{"arp_h9_trash","0"},
	{"arp_h9_fountains","0"},
	{"arp_h9_starve","0"},
	{"arp_h9_water","0"},
	{"arp_h9_shielding","0"},
	{"arp_h9_turrets","0"},
	{"arp_h9_guards","0"},
	{"arp_h9_factionai","0"},
	{"arp_h9_logoff_spot","0"},
	{"arp_h9_autospawn","0"},
	{"arp_h9_webnote","0"},
	{"arp_h9_cloak","0"},
	{"arp_h9_scan","0"},
	{"arp_h9_beamfx","0"},
	{"arp_h9_beamfx_spawn","0"},
	{"arp_h9_beamfx_npc","0"},
	{"arp_h9_central_leavetime","0"},
	{"arp_h9_wanted","0"},
	{"arp_h9_town_law","0"},
	{"arp_h9_law_fine","0"},
	{"arp_h9_hunters","0"},
	{"arp_h9_follow","0"},
	{"arp_h9_law_take","0"},
	{"arp_h9_chars","0"},
	{"arp_h9_uniforms_disguise","0"},
	{"arp_h9_uniforms_custom","0"},
	{"arp_h9_uniforms_custom_block",H9OFF_DETAIL},
	{"arp_h9_central","0"},
	{"arp_h9_central_notice","0"},
	{"arp_h9_central_unsafe_notice","0"},
	{"arp_h9_central_names","0"},
	{"arp_h9_ck_notice","0"},
	{"arp_h9_combatlog","0"},
	{"arp_h9_opendoor","0"},
	{"arp_h9_ooc_cooldown","0"},
	{"arp_h9_stuck","0"},
	{"arp_h9_air","0"},
	{"arp_h9_air_cycle",H9OFF_DETAIL},
	{"arp_h9_transporter","0"},
	{"arp_h9_sit","0"},
	{"arp_h9_mech","0"},
	{"arp_h9_craft","0"},
	{"arp_h9_stalls","0"},
	{"arp_h9_mining","0"},
	{"arp_h9_spice_addiction","0"},
	{"arp_h9_carry","0"},
	{"arp_h9_cloning","0"},
	{"arp_h9_elockpick","0"},
	// the rest only shape an addition whose switch is above
	{"arp_h9_central_debug",H9OFF_DETAIL},
	{"arp_h9_cloning_price",H9OFF_DETAIL},
	{"arp_h9_cloning_spot",H9OFF_DETAIL},
	{"arp_h9_elockpick_price",H9OFF_DETAIL},
	{"arp_h9_elockpick_time",H9OFF_DETAIL},
	{"arp_h9_elockpick_stars",H9OFF_DETAIL},
	{"arp_h9_rob_open","0"},
	{"arp_h9_rob_stars",H9OFF_DETAIL},
	{"arp_h9_combatlog_bank",H9OFF_DETAIL},
	{"arp_h9_combatlog_skills",H9OFF_DETAIL},
	{"arp_h9_hunters_all",H9OFF_DETAIL},
	{"arp_h9_hunters_near",H9OFF_DETAIL},
	{"arp_h9_hunters_far",H9OFF_DETAIL},
	{"arp_h9_hunters_wait",H9OFF_DETAIL},
	{"arp_h9_hunters_again",H9OFF_DETAIL},
	{"arp_h9_hunters_kind",H9OFF_DETAIL},
	{"arp_h9_hunters_ms_share",H9OFF_DETAIL},
	{"arp_h9_guards_auto",H9OFF_DETAIL},
	{"arp_h9_guard_range",H9OFF_DETAIL},
	{"arp_h9_guard_chase",H9OFF_DETAIL},
	{"arp_h9_guard_respawn",H9OFF_DETAIL},
	{"arp_h9_guard_damage",H9OFF_DETAIL},
	{"arp_h9_guard_damage_mode",H9OFF_DETAIL},
	{"arp_h9_guard_gunmodel",H9OFF_DETAIL},
	{"arp_h9_guard_gun",H9OFF_DETAIL},
	{"arp_h9_factionai_help",H9OFF_DETAIL},
	{"arp_h9_patrols",H9OFF_DETAIL},
	{"arp_h9_patrols_every",H9OFF_DETAIL},
	{"arp_h9_civilians",H9OFF_DETAIL},
	{"arp_h9_patrols_towns","0"},
	{"arp_h9_npc_footing","0"},
	{"arp_h9_npc_spread","0"},
	{"arp_h9_npc_reach",H9OFF_DETAIL},
	{"arp_h9_doors_autoclose",H9OFF_DETAIL},
	{"arp_h9_factionai_follow_far",H9OFF_DETAIL},
	{"arp_h9_factionai_defend","0"},
	{"arp_h9_claim_secs",H9OFF_DETAIL},
	{"arp_h9_cops_pro",H9OFF_DETAIL},
	{"arp_h9_deathloot_time",H9OFF_DETAIL},
	{"arp_h9_botloot_min",H9OFF_DETAIL},
	{"arp_h9_botloot_max",H9OFF_DETAIL},
	{"arp_h9_botloot_chance",H9OFF_DETAIL},
	{"arp_h9_botloot_items",H9OFF_DETAIL},
	{"arp_h9_ctx_cuff",H9OFF_DETAIL},
	{"arp_h9_ctx_fine",H9OFF_DETAIL},
	{"arp_h9_ctx_fine_amounts",H9OFF_DETAIL},
	{"arp_h9_ctx_give",H9OFF_DETAIL},
	{"arp_h9_ctx_give_amounts",H9OFF_DETAIL},
	{"arp_h9_ctx_range",H9OFF_DETAIL},
	{"arp_h9_heal","0"},
	{"arp_h9_greet","0"},
	{"arp_h9_radio","0"},
	{"arp_h9_radar","0"},
	{"arp_h9_heal_medic",H9OFF_DETAIL},
	{"arp_h9_insurgent_access",H9OFF_DETAIL},
	{"arp_h9_homes_slots",H9OFF_DETAIL},
	{"arp_h9_vault_slots",H9OFF_DETAIL},
	{"arp_h9_vault_cells",H9OFF_DETAIL},
	{"arp_h9_npcvoice_idle",H9OFF_DETAIL},
	{"arp_h9_trash_refill",H9OFF_DETAIL},
	{"arp_h9_trash_empty",H9OFF_DETAIL},
	{"arp_h9_fountain_drink",H9OFF_DETAIL},
	{"arp_h9_fountain_pause",H9OFF_DETAIL},
	{"arp_h9_starve_damage",H9OFF_DETAIL},
	{"arp_h9_starve_every",H9OFF_DETAIL},
	{"arp_h9_starve_noise_min",H9OFF_DETAIL},
	{"arp_h9_starve_noise_max",H9OFF_DETAIL},
	{"arp_h9_shielding_yellow",H9OFF_DETAIL},
	{"arp_h9_shielding_green",H9OFF_DETAIL},
	{"arp_h9_shielding_blue",H9OFF_DETAIL},
	{"arp_h9_shielding_violet",H9OFF_DETAIL},
	{"arp_h9_shielding_recharge",H9OFF_DETAIL},
	{"arp_h9_shielding_delay",H9OFF_DETAIL},
	{"arp_h9_shielding_fall",H9OFF_DETAIL},
	{"arp_h9_shielding_price",H9OFF_DETAIL},
	{"arp_h9_turret_price",H9OFF_DETAIL},
	{"arp_h9_turret_pad_price",H9OFF_DETAIL},
	{"arp_h9_cloak_time",H9OFF_DETAIL},
	{"arp_h9_cloak_wait",H9OFF_DETAIL},
	{"arp_h9_cloak_opacity",H9OFF_DETAIL},
	{"arp_h9_scan_radius",H9OFF_DETAIL},
	{"arp_h9_scan_time",H9OFF_DETAIL},
	{"arp_h9_scan_wait",H9OFF_DETAIL},
	{"arp_h9_central_grace",H9OFF_DETAIL},
	{"arp_h9_ships_travel",H9OFF_DETAIL},
	{"arp_h9_ships_trip_fuel",H9OFF_DETAIL},
	{"arp_h9_ships_trip_wait",H9OFF_DETAIL},
	{"arp_h9_ships_return",H9OFF_DETAIL},
	{"arp_h9_factions_fee",H9OFF_DETAIL},
	{"arp_h9_factions_pay",H9OFF_DETAIL},
	{"arp_h9_uniforms_hide",H9OFF_DETAIL},
	{"arp_h9_uniforms_only","0"},
	{"arp_h9_spacesuit","0"},
	{"arp_h9_spacesuit_price",H9OFF_DETAIL},
	{"arp_h9_vacuum_damage",H9OFF_DETAIL},
	{"arp_h9_vacuum_every",H9OFF_DETAIL},
	{"arp_h9_vacuum_sounds","0"},
	{"arp_h9_vacuum_prefix",H9OFF_DETAIL},
	{"arp_h9_vacuum_force","0"},
	{"arp_h9_vacuum_gravity","1"},
	{"arp_h9_oxygen","0"},
	{"arp_h9_oxygen_minutes",H9OFF_DETAIL},
	{"arp_h9_oxygen_fill",H9OFF_DETAIL},
	{"arp_h9_oxygen_tank_price",H9OFF_DETAIL},
	{"arp_h9_inv_stack",H9OFF_DETAIL},
	{"arp_h9_itemglow_color",H9OFF_DETAIL},
	{"arp_h9_itemglow_radius",H9OFF_DETAIL},
	{"arp_h9_itemglow_time",H9OFF_DETAIL},
	{"arp_h9_itemicon_max",H9OFF_DETAIL},
	{"arp_h9_itemicon_scale",H9OFF_DETAIL},
	{"arp_h9_marks_height",H9OFF_DETAIL},
	{"arp_h9_marks_scale",H9OFF_DETAIL},
	{"arp_h9_models_ins",H9OFF_DETAIL},
	{"arp_h9_models_msr",H9OFF_DETAIL},
	{"arp_h9_models_pro",H9OFF_DETAIL},
	{"arp_h9_propclip_auto",H9OFF_DETAIL},
	{"arp_h9_market_every",H9OFF_DETAIL},
	{"arp_h9_market_fixed",H9OFF_DETAIL},
	{"arp_h9_market_max",H9OFF_DETAIL},
	{"arp_h9_market_min",H9OFF_DETAIL},
	{"arp_h9_market_trade",H9OFF_DETAIL},
	{"arp_h9_recruit_wait",H9OFF_DETAIL},
	{"arp_h9_enlist","0"},
	{"arp_h9_enlist_kit",H9OFF_DETAIL},
	{"arp_h9_ranks","0"},
	{"arp_h9_ranks_mutant","0"},
	{"arp_h9_ranks_mutant_kills","1"},
	{"arp_h9_kill_xp","0"},
	{"arp_h9_ranks_boss","0"},
	{"arp_h9_ranks_wanted",H9OFF_DETAIL},
	{"arp_h9_ranks_enemy",H9OFF_DETAIL},
	{"arp_h9_ranks_soldier",H9OFF_DETAIL},
	{"arp_h9_ranks_again",H9OFF_DETAIL},
	{"arp_h9_ranks_innocent",H9OFF_DETAIL},
	{"arp_h9_ranks_prole_kills",H9OFF_DETAIL},
	{"arp_h9_ranks_strikes",H9OFF_DETAIL},
	{"arp_h9_ranks_days",H9OFF_DETAIL},
	{"arp_h9_ranks_window","0"},
	{"arp_h9_ranks_remove","0"},
	{"arp_h9_ranks_removed",H9OFF_DETAIL},
	{"arp_h9_ranks_fine",H9OFF_DETAIL},
	{"arp_h9_rope_length",H9OFF_DETAIL},
	{"arp_h9_search_range",H9OFF_DETAIL},
	{"arp_h9_ships_announce",H9OFF_DETAIL},
	{"arp_h9_ships_autostash",H9OFF_DETAIL},
	{"arp_h9_ships_cells_price",H9OFF_DETAIL},
	{"arp_h9_ships_clear",H9OFF_DETAIL},
	{"arp_h9_ships_deed_fee",H9OFF_DETAIL},
	{"arp_h9_ships_flight",H9OFF_DETAIL},
	{"arp_h9_ships_fuel_price",H9OFF_DETAIL},
	{"arp_h9_ships_fuel_unit",H9OFF_DETAIL},
	{"arp_h9_ships_impound",H9OFF_DETAIL},
	{"arp_h9_ships_laser_price",H9OFF_DETAIL},
	{"arp_h9_ships_near",H9OFF_DETAIL},
	{"arp_h9_ships_recall_fee",H9OFF_DETAIL},
	{"arp_h9_law_maps",H9OFF_DETAIL},
	{"arp_h9_wanted_again",H9OFF_DETAIL},
	{"arp_h9_wanted_attack",H9OFF_DETAIL},
	{"arp_h9_wanted_civil",H9OFF_DETAIL},
	{"arp_h9_wanted_civil_people","0"},
	{"arp_h9_wanted_crime",H9OFF_DETAIL},
	{"arp_h9_wanted_for",H9OFF_DETAIL},
	{"arp_h9_wanted_hit",H9OFF_DETAIL},
	{"arp_h9_wanted_kill",H9OFF_DETAIL},
	{"arp_h9_wanted_max",H9OFF_DETAIL},
	{"arp_h9_wanted_own",H9OFF_DETAIL},
	{"arp_h9_wanted_pay",H9OFF_DETAIL},
	{"arp_h9_wanted_payoff","0"},
	{"arp_h9_wanted_payoff_pct",H9OFF_DETAIL},
	{"arp_h9_wanted_payee",H9OFF_DETAIL},
	{"arp_h9_wanted_reward",H9OFF_DETAIL},
	{"arp_h9_wanted_sink",H9OFF_DETAIL},
	{"arp_h9_wanted_spare",H9OFF_DETAIL},
	{"arp_h9_law_contraband",H9OFF_DETAIL},
	{"arp_h9_law_dealers",H9OFF_DETAIL},
	{"arp_h9_ships_recall_wait",H9OFF_DETAIL},
	{"arp_h9_ships_scuttle",H9OFF_DETAIL},
	{"arp_h9_ships_scuttle_pct",H9OFF_DETAIL},
	{"arp_h9_ships_scuttle_scrap",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_every",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_msg",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_rgb",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_scope",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_town_rgb",H9OFF_DETAIL},
	{"arp_h9_siege_alarm_vol",H9OFF_DETAIL},
	{"arp_h9_siege_doors_close",H9OFF_DETAIL},
	{"arp_h9_siege_doors_scope",H9OFF_DETAIL},
	{"arp_h9_siege_writ_cost",H9OFF_DETAIL},
	{"arp_h9_siege_writ_minutes",H9OFF_DETAIL},
	{"arp_h9_siege_writ_wait",H9OFF_DETAIL},
	{"arp_h9_siege_writ_war",H9OFF_DETAIL},
	{"arp_h9_siege_writ_holders",H9OFF_DETAIL},
	{"arp_h9_tax_evict_debt",H9OFF_DETAIL},
	{"arp_h9_tax_evict_tolls",H9OFF_DETAIL},
	{"arp_h9_tax_flat",H9OFF_DETAIL},
	{"arp_h9_tax_minutes",H9OFF_DETAIL},
	{"arp_h9_tax_percent",H9OFF_DETAIL},
	{"arp_h9_trade_range",H9OFF_DETAIL},
	{"arp_h9_trade_timeout",H9OFF_DETAIL},
	{"arp_h9_stuck_time",H9OFF_DETAIL},
	{"arp_h9_stuck_combat",H9OFF_DETAIL},
	{"arp_h9_stuck_cooldown",H9OFF_DETAIL},
	{"arp_h9_craft_own",H9OFF_DETAIL},
	{"arp_h9_craft_map",H9OFF_DETAIL},
	{"arp_h9_craft_apart",H9OFF_DETAIL},
	{"arp_h9_craft_reach",H9OFF_DETAIL},
	{"arp_h9_craft_skill_bonus",H9OFF_DETAIL},
	{"arp_h9_craft_skill_grade",H9OFF_DETAIL},
	{"arp_h9_craft_best",H9OFF_DETAIL},
	{"arp_h9_craft_resale",H9OFF_DETAIL},
	{"arp_h9_craft_xp_fade",H9OFF_DETAIL},
	{"arp_h9_stalls_own",H9OFF_DETAIL},
	{"arp_h9_stalls_map",H9OFF_DETAIL},
	{"arp_h9_stalls_apart",H9OFF_DETAIL},
	{"arp_h9_stalls_reach",H9OFF_DETAIL},
	{"arp_h9_stalls_tax",H9OFF_DETAIL},
	{"arp_h9_stalls_model",H9OFF_DETAIL},
	{"arp_h9_mining_keep",H9OFF_DETAIL},
	{"arp_h9_mining_light",H9OFF_DETAIL},
	{"arp_h9_spice_fine",H9OFF_DETAIL},
	{"arp_h9_spice_time",H9OFF_DETAIL},
	{"arp_h9_spice_health",H9OFF_DETAIL},
	{"arp_h9_spice_resist",H9OFF_DETAIL},
	{"arp_h9_spice_damage",H9OFF_DETAIL},
	{"arp_h9_spice_haze",H9OFF_DETAIL},
	{"arp_h9_spice_addict_dose",H9OFF_DETAIL},
	{"arp_h9_spice_addict_min",H9OFF_DETAIL},
	{"arp_h9_spice_crave_time",H9OFF_DETAIL},
	{"arp_h9_spice_afk",H9OFF_DETAIL},
	{"arp_h9_spice_withdraw_health",H9OFF_DETAIL},
	{"arp_h9_spice_withdraw_hunger",H9OFF_DETAIL},
	{"arp_h9_spice_fit_min",H9OFF_DETAIL},
	{"arp_h9_spice_fit_max",H9OFF_DETAIL},
	{"arp_h9_spice_growl_min",H9OFF_DETAIL},
	{"arp_h9_spice_growl_max",H9OFF_DETAIL},
	{"arp_h9_spice_growl_volume",H9OFF_DETAIL},
	{"arp_h9_spice_cure_price",H9OFF_DETAIL},
	{"arp_h9_carry_base",H9OFF_DETAIL},
	{"arp_h9_carry_backpack_small",H9OFF_DETAIL},
	{"arp_h9_carry_backpack_large",H9OFF_DETAIL},
	{"arp_h9_carry_uniform",H9OFF_DETAIL},
	{"arp_h9_carry_suit",H9OFF_DETAIL},
	{"arp_h9_carry_spice",H9OFF_DETAIL},
	{"arp_h9_carry_strength",H9OFF_DETAIL},
	{"arp_h9_carry_strength_max",H9OFF_DETAIL},
	{"arp_h9_carry_default",H9OFF_DETAIL},
	{"arp_h9_carry_slow",H9OFF_DETAIL},
	{"arp_h9_carry_slow_min",H9OFF_DETAIL},
	{"arp_h9_carry_jump",H9OFF_DETAIL},
	{"arp_h9_carry_jump_min",H9OFF_DETAIL},
	{"arp_h9_carry_stunts",H9OFF_DETAIL},
	{"arp_h9_carry_fall",H9OFF_DETAIL},
	{"arp_h9_carry_fall_max",H9OFF_DETAIL},
	{"arp_h9_carry_noise",H9OFF_DETAIL},
	{"arp_h9_carry_noise_volume",H9OFF_DETAIL},
	{"arp_h9_carry_limit",H9OFF_DETAIL},
	{"arp_h9_carry_hud",H9OFF_DETAIL},
	{"arp_h9_piecepay_jobs",H9OFF_DETAIL},
	{"arp_h9_piecepay_afk",H9OFF_DETAIL},
	{"arp_h9_piecepay_cap",H9OFF_DETAIL},
	{"arp_h9_mech_price",H9OFF_DETAIL},
	{"arp_h9_mech_price_bm",H9OFF_DETAIL},
	{"arp_h9_mech_dealers",H9OFF_DETAIL},
	{"arp_h9_mech_health",H9OFF_DETAIL},
	{"arp_h9_mech_resist",H9OFF_DETAIL},
	{"arp_h9_mech_speed",H9OFF_DETAIL},
	{"arp_h9_mech_rockets",H9OFF_DETAIL},
	{"arp_h9_mech_m60_reserve",H9OFF_DETAIL},
	{"arp_h9_mech_bay",H9OFF_DETAIL},
	{"arp_h9_mech_reach",H9OFF_DETAIL},
	{"arp_h9_mech_repair_price",H9OFF_DETAIL},
	{"arp_h9_mech_repair_time",H9OFF_DETAIL},
	{"arp_h9_mech_sounds",H9OFF_DETAIL},
	{"arp_h9_mech_model_msr",H9OFF_DETAIL},
	{"arp_h9_mech_model_ins",H9OFF_DETAIL},
	{"arp_h9_mech_model_free",H9OFF_DETAIL},
	{"arp_h9_mech_save",H9OFF_DETAIL},
	{"arp_h9_mech_fx",H9OFF_DETAIL},
	{"arp_h9_mech_smoke",H9OFF_DETAIL},
	{"arp_h9_mech_wear","0"},
	{"arp_h9_mech_cooldown",H9OFF_DETAIL},
	{"arp_h9_mech_buyback",H9OFF_DETAIL},
	{"arp_h9_mech_buyback_bm",H9OFF_DETAIL},
	{"arp_h9_mech_silent",H9OFF_DETAIL},
	{"arp_h9_mech_rejoin",H9OFF_DETAIL},
	{"arp_h9_mech_ammo_rounds",H9OFF_DETAIL},
	{"arp_h9_mech_ammo_rockets",H9OFF_DETAIL},
	{"arp_h9_mech_laser_mult",H9OFF_DETAIL},
	// mends a fault of stock Apollo RP (a map's zones and trigger_multiple doors): it stays
	{"arp_h9_zonefix",H9OFF_DETAIL}
}

// arp_h9 is 0: by the line arp.cfg holds, else by the cvar as it stands (a server.cfg's, from the second map on)
stock bool:h9_all_off()
{
	return h9_cfg_line("arp_h9", cvar_exists("arp_h9") ? get_cvar_num("arp_h9") : 1) == 0;
}

stock h9_cfg_num(const name[], def)
{
	if (h9_all_off())
	{
		for (new i = 0; i < sizeof(g_H9Off); i++)
		{
			if (equali(g_H9Off[i][H9OFF_NAME], name) && !equal(g_H9Off[i][H9OFF_STOCK], H9OFF_DETAIL))
			{
				return str_to_num(g_H9Off[i][H9OFF_STOCK]);
			}
		}
	}
	return h9_cfg_line(name, def);
}

// The text arp.cfg's last line for a cvar gives it, of up to 1023 characters; what is in out stays without one
stock h9_cfg_text(const name[], out[], len)
{
	if (h9_all_off())
	{
		for (new i = 0; i < sizeof(g_H9Off); i++)
		{
			if (equali(g_H9Off[i][H9OFF_NAME], name) && !equal(g_H9Off[i][H9OFF_STOCK], H9OFF_DETAIL))
			{
				copy(out, len, g_H9Off[i][H9OFF_STOCK]);
				return;
			}
		}
	}

	new path[128];
	get_configsdir(path, charsmax(path));
	add(path, charsmax(path), "/arp/arp.cfg");

	new fp = fopen(path, "r");
	if (!fp)
	{
		return;
	}

	static line[1152], right[1024];
	new left[48];
	while (!feof(fp))
	{
		line[0] = 0;
		fgets(fp, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == '/' || line[0] == ';')
		{
			continue;
		}
		left[0] = 0;
		right[0] = 0;
		parse(line, left, charsmax(left), right, charsmax(right));
		if (equali(left, name))
		{
			copy(out, len, right);
		}
	}
	fclose(fp);
}

// The number arp.cfg's last line for a cvar gives it, def without one
stock h9_cfg_line(const name[], def)
{
	new path[128];
	get_configsdir(path, charsmax(path));
	add(path, charsmax(path), "/arp/arp.cfg");

	new fp = fopen(path, "r");
	if (!fp)
	{
		return def;
	}

	new line[256], left[48], right[16], value = def;
	while (!feof(fp))
	{
		line[0] = 0;
		fgets(fp, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == '/' || line[0] == ';')
		{
			continue;
		}
		left[0] = 0;
		right[0] = 0;
		parse(line, left, charsmax(left), right, charsmax(right));
		if (equali(left, name))
		{
			value = str_to_num(right);
		}
	}
	fclose(fp);

	return value;
}
