# lld-link (the clang-cl cross build, cmake/WindowsClangClToolchain.cmake) rejects a .def SECTIONS
# block; hl.def's only one sets .data READ WRITE, which is the default, so that build drops it.
if (WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	set(HL_DEF_FILE hl-lld.def)
else()
	set(HL_DEF_FILE hl.def)
endif()
add_library(hl SHARED $<$<PLATFORM_ID:Windows>:${HL_DEF_FILE}>)

set_common_properties(hl)

target_include_directories(hl PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	../common
	../engine
	../game_shared
	../pm_shared
	../public)

target_compile_definitions(hl PRIVATE
	VALVE_DLL)

target_sources(hl PRIVATE
	animating.cpp
	animation.cpp
	bmodels.cpp
	buttons.cpp
	cbase.cpp
	client.cpp
	combat.cpp
	defaultai.cpp
	doors.cpp
	effects.cpp
	explode.cpp
	func_break.cpp
	func_tank.cpp
	game.cpp
	gamerules.cpp
	healthkit.cpp
	h_ai.cpp
	h_battery.cpp
	h_cycler.cpp
	h_export.cpp
	items.cpp
	lights.cpp
	maprules.cpp
	monsters.cpp
	monsterstate.cpp
	multiplay_gamerules.cpp
	nodes.cpp
	observer.cpp
	pathcorner.cpp
	plane.cpp
	plats.cpp
	player.cpp
	schedule.cpp
	scripted.cpp
	singleplay_gamerules.cpp
	skill.cpp
	sound.cpp
	soundent.cpp
	spectator.cpp
	subs.cpp
	talkmonster.cpp
	teamplay_gamerules.cpp
	tempmonster.cpp
	triggers.cpp
	ts_utils.cpp
	TS_util.cpp
	TS_gamerules.cpp
	TS_gamerulesclass.cpp
	ts_buy.cpp
	ts_flag.cpp
	ts_player.cpp
	ts_animation.cpp
	ts_stunt.cpp
	ts_grenades.cpp
	hldmcompat.cpp
	ts_sharedemitter.cpp
	ts_emitter.cpp
	ts_func_break.cpp
	ts_gun.cpp
	ts_mechrocket.cpp
	h9_attach.cpp
	h9_entmover.cpp
	h9_sentrykit.cpp
	h9_car.cpp
	h9_parachute.cpp
	h9_soldier.cpp
	h9_towerman.cpp
	h9_unlag.cpp
	h9_unlag.h
	h9_meleelag.cpp
	h9_meleelag.h
	h9_towerman.h
	h9_usehint.cpp
	h9_parachute.h
	h9_soldier.h
	h9_vehicle.cpp
	h9_vehicle_calc.h
	h9_vehicle_move.h
	h9_vehicle_drive.h
	h9_vehicle_ai.h
	h9_heli_ai.h
	h9_heli_pilot.h
	h9_heli_move.h
	h9_heli_server.h
	h9_ctxanim.cpp
	h9_factions.cpp
	h9_shielding.cpp
	h9_smartlink.cpp
	h9_gore.cpp
	h9_blade.cpp
	h9_blade_srv.h
	h9_heal.cpp
	h9_bottorch.cpp
	h9_instance.cpp
	h9_instance.h
	h9_quickthrow.cpp
	h9_shiptrip.cpp
	h9_subbsp.cpp
	race.cpp
	h9_rally_srv.cpp
	h9_rally_car.cpp
	h9_rally_snd.cpp
	race.h
	race_book.cpp
	race_book.h
	race_rally.h
	ts_deadcorpse.cpp
	TS_combat.cpp
	TS_entities.cpp
	TS_objectives.cpp
	ts_powerup.cpp
	ts_shared.cpp
	ts_bullet.cpp
	ts_worldgun.cpp
	ts_weapon_info.cpp
	ts_weapons.cpp
	rets_api.cpp
	UserMessages.cpp
	util.cpp
	weapons.cpp
	weapons_shared.cpp
	world.cpp
	xen.cpp

	../common/mathlib.cpp

	../game_shared/filesystem_utils.cpp
	../game_shared/voice_gamemgr.cpp

	../pm_shared/pm_debug.cpp
	../pm_shared/pm_math.cpp
	../pm_shared/TS_pm_shared.cpp
	../pm_shared/pm_shared.cpp
	../pm_shared/h9_rally.cpp
	../pm_shared/h9_soldiermove.cpp

	../public/interface.cpp

	activity.h
	activitymap.h
	animation.h
	basemonster.h
	cbase.h
	cdll_dll.h
	client.h
	decals.h
	defaultai.h
	doors.h
	effects.h
	enginecallback.h
	explode.h
	extdll.h
	flyingmonster.h
	func_break.h
	gamerules.h
	hornet.h
	items.h
	monsterevent.h
	monsters.h
	nodes.h
	plane.h
	player.h
	saverestore.h
	schedule.h
	scripted.h
	scriptevent.h
	skill.h
	soundent.h
	spectator.h
	squadmonster.h
	talkmonster.h
	teamplay_gamerules.h
	trains.h
	UserMessages.h
	util.h
	vector.h
	weapons.h

	../common/beamdef.h
	../common/com_model.h
	../common/const.h
	../common/con_nprint.h
	../common/crc.h
	../common/cvardef.h
	../common/director_cmds.h
	../common/dlight.h
	../common/dll_state.h
	../common/entity_state.h
	../common/entity_types.h
	../common/enums.h
	../common/event_api.h
	../common/event_args.h
	../common/event_flags.h
	../common/hltv.h
	../common/in_buttons.h
	../common/mathlib.h
	../common/netadr.h
	../common/particledef.h
	../common/Platform.h
	../common/PlatformHeaders.h
	../common/r_efx.h
	../common/r_studioint.h
	../common/screenfade.h
	../common/Sequence.h
	../common/studio_event.h
	../common/usercmd.h
	../common/weaponinfo.h

	../engine/custom.h
	../engine/customentity.h
	../engine/edict.h
	../engine/eiface.h
	../engine/progdefs.h
	../engine/progs.h
	../engine/shake.h
	../engine/studio.h

	../game_shared/filesystem_utils.h

	../pm_shared/pm_debug.h
	../pm_shared/pm_defs.h
	../pm_shared/pm_info.h
	../pm_shared/pm_materials.h
	../pm_shared/pm_movevars.h
	../pm_shared/TS_pm_shared.h
	../pm_shared/pm_shared.h
	../pm_shared/h9_rally.h
	h9_rally_srv.h
	h9_rally_snd.h

	../public/interface.h)

# The race's bookkeeping alone, with no engine: a scripted race that checks order, laps, places and times.
#   cmake --build <dir> --target race_test --config Release, then run race_test
add_executable(race_test EXCLUDE_FROM_ALL
	tests/race_test.cpp
	race_book.cpp
	race_book.h
	race_rally.h
	race_rally.h
	../pm_shared/h9_rally.h)

# The smart guns' bend rule alone, with no engine (h9_smartlink_calc.h, shared with the client): which lock a miss goes to,
# the aim, the damage share, the curved tracer, the homing turn of a slow round, the client's reach test.
#   cmake --build <dir> --target smartlink_test --config Release, then run smartlink_test
add_executable(smartlink_test EXCLUDE_FROM_ALL
	tests/smartlink_test.cpp
	h9_smartlink_calc.h)

# The share of a hit's damage the legs take, with no engine (h9_leghit_calc.h): a blast's whole on a Strategy map, everything else TS's half.
#   cmake --build <dir> --target leghit_test --config Release, then run leghit_test
add_executable(leghit_test EXCLUDE_FROM_ALL
	tests/leghit_test.cpp
	h9_leghit_calc.h)

# Strategy's ground vehicles alone, with no engine (h9_vehicle_calc.h, shared with the client): the type table, the design's speed,
# armour by facing and the hull, repair, the seats, the frames and the turret's traverse, crushing and ramming, the skins and the tread
# phase, the handling of a tracked and a wheeled hull, the ground and the fall.
#   cmake --build <dir> --target vehicle_test --config Release, then run vehicle_test
add_executable(vehicle_test EXCLUDE_FROM_ALL
	tests/vehicle_test.cpp
	h9_vehicle_calc.h)

# A Strategy vehicle's movement and its driver's prediction alone, with no engine (h9_vehicle_move.h, which the server and the client both
# run): the same commands give the same body on both, the client is never corrected while they agree, a shove and a lost command are
# corrected and eased, the wire, the tags, another's vehicle read back evenly, the turret on its layer's screen.
#   cmake --build <dir> --target vehicle_move_test --config Release, then run vehicle_move_test
add_executable(vehicle_move_test EXCLUDE_FROM_ALL
	tests/vehicle_move_test.cpp
	h9_vehicle_move.h
	h9_vehicle_calc.h)

# The AI's driving alone, with no engine (h9_vehicle_drive.h, which the server runs through the same step as a human's commands): the
# drive net, the way over it, and the pilot driving the tank, the APC and the truck on a made-up map (a mesa, a ramp, a wall, a pool,
# cliffs), stopping at the mark, never falling or wet, backing off and going round, giving up when it cannot.
#   cmake --build <dir> --target vehicle_drive_test --config Release, then run vehicle_drive_test
add_executable(vehicle_drive_test EXCLUDE_FROM_ALL
	tests/vehicle_drive_test.cpp
	h9_vehicle_drive.h
	h9_vehicle_move.h
	h9_vehicle_calc.h)

# A Strategy helicopter's flight and its pilot's prediction alone, with no engine (h9_heli_move.h, which the server and the client both
# run): the hover, the keys, the ground cushion, the limits, what a crash costs, the same step everywhere and at any frame rate, the
# prediction at the origin and at the map's far corner, the wire, anyone else's view. "heli_test measure" prints the report's numbers.
#   cmake --build <dir> --target heli_test --config Release, then run heli_test
add_executable(heli_test EXCLUDE_FROM_ALL
	tests/heli_test.cpp
	h9_heli_move.h
	h9_vehicle_move.h
	h9_vehicle_calc.h)

# The AI pilot of a helicopter alone, with no engine (h9_heli_pilot.h over h9_heli_move.h): base to zone over hills and past towers, round
# what is too high, a landing place, home to the pad, the circle and its attack runs, two that meet, a hundred random towns.
#   cmake --build <dir> --target heli_pilot_test --config Release, then run heli_pilot_test
add_executable(heli_pilot_test EXCLUDE_FROM_ALL
	tests/heli_pilot_test.cpp
	h9_heli_pilot.h
	h9_heli_move.h
	h9_vehicle_drive.h
	h9_vehicle_move.h
	h9_vehicle_calc.h)

# Rally mode handling maths alone, with no engine (pm_shared/h9_rally.h): top speeds by surface, slides, the
# handbrake, stopping, symmetry, the texture-name rules.
#   cmake --build <dir> --target rally_test --config Release, then run rally_test
add_executable(rally_test EXCLUDE_FROM_ALL
	tests/rally_test.cpp
	h9_rally_snd.h
	race_rally.h
	../pm_shared/h9_rally.h)
