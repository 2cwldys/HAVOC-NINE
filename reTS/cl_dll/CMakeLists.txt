# Begin special case stuff for dynamic libraries included with the game
# vgui and SDL2 are dynamic libraries that are load-time linked by the client
# For Windows this requires us to link with the import libraries
# For Linux this requires the .so files to be located next to the client
# so that the path embedded in the resulting client.so is a filename without any path component to it,
# so that when the library is loaded its path is resolved relative to the executable (hl_linux)
# The actual .so files are next to hl_linux so that's where the paths must point to.
# This is how it was done in the original Linux makefiles as well
# DO NOT DO THIS FOR ANY OTHER LIBRARIES YOU USE! If you must ship a dynamic library you should use the same approach used for OpenAL.

# VGUI linkage — 32-bit (i386/win32) load-time links Valve's / the classic shared vgui
# (the real GoldSrc engine hosts vgui and has no client-hosted path). The 64-bit xash
# targets static-link openvgui instead — see the VGUI_STATIC block further below.
# SDL2 is gone entirely: input is now fed by the engine's push callbacks (IN_ClientLookEvent
# / IN_ClientMoveEvent in inputw32.cpp), so the client links no libSDL2 on any target.
set(HALFLIFE_VGUI_STATIC OFF)
if(NOT HALFLIFE_EMSCRIPTEN AND CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(HALFLIFE_VGUI_STATIC ON)
endif()

if(NOT HALFLIFE_EMSCRIPTEN AND NOT HALFLIFE_VGUI_STATIC)
	# 32-bit: dynamic Valve/classic vgui, load-time linked (unchanged).
	add_library(vgui SHARED IMPORTED)
	target_include_directories(vgui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../utils/vgui/include)

	if (WIN32)
		set_target_properties(vgui PROPERTIES IMPORTED_IMPLIB "${CMAKE_CURRENT_SOURCE_DIR}/../utils/vgui/lib/win32_vc16/vgui.lib")
	else()
		set(MOD_VGUI_SRC ../linux/release/vgui${CMAKE_SHARED_LIBRARY_SUFFIX})
		# Copy the game-provided vgui next to the client so the embedded DT_NEEDED path
		# resolves relative to the engine at runtime.
		configure_file(${MOD_VGUI_SRC} ${CMAKE_CURRENT_BINARY_DIR}/vgui${CMAKE_SHARED_LIBRARY_SUFFIX} COPYONLY)
		set_target_properties(vgui PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/vgui${CMAKE_SHARED_LIBRARY_SUFFIX}")
	endif()
endif()

# SDL2 — GoldSrc Linux reads mouse-look via SDL_GetRelativeMouseState (matches valve's client.so;
# see inputw32.cpp TS_INPUT_SDL). ONLY i386 Linux: GoldSrc is 32-bit; Windows uses Win32 GetCursorPos
# (and we deliberately ship NO SDL2.lib, so any SDL leak into the Windows link FAILS — a build-time
# proof Windows is SDL-free), while amd64/aarch64 (Xash) and wasm use the engine push. Load-time
# linked like vgui — the real libSDL2 is supplied by the engine at runtime; DT_NEEDED points at the
# vendored stub's SONAME (libSDL2-2.0.so.0).
if(UNIX AND NOT HALFLIFE_EMSCRIPTEN AND CMAKE_SIZEOF_VOID_P EQUAL 4)
	add_library(SDL2 SHARED IMPORTED)
	target_include_directories(SDL2 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../external)
	set(MOD_SDL2_SRC ../linux/libSDL2-2.0${CMAKE_SHARED_LIBRARY_SUFFIX}.0)
	configure_file(${MOD_SDL2_SRC} ${CMAKE_CURRENT_BINARY_DIR}/libSDL2-2.0${CMAKE_SHARED_LIBRARY_SUFFIX}.0 COPYONLY)
	set_target_properties(SDL2 PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/libSDL2-2.0${CMAKE_SHARED_LIBRARY_SUFFIX}.0")
endif()

if(HALFLIFE_VGUI_STATIC)
	# 64-bit xash targets: static-link VGUI so the client carries no vgui DT_NEEDED.
	# openvgui builds as libvgui.a, and the vgui_support shim (compiled with
	# INTERNAL_VGUI_SUPPORT) is linked in so the CLIENT itself exports InitVGUISupportAPI
	# — the engine then hosts VGUI *inside* the client (Xash3D FWGS client-hosted path)
	# rather than loading a separate vgui.so/vgui.dll.
	set(VGUI_STATIC ON CACHE BOOL "" FORCE)
	add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/openvgui ${CMAKE_BINARY_DIR}/openvgui EXCLUDE_FROM_ALL)
	# openvgui's static archive gets linked into a shared object -> needs PIC.
	set_target_properties(vgui PROPERTIES POSITION_INDEPENDENT_CODE ON)

	# The shim is compiled in ISOLATION: its own include dirs (vendored xash engine
	# headers + VGUI headers) so it never resolves the HL SDK's same-named headers.
	add_library(vgui_support STATIC
		${CMAKE_SOURCE_DIR}/third_party/vgui_support/vgui_int.cpp
		${CMAKE_SOURCE_DIR}/third_party/vgui_support/vgui_surf.cpp
		${CMAKE_SOURCE_DIR}/third_party/vgui_support/vgui_input.cpp
		${CMAKE_SOURCE_DIR}/third_party/vgui_support/vgui_clip.cpp)
	target_compile_definitions(vgui_support PRIVATE INTERNAL_VGUI_SUPPORT $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:stricmp=strcasecmp _vsnprintf=vsnprintf>)
	target_include_directories(vgui_support PRIVATE
		${CMAKE_SOURCE_DIR}/third_party/vgui_support
		${CMAKE_SOURCE_DIR}/third_party/xash_headers
		${CMAKE_SOURCE_DIR}/third_party/openvgui/include
		${CMAKE_SOURCE_DIR}/utils/vgui/include)
	set_target_properties(vgui_support PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET default)
	target_link_libraries(vgui_support PUBLIC vgui)
endif()

# End special case stuff for dynamic libraries included with the game

add_library(client SHARED)

if(NOT HALFLIFE_EMSCRIPTEN)
	set_target_properties(client PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()

set_common_properties(client)

target_include_directories(client PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	hl
	particleman
	../dlls
	../common
	../game_shared
	../public
	../pm_shared
	../engine
	../utils/vgui/include)

target_compile_definitions(client PRIVATE
	CLIENT_DLL
	HL_DLL)

if(HALFLIFE_EMSCRIPTEN)
	target_include_directories(client PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/../utils/vgui/include)

	# H9 web client: VGUI is FWGS's freevgui (with H9's scheme), compiled into the client with its
	# Xash3D support layer. INTERNAL_VGUI_SUPPORT names the entry point InitVGUISupportAPI, so the
	# engine hosts VGUI from the client library (gameinfo.txt: internal_vgui_support 1). Text is drawn
	# by the browser font backend (platform/emscripten/font.cpp; posix's draws none), and
	# FREEVGUI_NO_GLOBAL_NEW leaves operator new to the engine. An object library, so the entry points,
	# which nothing in the client calls, are linked in all the same.
	set(HALFLIFE_XASH3D_DIR "${CMAKE_SOURCE_DIR}/../xash3d-fwgs" CACHE PATH
		"Xash3D FWGS source: freevgui and the engine's vgui_api.h, for the Emscripten client")
	set(H9_FREEVGUI "${HALFLIFE_XASH3D_DIR}/3rdparty/freevgui")
	if(NOT EXISTS "${H9_FREEVGUI}/platform/emscripten/font.cpp" OR NOT EXISTS "${HALFLIFE_XASH3D_DIR}/engine/vgui_api.h")
		message(FATAL_ERROR "No freevgui with the browser font backend under ${HALFLIFE_XASH3D_DIR}: set HALFLIFE_XASH3D_DIR")
	endif()
	file(GLOB H9_FREEVGUI_SOURCES
		${H9_FREEVGUI}/*.cpp
		${H9_FREEVGUI}/controls/*.cpp
		${H9_FREEVGUI}/platform/common/*.cpp
		${H9_FREEVGUI}/platform/posix/app.cpp
		${H9_FREEVGUI}/platform/emscripten/font.cpp
		${H9_FREEVGUI}/platform/xash3d-fwgs/*.cpp)
	add_library(freevgui OBJECT ${H9_FREEVGUI_SOURCES})
	target_compile_features(freevgui PRIVATE cxx_std_11)
	target_compile_definitions(freevgui PRIVATE INTERNAL_VGUI_SUPPORT FREEVGUI_NO_GLOBAL_NEW)
	target_include_directories(freevgui PRIVATE ${H9_FREEVGUI} ${HALFLIFE_XASH3D_DIR}/engine)
	target_link_libraries(client PRIVATE freevgui)
else()
	target_link_libraries(client PRIVATE
		$<$<PLATFORM_ID:Windows>:delayimp>
		$<$<PLATFORM_ID:Windows>:wsock32>
		# H9 text to speech (h9_tts_win.cpp): COM for SAPI, waveOut for the sound. SAPI itself is loaded by COM at run
		# time, so client.dll links no sapi.lib and has no load-time dependency on sapi.dll.
		$<$<PLATFORM_ID:Windows>:ole32>
		$<$<PLATFORM_ID:Windows>:winmm>)

	if(NOT HALFLIFE_VGUI_STATIC)
		# 32-bit: dynamic vgui, load-time linked (the .so lives next to the client).
		target_link_libraries(client PRIVATE vgui)
		if (UNIX)
			# Tell the linker to search for vgui.so in here
			target_link_directories(client PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
			# i386 Linux (GoldSrc): load-time link SDL2 for mouse-look. Windows uses Win32
			# GetCursorPos and ships no SDL2.lib, so it never links SDL.
			target_link_libraries(client PRIVATE SDL2)
		endif()
	else()
		# 64-bit: static openvgui + the vgui_support shim -> the client exports
		# InitVGUISupportAPI and carries no vgui DT_NEEDED. Nothing in the client
		# references InitVGUISupportAPI, so force the linker to keep it (otherwise it's
		# GC'd out of the static archive and the engine can't find the entry point).
		target_link_libraries(client PRIVATE vgui_support vgui)
		target_link_options(client PRIVATE
			$<$<PLATFORM_ID:Linux>:-Wl,-u,InitVGUISupportAPI>
			$<$<PLATFORM_ID:Windows>:/INCLUDE:InitVGUISupportAPI>)
	endif()
endif()

target_link_options(client PRIVATE
	$<$<PLATFORM_ID:Darwin>:-framework Carbon>)

target_sources(client PRIVATE
	ammo.cpp
	ammohistory.cpp
	ammo_secondary.cpp
	battery.cpp
	cdll_int.cpp
	com_weapons.cpp
	death.cpp
	demo.cpp
	entity.cpp
	events.cpp
	ev_common.cpp
	ev_hldm.cpp
	flashlight.cpp
	GameStudioModelRenderer.cpp
	geiger.cpp
	h9_weather.cpp
	h9_vehdust.cpp
	h9_helifx.cpp
	h9_vehflash.cpp
	h9_hitmark.cpp
	h9_farfire.cpp
	h9_stmix.cpp
	h9_aimview.cpp
	h9_fieldgear.cpp
	h9_stimpact.cpp
	h9_callouts.cpp
	h9_screencopy.cpp
	h9_arphud.cpp
	h9_arpctx.cpp
	h9_sttab.cpp
	h9_cmdui.cpp
	h9_cmdui_engine.cpp
	h9_sthud.cpp
	h9_matchui.cpp
	h9_respawn.cpp
	h9_teamsel.cpp
	h9_teampaint.cpp
	h9_fullmap.cpp
	h9_freemouse.cpp
	h9_vehdes.cpp
	h9_stnote.cpp
	h9_arpinv.cpp
	h9_arpshop.cpp
	h9_faction.cpp
	h9_minimize.cpp
	h9_usehint.cpp
	h9_known.cpp
	h9_arpradar.cpp
	h9_radiomsg.cpp
	h9_windows.cpp
	h9_martial.cpp
	h9_blade_hud.cpp
	h9_healfx.cpp
	h9_healfx.h
	h9_blade_hud.h
	h9_blade_marker.h
	h9_stamina_bar.h
	h9_buywindow.cpp
	h9_racefx.cpp
	h9_rallyfx.cpp
	h9_rallycar.cpp
	h9_keymap.cpp
	h9_rallysnd.cpp
	h9_racehud.cpp
	h9_strategy_hud.cpp
	h9_commander_view.cpp
	h9_stfx.cpp
	h9_stplates.cpp
	h9_sidemark.cpp
	h9_vehcrew.cpp
	h9_parachute_view.cpp
	h9_soldier_view.cpp
	h9_vehicle_view.cpp
	h9_vehicle_pred.cpp
	h9_teamchat.cpp
	h9_heli_pred.cpp
	h9_rallyhud.cpp
	h9_carmenu.cpp
	h9_chatbubble.cpp
	h9_watersounds.cpp
	ms/ms_charsel.cpp
	ms/ms_charsel_figure.cpp
	ms/abilityhud.cpp
	ms/implanthud.cpp
	ms/scancard.cpp
	ms/smartlock.cpp
	ms/bossbar.cpp
	ms/shieldbar.cpp
	ms/eventlog.cpp
	ms/objpanel.cpp
	ms/weaponslots.cpp
	h9_sheen.cpp
	h9_implantfx.cpp
	h9_medpack_fx.cpp
	h9_rage.cpp
	h9_uinfo.cpp
	h9_body.cpp
	h9_gore.cpp
	h9_ragdoll.cpp
	h9_viewlog.cpp
	h9_npcgait.cpp
	h9_gestures.cpp
	h9_quickthrow.cpp
	h9_ctxanim.cpp
	h9_flashlightpose.cpp
	h9_implantpose.cpp
	h9_shielding.cpp
	h9_travel.cpp
	h9_handsgen.cpp
	h9_handsbake.cpp
	h9_hands.cpp
	h9_ownweapons.cpp
	h9_smartlink_client.cpp
	h9_tts.cpp
	h9_tts_kokoro.cpp
	h9_tts_kokoro_link.cpp
	h9_tts_web.cpp
	h9_tts_win.cpp
	h9_vgui.cpp
	health.cpp
	hud.cpp
	hud_msg.cpp
	hud_redraw.cpp
	hud_spectator.cpp
	hud_update.cpp
	input.cpp
	inputw32.cpp
	interpolation.cpp
	in_camera.cpp
	menu.cpp
	message.cpp
	roundtime.cpp
	ts_hud.cpp
	ts_bullets.cpp
	ts_buymenu.cpp
	ts_message.cpp
	ts_powerup_hud.cpp
	ts_reticle.cpp
	ts_scope.cpp
	ts_debris.cpp
	ts_emitter.cpp
	ts_particles.cpp
	ts_motionblur.cpp
	ts_objectives.cpp
	ts_attachments.cpp
	h9_spotlight.cpp
	ts_status.cpp
	ts_ammo.cpp
	ts_weaponbar.cpp
	ts_weapon_predict.cpp
	ts_gun_stubs.cpp
	ts_spectate.cpp
	ts_commands.cpp
	ev_ts.cpp
	saytext.cpp
	statusbar.cpp
	status_icons.cpp
	StudioModelRenderer.cpp
	studio_util.cpp
	text_message.cpp
	train.cpp
	tri.cpp
	util.cpp
	vgui_ClassMenu.cpp
	vgui_CustomObjects.cpp
	vgui_H9Panel.cpp
	vgui_H9RallyMenu.cpp
	vgui_int.cpp
	vgui_MOTDWindow.cpp
	vgui_SchemeManager.cpp
	vgui_ScorePanel.cpp
	vgui_SpectatorPanel.cpp
	vgui_TeamFortressViewport.cpp
	vgui_teammenu.cpp
	view.cpp
	voice_status.cpp

	hl/hl_baseentity.cpp
	hl/hl_events.cpp
	hl/hl_objects.cpp
	hl/hl_weapons.cpp

	particleman/CBaseParticle.cpp
	particleman/CMiniMem.cpp
	particleman/CFrustum.cpp
	particleman/IParticleMan_Active.cpp

	../common/mathlib.cpp
	../common/parsemsg.cpp

	../dlls/weapons_shared.cpp
	../dlls/ts_shared.cpp
	../dlls/ts_weapon_info.cpp
	../dlls/ts_gun.cpp

	../game_shared/filesystem_utils.cpp
	../game_shared/vgui_checkbutton2.cpp
	../game_shared/vgui_grid.cpp
	../game_shared/vgui_helpers.cpp
	../game_shared/vgui_listbox.cpp
	../game_shared/vgui_loadtga.cpp
	../game_shared/vgui_scrollbar2.cpp
	../game_shared/vgui_slider2.cpp
	../game_shared/voice_banmgr.cpp

	../pm_shared/pm_debug.cpp
	../pm_shared/pm_math.cpp
	../pm_shared/TS_pm_shared.cpp
	../pm_shared/pm_shared.cpp
	../pm_shared/h9_rally.cpp
	../pm_shared/h9_soldiermove.cpp

	../public/interface.cpp

	ammo.h
	ammohistory.h
	camera.h
	cl_dll.h
	cl_util.h
	com_weapons.h
	demo.h
	eventscripts.h
	GameStudioModelRenderer.h
	h9_arphud.h
	h9_arphud_layout.h
	h9_arphud_v2.h
	h9_facwin_v2.h
	ms/objpanel_v2.h
	h9_arpctx.h
	h9_arpctx_model.h
	h9_arpctx_ui.h
	h9_arpctx_v2.h
	h9_arpctx_arp.h
	h9_minimize_v2.h
	h9_usehint.h
	h9_usehint_calc.h
	h9_usehint_v2.h
	h9_arpradar.h
	h9_arpradar_calc.h
	h9_arpradar_v2.h
	h9_radiomsg.h
	h9_radiomsg_v2.h
	h9_charsel_v2.h
	h9_sttab.h
	h9_cmdui.h
	h9_cmdui_engine.h
	h9_cmdui_icons.h
	h9_cmdui_kit.h
	h9_sttab_v2.h
	h9_radar_v2.h
	h9_sthud.h
	h9_respawn.h
	h9_respawn_v2.h
	h9_vote_v2.h
	h9_stsum_v2.h
	h9_force_v2.h
	h9_vehhud_v2.h
	h9_cmdhud_v2.h
	h9_marker_v2.h
	h9_teamsel.h
	h9_teampaint.h
	h9_teampaint_marks.h
	h9_teampaint_view.h
	h9_teamsel_v2.h
	h9_teamsel_pics.h
	h9_fullmap.h
	h9_freemouse.h
	h9_fullmap_v2.h
	h9_vehdes.h
	h9_vehdes_v2.h
	h9_vehdes_pics.h
	h9_mdlpic.h
	h9_panel_v2.h
	h9_sthud_v2.h
	h9_stgoal_v2.h
	h9_sttab_model.h
	h9_sttab_ui.h
	h9_stnote.h
	h9_stnote_calc.h
	h9_stnote_draw.h
	h9_stnote_v2.h
	h9_ctxanim.h
	h9_flashlightpose.h
	h9_flashlightpose_calc.h
	h9_shielding.h
	h9_shielding_calc.h
	h9_smartlink_client.h
	../dlls/h9_smartlink_calc.h
	h9_ctxanim_pose.h
	h9_ctxanim_table.h
	h9_arpinv.h
	h9_faction.h
	h9_faction_model.h
	h9_faction_ui.h
	h9_bank_ui.h
	h9_rank_ui.h
	h9_windows.h
	h9_windows_calc.h
	h9_arpinv_draw.h
	h9_arpinv_model.h
	h9_arpinv_ui.h
	h9_arpinv_v2.h
	h9_arpkit_v2.h
	h9_arpclinic_v2.h
	h9_arpshop.h
	h9_arpshop_model.h
	h9_arpshop_v2.h
	h9_buywindow.h
	h9_racefx.h
	h9_rallycar.h
	h9_keymap.h
	h9_keymap_calc.h
	h9_weather.h
	h9_vehdust.h
	h9_vehdust_calc.h
	h9_helifx.h
	h9_helifx_calc.h
	h9_vehflash.h
	h9_vehflash_calc.h
	h9_hitmark.h
	h9_hitmark_calc.h
	h9_farfire.h
	h9_stmix.h
	h9_stmix_calc.h
	h9_aimview.h
	h9_soldier_view.h
	h9_bonenames.h
	h9_fieldgear.h
	h9_gunmotion.h
	h9_stimpact.h
	h9_callouts.h
	h9_stimpact_calc.h
	../common/h9_stmaterial.h
	../common/h9_aim.h
	h9_farfire_calc.h
	h9_screencopy.h
	h9_weather_body.inl
	h9_weather_body_calc.h
	h9_weather_calc.h
	h9_weather_glass.inl
	h9_weather_glass_calc.h
	h9_weather_ground.inl
	h9_weather_blast.inl
	h9_weather_ground_calc.h
	h9_weather_sand.inl
	h9_weather_sand_calc.h
	h9_weather_screen.inl
	h9_weather_screen_calc.h
	h9_weather_sky.h
	h9_rallysnd.h
	h9_rallysnd_calc.h
	h9_rallycam_calc.h
	h9_rallysteer_calc.h
	h9_racefx_calc.h
	h9_rallyfx.h
	h9_rallyfx_calc.h
	h9_racehud.h
	h9_racehud_draw.h
	h9_strategy_hud.h
	h9_strategy_calc.h
	h9_strategy_draw.h
	h9_commander_view.h
	h9_vehcrew.h
	h9_vehcrew_calc.h
	h9_vehicle_view.h
	../dlls/h9_vehicle_calc.h
	../dlls/h9_vehicle_move.h
	h9_vehicle_pred.h
	h9_commander_calc.h
	h9_heli_pred.h
	h9_commander_draw.h
	h9_teamchat.h
	h9_teamchat_v2.h
	h9_rallyhud.h
	h9_carmenu.h
	h9_carmenu_calc.h
	h9_rallyhud_draw.h
	h9_chatbubble.h
	h9_typingtint.h
	h9_contheme.h
	h9_watersounds.h
	h9_body.h
	h9_handsbracer.h
	h9_handsgen.h
	h9_handsbake.h
	h9_hands.h
	h9_tts.h
	h9_tts_catalogue.h
	h9_tts_chains.h
	h9_tts_fx.h
	h9_tts_framewatch.h
	h9_tts_kokoro.h
	h9_tts_kokoro_link.h
	h9_tts_mix.h
	h9_tts_pack.h
	h9_tts_platform.h
	h9_tts_proto.h
	h9_tts_sha256.h
	h9_vgui.h
	h9_vgui_mouse.h
	h9_spotlight.h
	ms/ms_charsel.h
	ms/ms_charsel_calc.h
	ms/abilityhud.h
	ms/abilityhud_calc.h
	ms/implanthud.h
	ms/implanthud_calc.h
	ms/scancard.h
	ms/scancard_calc.h
	ms/smartlock.h
	ms/smartlock_calc.h
	ms/bossbar.h
	ms/bossbar_calc.h
	ms/shieldbar.h
	ms/shieldbar_calc.h
	ms/eventlog.h
	ms/eventlog_calc.h
	ms/weaponslots.h
	ms/weaponslots_calc.h
	h9_sheen.h
	h9_sheen_calc.h
	h9_implantfx.h
	h9_implantfx_calc.h
	h9_medpack_fx.h
	h9_stplates.h
	h9_sidemark.h
	h9_sidemark_calc.h
	h9_stplates_v2.h
	h9_medpack_calc.h
	h9_rage.h
	h9_rage_calc.h
	h9_implantpose.h
	h9_implantpose_calc.h
	h9_implantpose_table.h
	health.h
	hud.h
	hud_spectator.h
	interpolation.h
	in_defs.h
	kbutton.h
	particleman/CBaseParticle.h
	particleman/CFrustum.h
	particleman/IParticleMan_Active.h
	particleman/particleman.h
	particleman/particleman_internal.h
	particleman/CMiniMem.h
	StudioModelRenderer.h
	tri.h
	vgui_H9Panel.h
	vgui_H9RallyMenu.h
	vgui_int.h
	vgui_SchemeManager.h
	vgui_ScorePanel.h
	vgui_SpectatorPanel.h
	view.h

	../common/beamdef.h
	../common/cl_entity.h
	../common/common_types.h
	../common/com_model.h
	../common/const.h
	../common/con_nprint.h
	../common/crc.h
	../common/cvardef.h
	../common/demo_api.h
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
	../common/ivoicetweak.h
	../common/mathlib.h
	../common/netadr.h
	../common/net_api.h
	../common/parsemsg.h
	../common/particledef.h
	../common/Platform.h
	../common/PlatformHeaders.h
	../common/pmtrace.h
	../common/qfont.h
	../common/ref_params.h
	../common/r_efx.h
	../common/r_studioint.h
	../common/screenfade.h
	../common/Sequence.h
	../common/studio_event.h
	../common/triangleapi.h
	../common/usercmd.h
	../common/weaponinfo.h

	../dlls/cdll_dll.h

	../engine/APIProxy.h
	../engine/cdll_int.h
	../engine/custom.h
	../engine/customentity.h
	../engine/edict.h
	../engine/eiface.h
	../engine/progdefs.h
	../engine/progs.h
	../engine/shake.h
	../engine/studio.h

	../game_shared/filesystem_utils.h
	../game_shared/vgui_scrollbar2.h
	../game_shared/vgui_slider2.h
	../game_shared/voice_banmgr.h
	../game_shared/voice_status.h

	../pm_shared/pm_debug.h
	../pm_shared/pm_defs.h
	../pm_shared/pm_info.h
	../pm_shared/pm_materials.h
	../pm_shared/pm_movevars.h
	../pm_shared/TS_pm_shared.h
	../pm_shared/pm_shared.h
	../pm_shared/h9_rally.h

	../public/interface.h)

# The aim's way back after a kick alone (ts_recoil_calc.h, s_weapon_info flKickReturn).
#   cmake --build <dir> --target recoil_test --config Release, then run recoil_test
add_executable(recoil_test EXCLUDE_FROM_ALL
	tests/recoil_test.cpp
	ts_recoil_calc.h)
target_include_directories(recoil_test PRIVATE .)

# The race HUD's arithmetic and layout alone, with no engine; given a folder it also draws the HUD into PNG pictures there.
#   cmake --build <dir> --target racehud_test --config Release, then run racehud_test [<folder> [<a .map>]]
add_executable(racehud_test EXCLUDE_FROM_ALL
	tests/racehud_test.cpp
	h9_racehud_draw.h
	h9_rallyhud_draw.h
	../dlls/race.h)
target_include_directories(racehud_test PRIVATE ../dlls)

# Strategy's screen alone (h9_strategy_calc.h, h9_strategy_draw.h): the H9StRadar feed, the radar's transform, turning and rim, the spotting
# fade, the world markers' size and fade, the team chat's routes and rows, the gates; given a folder and sprites/h9_st_markers.spr it also draws
# previews of the radar, the markers, the kill feed and the chat window there.
#   cmake --build <dir> --target strategy_test --config Release, then run strategy_test [<folder> <h9_st_markers.spr>]
add_executable(strategy_test EXCLUDE_FROM_ALL
	tests/strategy_test.cpp
	h9_strategy_calc.h
	h9_strategy_draw.h
	h9_arphud_layout.h
	h9_racehud_draw.h)
target_include_directories(strategy_test PRIVATE . ../dlls)

# The commander's top-down view alone (h9_commander_calc.h, h9_commander_draw.h): the H9StCmd feed, the camera held over the map, its pan and
# zoom, the pick under the cursor and the projection back, the footprints, the mark slots, the clicks and the HUD's layout; given a folder and
# sprites/h9_st_markers.spr it also draws previews there, over bg-<name>.ppm pictures of Rustwater from the same cameras (--cameras lists them).
#   cmake --build <dir> --target commander_test --config Release, then run commander_test [<folder> <h9_st_markers.spr>]
add_executable(commander_test EXCLUDE_FROM_ALL
	tests/commander_test.cpp
	h9_commander_calc.h
	h9_commander_draw.h
	h9_strategy_calc.h
	h9_strategy_draw.h
	h9_arphud_layout.h
	h9_racehud_draw.h)
target_include_directories(commander_test PRIVATE . ../dlls)

# The Orbital Lance and the map's pings alone (h9_stfx_calc.h, h9_stfx_draw.h): H9StLance and H9StPing and their refusals, a strike's warning,
# a beam's shapes over its life, who stands in a ring, the cooldown, the pings, the map's mark menu, a click on the map back to the world
# (h9_strategy_calc.h MapDisc, MapPoint), and the radar's drawing of it all.
#   cmake --build <dir> --target stfx_test --config Release, then run stfx_test
add_executable(stfx_test EXCLUDE_FROM_ALL
	tests/stfx_test.cpp
	h9_stfx_calc.h
	h9_stfx_draw.h
	h9_strategy_calc.h
	h9_strategy_draw.h)
target_include_directories(stfx_test PRIVATE . ../dlls)

# The Strategy UI v2's design sheet drawn by the game's own UI code over a CPU stand-in for TriAPI (h9_cmdui*.h, tests\cmdui_raster.h):
#   cmake --build <dir> --target render_cmdui --config Release, then render_cmdui <fonts folder> <out.ppm> [plain]
add_executable(render_cmdui EXCLUDE_FROM_ALL tests/render_cmdui.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_cmdui.h h9_cmdui_kit.h h9_cmdui_icons.h)
target_include_directories(render_cmdui PRIVATE .)
set_target_properties(render_cmdui PROPERTIES CXX_STANDARD 17)
# The Strategy window in the UI v2 look (h9_sttab_v2.h), drawn by its own painter: render_sttab_v2 <fonts folder> <out folder> [backdrop.ppm] [map.ppm]
add_executable(render_sttab_v2 EXCLUDE_FROM_ALL tests/render_sttab_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_sttab_v2.h h9_sttab_ui.h h9_sttab_model.h)
target_include_directories(render_sttab_v2 PRIVATE . ../dlls)
set_target_properties(render_sttab_v2 PROPERTIES CXX_STANDARD 17)
# The Strategy radar in its UI v2 octagon (h9_radar_v2.h): render_radar_v2 <fonts folder> <out.ppm> [backdrop.ppm] [map.ppm]
add_executable(render_radar_v2 EXCLUDE_FROM_ALL tests/render_radar_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_radar_v2.h h9_strategy_draw.h h9_strategy_calc.h)
target_include_directories(render_radar_v2 PRIVATE . ../dlls)
set_target_properties(render_radar_v2 PROPERTIES CXX_STANDARD 17)
# The katana's direction markers (h9_blade_marker.h): render_blademarker <fonts folder> <out.ppm>
add_executable(render_blademarker EXCLUDE_FROM_ALL tests/render_blademarker.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_blade_marker.h ../common/h9_blade.h)
target_include_directories(render_blademarker PRIVATE . ../common ../dlls)
set_target_properties(render_blademarker PROPERTIES CXX_STANDARD 17)
# The stamina tube (h9_stamina_bar.h) and its liquid's rules: render_stamina <fonts folder> <out.ppm>
add_executable(render_stamina EXCLUDE_FROM_ALL tests/render_stamina.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_stamina_bar.h)
target_include_directories(render_stamina PRIVATE . ../dlls)
set_target_properties(render_stamina PROPERTIES CXX_STANDARD 17)
# Strategy's name plates and the commander's star (h9_stplates_v2.h): render_stplates <fonts folder> <out folder> [backdrop.ppm] [W H]
add_executable(render_stplates EXCLUDE_FROM_ALL tests/render_stplates.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_stplates_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_stplates PRIVATE . ../dlls)
set_target_properties(render_stplates PROPERTIES CXX_STANDARD 17)
# Vehicles and buildings in any team's colour (h9_teampaint.h), on the models on disk: render_teampaint <models/h9/strategy folder> <gfx/vgui/h9_sides folder> <out folder>
add_executable(render_teampaint EXCLUDE_FROM_ALL tests/render_teampaint.cpp h9_teampaint.h h9_teampaint_marks.h h9_mdlpic.h h9_teamsel_pics.h)
target_include_directories(render_teampaint PRIVATE . ../dlls)
set_target_properties(render_teampaint PROPERTIES CXX_STANDARD 17)
# Strategy's in-fight clusters and weapon bar (h9_sthud_v2.h): render_sthud_v2 <fonts folder> <out folder> [backdrop.ppm] [W H]
add_executable(render_sthud_v2 EXCLUDE_FROM_ALL tests/render_sthud_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_sthud_v2.h h9_stnote_calc.h h9_strategy_calc.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_sthud_v2 PRIVATE . ../dlls)
set_target_properties(render_sthud_v2 PROPERTIES CXX_STANDARD 17)
# The player's next goal and the hints (h9_stgoal_v2.h), their rules and pictures: render_stgoal_v2 [<fonts folder> <out folder> [backdrop.ppm|-] [W H]]
add_executable(render_stgoal_v2 EXCLUDE_FROM_ALL tests/render_stgoal_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_stgoal_v2.h h9_marker_v2.h h9_sthud_v2.h h9_stnote_calc.h h9_strategy_calc.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_stgoal_v2 PRIVATE . ../dlls)
set_target_properties(render_stgoal_v2 PROPERTIES CXX_STANDARD 17)
# The race and rally HUD in the UI v2 look (h9_racehud_v2.h), every scene, and that no piece meets another: render_race_v2 <fonts folder> [<out folder> [backdrop.ppm|-]]
add_executable(render_race_v2 EXCLUDE_FROM_ALL tests/render_race_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_racehud_v2.h h9_racehud_draw.h h9_rallyhud_draw.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_race_v2 PRIVATE . ../dlls)
set_target_properties(render_race_v2 PROPERTIES CXX_STANDARD 17)

# The match modes' bar, wave strip and marks (h9_matchhud_v2.h), and the rule of who gets them: render_match_v2 [<fonts folder> <out folder> [backdrop.ppm|-] [W H]]
add_executable(render_match_v2 EXCLUDE_FROM_ALL tests/render_match_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_matchhud_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_match_v2 PRIVATE . ../dlls)
set_target_properties(render_match_v2 PROPERTIES CXX_STANDARD 17)
# The crew's HUD in a vehicle (h9_vehhud_v2.h): render_vehhud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_vehhud_v2 EXCLUDE_FROM_ALL tests/render_vehhud_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_vehhud_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_vehhud_v2 PRIVATE . ../dlls)
set_target_properties(render_vehhud_v2 PROPERTIES CXX_STANDARD 17)
# The commander's top-down HUD (h9_cmdhud_v2.h) and its layout: render_cmdhud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_cmdhud_v2 EXCLUDE_FROM_ALL tests/render_cmdhud_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_cmdhud_v2.h h9_force_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_cmdhud_v2 PRIVATE . ../dlls)
set_target_properties(render_cmdhud_v2 PROPERTIES CXX_STANDARD 17)
# The respawn screen (h9_respawn_v2.h), its layout and its messages: render_respawn_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_respawn_v2 EXCLUDE_FROM_ALL tests/render_respawn_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_respawn_v2.h h9_sthud_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_respawn_v2 PRIVATE . ../dlls)
set_target_properties(render_respawn_v2 PROPERTIES CXX_STANDARD 17)
# The vehicle designer (h9_vehdes_v2.h), its arithmetic, its messages and its pictures: render_vehdes_v2 <fonts folder> <out folder> <game folder with models> [W H]
add_executable(render_vehdes_v2 EXCLUDE_FROM_ALL tests/render_vehdes_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_vehdes_v2.h h9_vehdes_pics.h h9_mdlpic.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_vehdes_v2 PRIVATE . ../dlls)
set_target_properties(render_vehdes_v2 PROPERTIES CXX_STANDARD 17)
# The full-screen map (h9_fullmap_v2.h), its arithmetic and the zones' names: render_fullmap_v2 <fonts folder> <out folder> [overview.ppm] [W H]
add_executable(render_fullmap_v2 EXCLUDE_FROM_ALL tests/render_fullmap_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_fullmap_v2.h h9_strategy_calc.h h9_stfx_calc.h h9_marker_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_fullmap_v2 PRIVATE . ../dlls)
set_target_properties(render_fullmap_v2 PROPERTIES CXX_STANDARD 17)
# The team select window (h9_teamsel_v2.h), its pictures and its rules: render_teamsel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H] [game folder]
add_executable(render_teamsel_v2 EXCLUDE_FROM_ALL tests/render_teamsel_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_teamsel_v2.h h9_teamsel_pics.h h9_mdlpic.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_teamsel_v2 PRIVATE . ../dlls)
set_target_properties(render_teamsel_v2 PROPERTIES CXX_STANDARD 17)
# A server's menus, notices and panels in the UI v2 look (h9_panel_v2.h): render_panel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_panel_v2 EXCLUDE_FROM_ALL tests/render_panel_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_panel_v2.h h9_vgui.h h9_notice_lines.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_panel_v2 PRIVATE . ../dlls)
set_target_properties(render_panel_v2 PROPERTIES CXX_STANDARD 17)
# The ARP HUD's panels in the UI v2 look (h9_arphud_v2.h): render_arphud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H] [scale]
add_executable(render_arphud_v2 EXCLUDE_FROM_ALL tests/render_arphud_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_arphud_v2.h h9_arphud_layout.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_arphud_v2 PRIVATE . ../dlls)
set_target_properties(render_arphud_v2 PROPERTIES CXX_STANDARD 17)
# The faction, bank and rank windows in the UI v2 look (h9_facwin_v2.h): render_facwin_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_facwin_v2 EXCLUDE_FROM_ALL tests/render_facwin_v2.cpp tests/rank_msgs.h tests/cmdui_raster.h h9_cmdui.cpp h9_facwin_v2.h h9_faction_ui.h h9_bank_ui.h h9_rank_ui.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_facwin_v2 PRIVATE . ../dlls)
set_target_properties(render_facwin_v2 PROPERTIES CXX_STANDARD 17)
# The three rally menus in the UI v2 look (h9_carmenu_v2.h): render_carmenu_v2 <fonts folder> <out folder> [car.ppm|-] [W H]
add_executable(render_carmenu_v2 EXCLUDE_FROM_ALL tests/render_carmenu_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_carmenu_v2.h h9_carmenu_calc.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_carmenu_v2 PRIVATE . ../dlls)
set_target_properties(render_carmenu_v2 PROPERTIES CXX_STANDARD 17)
# The objectives, their popup and the key list in the UI v2 look (ms/objpanel_v2.h): render_objpanel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_objpanel_v2 EXCLUDE_FROM_ALL tests/render_objpanel_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp ms/objpanel_v2.h ms/objpanel_calc.h h9_arphud_v2.h h9_arphud_layout.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_objpanel_v2 PRIVATE . ../dlls)
set_target_properties(render_objpanel_v2 PROPERTIES CXX_STANDARD 17)
# The scoreboard (h9_board_v2.h) at every size to 128 players: render_board_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
add_executable(render_board_v2 EXCLUDE_FROM_ALL tests/render_board_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_board_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_board_v2 PRIVATE . ../dlls)
set_target_properties(render_board_v2 PROPERTIES CXX_STANDARD 17)
# Strategy's E context menus in the UI v2 look (h9_arpctx_v2.h), drawn by their own painter with st_menu's rows: render_arpctx_v2 <fonts folder>
#   <out folder> [vehicle backdrop.ppm] [unit backdrop.ppm]; it also checks how the server's heading lines are read
add_executable(render_arpctx_v2 EXCLUDE_FROM_ALL tests/render_arpctx_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_arpctx_v2.h h9_arpctx_ui.h h9_arpctx_model.h)
target_include_directories(render_arpctx_v2 PRIVATE .)
set_target_properties(render_arpctx_v2 PROPERTIES CXX_STANDARD 17)

# Roleplay's and Adventure's windows in the new look (cl_h9_arp_ui 1), each with what it checks: render_arpctx_arp and render_charsel_v2 <fonts folder>
# <out folder> [...], render_arpinv_v2 and render_arpshop_v2 as their first lines say; test_arpshop the shop window's rules:
#   cmake --build <dir> --target test_arpshop render_arpctx_arp render_charsel_v2 render_arpinv_v2 render_arpshop_v2 --config Release
add_executable(test_arpshop EXCLUDE_FROM_ALL tests/test_arpshop.cpp h9_arpshop_model.h)
foreach(t render_arpctx_arp render_charsel_v2 render_arpinv_v2 render_arpshop_v2)
	add_executable(${t} EXCLUDE_FROM_ALL tests/${t}.cpp tests/cmdui_raster.h h9_cmdui.cpp)
endforeach()
foreach(t test_arpshop render_arpctx_arp render_charsel_v2 render_arpinv_v2 render_arpshop_v2)
	target_include_directories(${t} PRIVATE .)
	set_target_properties(${t} PROPERTIES CXX_STANDARD 17)
endforeach()
# The inventory's harness for broken names: every name a server can send, as wrong as can be, in every window and both looks:
#   cmake --build <dir> --target arpinv_names_test --config Release, then arpinv_names_test <H9XASH\ts folder>
add_executable(arpinv_names_test EXCLUDE_FROM_ALL tests/arpinv_names_test.cpp tests/cmdui_raster.h h9_cmdui.cpp)
target_include_directories(arpinv_names_test PRIVATE .)
set_target_properties(arpinv_names_test PROPERTIES CXX_STANDARD 17)
# Strategy's chat in the UI v2 look (h9_teamchat_v2.h), reading and typing: render_teamchat_v2 <fonts folder> <out folder> [backdrop.ppm ...]
add_executable(render_teamchat_v2 EXCLUDE_FROM_ALL tests/render_teamchat_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_teamchat_v2.h h9_strategy_calc.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_teamchat_v2 PRIVATE .)
set_target_properties(render_teamchat_v2 PROPERTIES CXX_STANDARD 17)
# The Strategy tablet's model, clicks, keys and layout (h9_sttab_model.h, h9_sttab_ui.h), and its previews with the Strategy E context menus:
#   cmake --build <dir> --target sttab_test render_sttab --config Release, then run sttab_test, and render_sttab <folder> (tools\render_arpinv.py <folder>)
add_executable(sttab_test EXCLUDE_FROM_ALL tests/sttab_test.cpp h9_sttab_model.h h9_sttab_ui.h h9_arpctx_model.h h9_arpctx_ui.h h9_stfx_calc.h)
target_include_directories(sttab_test PRIVATE . ../dlls)
add_executable(render_sttab EXCLUDE_FROM_ALL tests/render_sttab.cpp h9_sttab_model.h h9_sttab_ui.h h9_arpctx_model.h h9_arpctx_ui.h h9_strategy_draw.h h9_strategy_calc.h h9_stfx_calc.h h9_stfx_draw.h)
target_include_directories(render_sttab PRIVATE . ../dlls)
set_target_properties(sttab_test render_sttab stfx_test PROPERTIES CXX_STANDARD 17)

# The Strategy notices alone (h9_stnote_calc.h, h9_stnote_draw.h): H9StNote byte by byte, the merges, the rate, the stack, the history, the
# column clear of the radar, the panels and the commander's view at 800x600 to 2560x1440; and the previews (tools\render_arpinv.py <folder>):
#   cmake --build <dir> --target stnote_test render_stnote --config Release, then run stnote_test, and render_stnote <folder>
add_executable(stnote_test EXCLUDE_FROM_ALL tests/stnote_test.cpp h9_stnote_calc.h h9_stnote_draw.h)
target_include_directories(stnote_test PRIVATE . ../dlls)
add_executable(render_stnote EXCLUDE_FROM_ALL tests/render_stnote.cpp h9_stnote_calc.h h9_stnote_draw.h h9_commander_calc.h h9_strategy_calc.h)
target_include_directories(render_stnote PRIVATE . ../dlls)
set_target_properties(stnote_test render_stnote PROPERTIES CXX_STANDARD 17)
# ... and in the UI v2 look (h9_stnote_v2.h) over the command UI's CPU rasteriser: render_stnote_v2 <fonts folder> <bg.ppm or -> <folder> [W H]
add_executable(render_stnote_v2 EXCLUDE_FROM_ALL tests/render_stnote_v2.cpp tests/cmdui_raster.h h9_stnote_v2.h h9_stnote_calc.h h9_cmdui.cpp h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_stnote_v2 PRIVATE .)
set_target_properties(render_stnote_v2 PROPERTIES CXX_STANDARD 17)

# The weather's arithmetic alone (the message, the columns under the sky, the drops, the fog's limits, the clouds), and the walk over a map that says
# whether a player can stand under its sky.
#   cmake --build <dir> --target weather_calc_test weather_sky_test --config Release, then run weather_calc_test and weather_sky_test <maps folder>
# The view distance (client.dll item 340): the server's and the player's limit, and the fog pulled in to it (h9_viewdist_calc.h).
#   cmake --build <dir> --target viewdist_test --config Release, then run viewdist_test
add_executable(viewdist_test EXCLUDE_FROM_ALL tests/viewdist_test.cpp h9_viewdist_calc.h)
add_executable(weather_calc_test EXCLUDE_FROM_ALL
	tests/weather_calc_test.cpp
	h9_weather_calc.h
	h9_weather_screen_calc.h)
add_executable(weather_sky_test EXCLUDE_FROM_ALL
	tests/weather_sky_test.cpp
	h9_weather_sky.h)
add_executable(weather_ground_test EXCLUDE_FROM_ALL
	tests/weather_ground_test.cpp
	h9_weather_body_calc.h
	h9_weather_calc.h
	h9_weather_glass_calc.h
	h9_feet_calc.h
	h9_weather_ground_calc.h)
add_executable(weather_sand_test EXCLUDE_FROM_ALL
	tests/weather_sand_test.cpp
	h9_weather_calc.h
	h9_weather_sand_calc.h)
set_target_properties(weather_calc_test weather_sky_test weather_ground_test weather_sand_test PROPERTIES CXX_STANDARD 17)

# The race's visual effects' arithmetic alone (tyre marks on a snow circle, none in the air, the ring, the fade, the spray's budget).
#   cmake --build <dir> --target racefx_test --config Release, then run racefx_test
add_executable(racefx_test EXCLUDE_FROM_ALL
	tests/racefx_test.cpp
	tests/racefx_rally_checks.h
	h9_racefx_calc.h
	h9_rallyfx_calc.h
	h9_rallysnd_calc.h)

# Rally mode's cameras and the car's tilt, arithmetic alone: the tilt from four heights held to the studio's matrix, the chase and the
# driver's camera, their frame-rate independence, the pull-in, the steering and the wheels.
#   cmake --build <dir> --target rallycam_test --config Release, then run rallycam_test
add_executable(rallycam_test EXCLUDE_FROM_ALL
	tests/rallycam_test.cpp
	h9_rallycam_calc.h)

# Rally mode's steering, arithmetic alone: the heading's rate at 30 to 200 frames a second against HL Rally's per-frame filter at 99, the
# speed gate, reverse, a slide's damping, the handbrake's and the power's kick, the wheel and the gearbox.
#   cmake --build <dir> --target rallysteer_test --config Release, then run rallysteer_test
add_executable(rallysteer_test EXCLUDE_FROM_ALL
	tests/rallysteer_test.cpp
	h9_rallysteer_calc.h)

# The generated first-person hands' rules alone, on the model files as they are on disk: the view pictures of every default-set
# view model, a player model's colours, the generated picture's BMP both ways; given a folder it writes the pictures there.
#   cmake --build <dir> --target handsgen_test --config Release, then run handsgen_test <game folder> [<folder> [<player model> ...]]
add_executable(handsgen_test EXCLUDE_FROM_ALL
	tests/handsgen_test.cpp
	h9_handsgen.cpp
	h9_handsgen.h
	h9_handsbake.cpp
	h9_handsbake.h)
find_package(Threads)
if(Threads_FOUND)
	target_link_libraries(handsgen_test PRIVATE Threads::Threads)
	target_link_libraries(client PRIVATE Threads::Threads)
	# h9_screencopy.cpp finds the GL functions with dlsym
	if(UNIX AND NOT HALFLIFE_EMSCRIPTEN)
		target_link_libraries(client PRIVATE ${CMAKE_DL_LIBS})
	endif()
endif()

# The contextual animations' poses alone (h9_ctxanim_pose.h), on the model files as they are on disk: the arm found, the hand closed, the
# sweep without a jump, the file put back; or one pose of one model written out for a picture.
#   cmake --build <dir> --target ctxanim_test --config Release, then run ctxanim_test view <game folder>/models and ctxanim_test player <game folder>/models/player
add_executable(ctxanim_test EXCLUDE_FROM_ALL
	tests/ctxanim_test.cpp
	h9_ctxanim_pose.h
	h9_ctxanim_table.h)
target_include_directories(ctxanim_test PRIVATE . ../common)
set_target_properties(ctxanim_test PROPERTIES CXX_STANDARD 17)

# The people in the vehicles' seats (h9_vehcrew_calc.h): every player model posed in every seat of every vehicle, the hands on the guns, the
# feet on the floor, the arms not stretched; "pose" writes one out for a picture.
#   cmake --build <dir> --target vehcrew_test --config Release, then run vehcrew_test <game>/models/h9/strategy <game>/models/player
add_executable(vehcrew_test EXCLUDE_FROM_ALL
	tests/vehcrew_test.cpp
	h9_vehcrew_calc.h
	h9_flashlightpose_calc.h
	h9_ctxanim_pose.h)
target_include_directories(vehcrew_test PRIVATE . ../common)
set_target_properties(vehcrew_test PROPERTIES CXX_STANDARD 17)

# The flash at a vehicle gun's muzzle (h9_vehflash_calc.h): its sizes, how it grows and goes, the way its flames lie.
#   cmake --build <dir> --target vehflash_test --config Release, then run vehflash_test
add_executable(vehflash_test EXCLUDE_FROM_ALL
	tests/vehflash_test.cpp
	h9_vehflash_calc.h)
target_include_directories(vehflash_test PRIVATE .)
set_target_properties(vehflash_test PROPERTIES CXX_STANDARD 17)

# Gunfire from far away (h9_farfire_calc.h): how loud a gun is at every distance, the voices; it prints the table.
#   cmake --build <dir> --target farfire_test --config Release, then run farfire_test
add_executable(farfire_test EXCLUDE_FROM_ALL
	tests/farfire_test.cpp
	h9_farfire_calc.h)
target_include_directories(farfire_test PRIVATE .)
set_target_properties(farfire_test PROPERTIES CXX_STANDARD 17)

# Strategy's mix (h9_stmix_calc.h): what a sound is, the budget of the loud ones, the room for the radio.
#   cmake --build <dir> --target stmix_test --config Release, then run stmix_test
add_executable(stmix_test EXCLUDE_FROM_ALL
	tests/stmix_test.cpp
	h9_stmix_calc.h)
target_include_directories(stmix_test PRIVATE .)
set_target_properties(stmix_test PROPERTIES CXX_STANDARD 17)

# Aiming with Strategy's guns (common/h9_aim.h): the table's bounds, the cone by speed and aim, when the aim ends.
#   cmake --build <dir> --target aim_test --config Release, then run aim_test
add_executable(aim_test EXCLUDE_FROM_ALL
	tests/aim_test.cpp
	../common/h9_aim.h)
set_target_properties(aim_test PROPERTIES CXX_STANDARD 17)

# How Strategy's infantry moves (common/h9_soldier.h): the key, the sprint and its breath, lying down and getting up, the stance and the gun.
#   cmake --build <dir> --target soldier_test --config Release, then run soldier_test
add_executable(soldier_test EXCLUDE_FROM_ALL
	tests/soldier_test.cpp
	../common/h9_soldier.h)
set_target_properties(soldier_test PROPERTIES CXX_STANDARD 17)

# How far a round goes on a Strategy map (common/h9_reach.h).
#   cmake --build <dir> --target reach_test --config Release, then run reach_test
add_executable(reach_test EXCLUDE_FROM_ALL
	tests/reach_test.cpp
	../common/h9_reach.h)
set_target_properties(reach_test PROPERTIES CXX_STANDARD 17)

# Where a soldier or a vehicle was a moment ago (common/h9_unlag.h).
#   cmake --build <dir> --target unlag_test --config Release, then run unlag_test
add_executable(unlag_test EXCLUDE_FROM_ALL
	tests/unlag_test.cpp
	../common/h9_unlag.h)
set_target_properties(unlag_test PROPERTIES CXX_STANDARD 17)

# A blow that waits for the one it is meant for (common/h9_meleelag.h).
#   cmake --build <dir> --target meleelag_test --config Release, then run meleelag_test
add_executable(meleelag_test EXCLUDE_FROM_ALL
	tests/meleelag_test.cpp
	../common/h9_meleelag.h)
set_target_properties(meleelag_test PROPERTIES CXX_STANDARD 17)

# How the army guns move in the hands (h9_gunmotion.h): the same at any frame rate, small, back to rest, all but still while aimed.
#   cmake --build <dir> --target gunmotion_test --config Release, then run gunmotion_test
add_executable(gunmotion_test EXCLUDE_FROM_ALL
	tests/gunmotion_test.cpp
	h9_gunmotion.h)
set_target_properties(gunmotion_test PROPERTIES CXX_STANDARD 17)

# The side mark on Strategy's soldiers (h9_sidemark_calc.h, dlls/h9_sentside.h): where it lies, who wears it.
#   cmake --build <dir> --target sidemark_test --config Release, then run sidemark_test
add_executable(sidemark_test EXCLUDE_FROM_ALL
	tests/sidemark_test.cpp
	h9_sidemark_calc.h)
target_include_directories(sidemark_test PRIVATE . ../dlls)
set_target_properties(sidemark_test PROPERTIES CXX_STANDARD 17)

# A place past 4096 units from the map's middle in a message of the game's own (common/h9_farspot.h).
#   cmake --build <dir> --target farspot_test --config Release, then run farspot_test
add_executable(farspot_test EXCLUDE_FROM_ALL
	tests/farspot_test.cpp
	../common/h9_farspot.h)
set_target_properties(farspot_test PROPERTIES CXX_STANDARD 17)

# What a blast looks like in Strategy (h9_stblast_calc.h): how much is seen through its smoke.
#   cmake --build <dir> --target stblast_test --config Release, then run stblast_test
add_executable(stblast_test EXCLUDE_FROM_ALL
	tests/stblast_test.cpp
	h9_stblast_calc.h
	h9_vehdust_calc.h)
set_target_properties(stblast_test PROPERTIES CXX_STANDARD 17)

# How large the army guns' muzzle flash is on the screen (common/h9_gunflash.h).
#   cmake --build <dir> --target gunflash_test --config Release, then run gunflash_test
add_executable(gunflash_test EXCLUDE_FROM_ALL
	tests/gunflash_test.cpp
	../common/h9_gunflash.h)
set_target_properties(gunflash_test PROPERTIES CXX_STANDARD 17)

# What Strategy's surfaces are made of and how a round sounds on them (common/h9_stmaterial.h, h9_stimpact_calc.h).
#   cmake --build <dir> --target stimpact_test --config Release, then run stimpact_test
add_executable(stimpact_test EXCLUDE_FROM_ALL
	tests/stimpact_test.cpp
	h9_stimpact_calc.h
	../common/h9_stmaterial.h)
set_target_properties(stimpact_test PROPERTIES CXX_STANDARD 17)

# The hit marker (h9_hitmark_calc.h): its message, shapes and times; given a fonts folder and a file it draws every kind.
#   cmake --build <dir> --target hitmark_test --config Release, then run hitmark_test [<fonts folder> <out.ppm>]
add_executable(hitmark_test EXCLUDE_FROM_ALL
	tests/hitmark_test.cpp
	tests/cmdui_raster.h
	h9_cmdui.cpp
	h9_hitmark_calc.h)
target_include_directories(hitmark_test PRIVATE .)
set_target_properties(hitmark_test PROPERTIES CXX_STANDARD 17)

# The parachute's rules and movement (pm_shared/h9_parachute.h): when it opens and closes, how it falls.
#   cmake --build <dir> --target parachute_test --config Release, then run parachute_test
add_executable(parachute_test EXCLUDE_FROM_ALL
	tests/parachute_test.cpp
	../pm_shared/h9_parachute.h)
set_target_properties(parachute_test PROPERTIES CXX_STANDARD 17)

# What wheels and tracks throw up (h9_vehdust_calc.h): the ground's kind from its texture and the weather, the colour, how much at what speed.
#   cmake --build <dir> --target vehdust_test --config Release, then run vehdust_test
add_executable(vehdust_test EXCLUDE_FROM_ALL
	tests/vehdust_test.cpp
	h9_vehdust_calc.h)
target_include_directories(vehdust_test PRIVATE . ../common)
set_target_properties(vehdust_test PROPERTIES CXX_STANDARD 17)

# How another player holds the ARP Flashlight (h9_flashlightpose_calc.h): the swing's curve, the torch's place and way, and with a folder the
# right arm found and posed on every player model; "pose" writes one out for a picture.
#   cmake --build <dir> --target flashlightpose_test --config Release, then run flashlightpose_test [player <game>/models/player]
add_executable(flashlightpose_test EXCLUDE_FROM_ALL
	tests/flashlightpose_test.cpp
	h9_flashlightpose_calc.h
	h9_ctxanim_pose.h)
target_include_directories(flashlightpose_test PRIVATE . ../common)
set_target_properties(flashlightpose_test PROPERTIES CXX_STANDARD 17)

# The shove (h9_shovepose_calc.h, the row H9CA_SHOVE): both arms found and pushed on every player model, empty-handed and holding
# something, with no stretched or broken arm; the view models' left arm, or the weapon pushed alone; "pose" writes one out for a picture.
#   cmake --build <dir> --target shovepose_test --config Release, then run shovepose_test player <game>/models/player and view <game>/models
add_executable(shovepose_test EXCLUDE_FROM_ALL
	tests/shovepose_test.cpp
	h9_shovepose_calc.h
	h9_ctxanim_pose.h
	h9_ctxanim_table.h)
target_include_directories(shovepose_test PRIVATE . ../common)
set_target_properties(shovepose_test PROPERTIES CXX_STANDARD 17)

# Where H9's windows lie alone (h9_windows_calc.h): the places kept, free room, the mouse, the order, the light from the wrist.
#   cmake --build <dir> --target windows_test --config Release, then run windows_test
add_executable(windows_test EXCLUDE_FROM_ALL
	tests/windows_test.cpp
	h9_windows_calc.h)
target_include_directories(windows_test PRIVATE .)

# "Press E to use" beside the crosshair: the rules (usehint_test) and the plate (render_usehint_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H])
add_executable(usehint_test EXCLUDE_FROM_ALL tests/usehint_test.cpp h9_usehint_calc.h)
target_include_directories(usehint_test PRIVATE .)
set_target_properties(usehint_test PROPERTIES CXX_STANDARD 17)
add_executable(render_usehint_v2 EXCLUDE_FROM_ALL tests/render_usehint_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_usehint_v2.h h9_usehint_calc.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_usehint_v2 PRIVATE . ../dlls)
set_target_properties(render_usehint_v2 PROPERTIES CXX_STANDARD 17)

# What comes over Apollo RP's radio (render_radiomsg_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H])
add_executable(render_radiomsg_v2 EXCLUDE_FROM_ALL tests/render_radiomsg_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_radiomsg_v2.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_radiomsg_v2 PRIVATE . ../dlls)
set_target_properties(render_radiomsg_v2 PROPERTIES CXX_STANDARD 17)

# The radar of roleplay and adventure: its rules (levels, who is shown, the place beside it) and its look (render_arpradar_v2 <fonts folder> <out.ppm> [map.ppm x edge cx cy x y z [W H]])
add_executable(render_arpradar_v2 EXCLUDE_FROM_ALL tests/render_arpradar_v2.cpp tests/cmdui_raster.h h9_cmdui.cpp h9_arpradar_v2.h h9_arpradar_calc.h h9_radar_v2.h h9_arpkit_v2.h h9_cmdui.h h9_cmdui_kit.h)
target_include_directories(render_arpradar_v2 PRIVATE . ../dlls)
set_target_properties(render_arpradar_v2 PROPERTIES CXX_STANDARD 17)

# Minimized and rolled-up windows alone (h9_minimize_calc.h): what is on the strip and the tabs and in what order, where their buttons
# lie, and the "^" of the faction, bank, rank and inventory windows, which are drawn with no engine.
#   cmake --build <dir> --target minimize_test --config Release, then run minimize_test
add_executable(minimize_test EXCLUDE_FROM_ALL
	tests/minimize_test.cpp
	h9_minimize_calc.h)
target_include_directories(minimize_test PRIVATE .)
set_target_properties(minimize_test PROPERTIES CXX_STANDARD 17)

# The ARP HUD's layout alone (h9_arphud_layout.h): the OOC panel's fixed frame, its messages (repeats counted, "..." where one is cut, the newest shown),
# and the places of the panels, none over another at any screen size.
#   cmake --build <dir> --target arphud_layout_test --config Release, then run arphud_layout_test
add_executable(arphud_layout_test EXCLUDE_FROM_ALL
	tests/arphud_layout_test.cpp
	h9_arphud_layout.h)
target_include_directories(arphud_layout_test PRIVATE .)
set_target_properties(arphud_layout_test PROPERTIES CXX_STANDARD 17)

# The words h9_travel.cpp reads alone (h9_travel_calc.h): an address, a ship, a gate's adventure map.
#   cmake --build <dir> --target h9travel_test --config Release, then run h9travel_test
add_executable(h9travel_test EXCLUDE_FROM_ALL
	tests/h9travel_test.cpp
	h9_travel_calc.h)
target_include_directories(h9travel_test PRIVATE .)

# The mouse on H9 VGUI menus alone (h9_vgui_mouse.h): the row under the mouse, laid out as the menu panel paints it, the double-click rule,
# the system time's bounds, and when a menu that asked for the mouse (an ARP salesman's) brings the cursor up.
#   cmake --build <dir> --target vgui_mouse_test --config Release, then run vgui_mouse_test
add_executable(vgui_mouse_test EXCLUDE_FROM_ALL
	tests/vgui_mouse_test.cpp
	h9_vgui_mouse.h)
target_include_directories(vgui_mouse_test PRIVATE .)

# The flashlight cones alone (h9_spotlight.h): a player with the gun's flashlight or a hand light (EF_DIMLIGHT) gives exactly one cone,
# from the muzzle or the eye, along the view; the gun's wins.
#   cmake --build <dir> --target spotlight_test --config Release, then run spotlight_test
add_executable(spotlight_test EXCLUDE_FROM_ALL
	tests/spotlight_test.cpp
	h9_spotlight.h)
target_include_directories(spotlight_test PRIVATE .)

# The gore without a game: the rule, the state's word, the flight, and which parts each model file gives (gore_test rules; gore_test models <folder>...);
# and pictures of limbs, wounds and blood (gore_pic, its arguments are in the file).
#   cmake --build <dir> --target gore_test gore_pic --config Release
add_executable(gore_test EXCLUDE_FROM_ALL tests/gore_test.cpp tests/gore_rule_checks.h h9_gore_fly.h ../dlls/h9_gore_rule.h ../dlls/h9_gore_parts.h)
add_executable(gore_pic EXCLUDE_FROM_ALL tests/gore_pic.cpp h9_gore_blood.h h9_gore_mesh.h h9_gore_fly.h)
set_target_properties(gore_test gore_pic PROPERTIES CXX_STANDARD 17)

# The ragdolls' solver alone (h9_ragdoll_solve.h): a body falls and comes to rest on a floor, keeps its bones' lengths and its joints'
# limits, does the same twice, stays near its entity, and the box it is checked against the view by holds the model's own;
# ragdoll_test models <folder or .mdl>... counts the model files it can be on.
#   cmake --build <dir> --target ragdoll_test --config Release, then run ragdoll_test
add_executable(ragdoll_test EXCLUDE_FROM_ALL tests/ragdoll_test.cpp h9_ragdoll_solve.h ../dlls/h9_gore_parts.h)
set_target_properties(ragdoll_test PROPERTIES CXX_STANDARD 17)

# The katana's directional fight (common/h9_blade.h): cuts, charge, guards, feints, clashes, the flick, and what goes over the wire.
#   cmake --build <dir> --target blade_test --config Release, then run blade_test
add_executable(blade_test EXCLUDE_FROM_ALL tests/blade_test.cpp ../common/h9_blade.h)
target_include_directories(blade_test PRIVATE ../common)
set_target_properties(blade_test PROPERTIES CXX_STANDARD 17)
# The katana in its owner's own view (h9_blade_pose.h): every move of a fight on the game's view models, or one written out for a clip.
#   cmake --build <dir> --target bladepose_test --config Release, then run bladepose_test view <game folder>/models
add_executable(bladepose_test EXCLUDE_FROM_ALL tests/bladepose_test.cpp h9_blade_pose.h h9_ctxanim_pose.h ../common/h9_blade.h)
target_include_directories(bladepose_test PRIVATE . ../common)
set_target_properties(bladepose_test PROPERTIES CXX_STANDARD 17)

# Armed walkers (h9_npcgait.h): a weapon's grip and pose, the walking sequences, the spine, and the split of the legs' pose from the
# upper body's.   cmake --build <dir> --target npcgait_test --config Release, then run npcgait_test
add_executable(npcgait_test EXCLUDE_FROM_ALL tests/npcgait_test.cpp h9_npcgait.h)
set_target_properties(npcgait_test PROPERTIES CXX_STANDARD 17)

# The per-gamemode key layouts' logic alone: key names against keydefs.h, bind-line parsing, press, repeat and release, held keys, the shipped files.
#   cmake --build <dir> --target keymap_test --config Release, then run keymap_test
add_executable(keymap_test EXCLUDE_FROM_ALL
	tests/keymap_test.cpp
	h9_keymap_calc.h)

# The rally car menu and shop's arithmetic alone: the layout in HL Rally's units, the two-stage queue, the money and the bars with the parts added,
# the text formats, the showroom car's place, spin, drag and shadow, and the shipped key files' `m` key.
#   cmake --build <dir> --target carmenu_test --config Release, then run carmenu_test
add_executable(carmenu_test EXCLUDE_FROM_ALL
	tests/carmenu_test.cpp
	h9_carmenu_calc.h
	../pm_shared/h9_rally_shop.h)

# Rally mode's sounds on the client, arithmetic alone: HL Rally's pitch and volume lines for the local car, the whine, the other cars' guessed revs and
# the four nearest, the squeal's gate and its half second, the backfire's window, the wall, the horn, the file headers' rates.
#   cmake --build <dir> --target rallysnd_test --config Release, then run rallysnd_test
add_executable(rallysnd_test EXCLUDE_FROM_ALL
	tests/rallysnd_test.cpp
	h9_rallysnd_calc.h)

# The MS character screen's rules alone (ms/ms_charsel_calc.h): the layout at several sizes and what the mouse hits, a figure's place and size in
# front of the view against the field of view, the name box's typing and cleaning, the commands to the server, the wrapping of a class's lines.
#   cmake --build <dir> --target ms_charsel_test --config Release, then run ms_charsel_test
add_executable(ms_charsel_test EXCLUDE_FROM_ALL
	ms/ms_charsel_test.cpp
	ms/ms_charsel_calc.h)

# The MS ability meters' rules alone (ms/abilityhud_calc.h): the MSAbil message read from its bytes, what each meter shows as the clock runs,
# where the three stand at several screen sizes clear of TS's own boxes, and the default binds read against a player's configs.
#   cmake --build <dir> --target abilityhud_test --config Release, then run abilityhud_test
add_executable(abilityhud_test EXCLUDE_FROM_ALL
	ms/abilityhud_test.cpp
	ms/abilityhud_calc.h)

# The MS implant meters' rules alone (ms/implanthud_calc.h): the MSImp message read from its bytes (and refused when bad), FX handed on,
# what each meter and the neural load bar show as the clock runs, and where they stand beside the ability meters at several screen sizes.
#   cmake --build <dir> --target implanthud_test --config Release, then run implanthud_test
add_executable(implanthud_test EXCLUDE_FROM_ALL
	ms/implanthud_test.cpp
	ms/implanthud_calc.h
	ms/abilityhud_calc.h)

# The MS scan card's rules alone (ms/scancard_calc.h): the MSScan message read from its bytes (and refused when bad), the fade, the marked
# one nearest the crosshair, and where the card and the brackets stand at several screen sizes.
#   cmake --build <dir> --target scancard_test --config Release, then run scancard_test
add_executable(scancard_test EXCLUDE_FROM_ALL
	ms/scancard_test.cpp
	ms/scancard_calc.h)

# The MS smart lock's rules alone (ms/smartlock_calc.h): the MSSmart message read from its bytes (and refused when bad), the lock being
# built carried on by the client's clock, the stale timer, and the brackets' size, growth and colour.
#   cmake --build <dir> --target smartlock_test --config Release, then run smartlock_test
add_executable(smartlock_test EXCLUDE_FROM_ALL
	ms/smartlock_test.cpp
	ms/smartlock_calc.h)

# The MS boss bar's rules alone (ms/bossbar_calc.h): the MSBoss message read from its bytes (and refused when bad), the trail of the
# health just lost, the percent shown, and where the bar stands at several screen sizes.
#   cmake --build <dir> --target bossbar_test --config Release, then run bossbar_test
add_executable(bossbar_test EXCLUDE_FROM_ALL
	ms/bossbar_test.cpp
	ms/bossbar_calc.h)

# The MS shield bar's rules alone (ms/shieldbar_calc.h): the MSShield message read from its bytes (and refused when bad), the recharge
# run on the client's clock, the break, hit and recharge flashes and their colours, and where the bar stands at several screen sizes.
#   cmake --build <dir> --target shieldbar_test --config Release, then run shieldbar_test
add_executable(shieldbar_test EXCLUDE_FROM_ALL
	ms/shieldbar_test.cpp
	ms/shieldbar_calc.h)

# The MS event log's rules alone (ms/eventlog_calc.h): the MSLog message read from its bytes (and refused when bad), a line cut to the
# panel's width at its spaces, the lines kept, their fading and colours, and where the panel stands at several screen sizes.
#   cmake --build <dir> --target eventlog_test --config Release, then run eventlog_test
add_executable(eventlog_test EXCLUDE_FROM_ALL
	ms/eventlog_test.cpp
	ms/eventlog_calc.h)

# The MS objective panel's rules alone (ms/objpanel_calc.h): the MSObj message read from its bytes (and refused when bad), the list's
# rows, the popups' queue and times, and the keys the key list names.
#   cmake --build <dir> --target objpanel_test --config Release, then run objpanel_test
add_executable(objpanel_test EXCLUDE_FROM_ALL
	ms/objpanel_test.cpp
	ms/objpanel_calc.h)

# The MS weapon slots' rules alone (ms/weaponslots_calc.h): the MSSlots message read from its bytes (and refused when bad), each
# slot's weapon in its own column (keys 1 to 4), kung fu under the melee key or aside, and TS's columns without the message.
#   cmake --build <dir> --target weaponslots_test --config Release, then run weaponslots_test
add_executable(weaponslots_test EXCLUDE_FROM_ALL
	ms/weaponslots_test.cpp
	ms/weaponslots_calc.h)

# The rarity sheen's rules alone (h9_sheen_calc.h): MSSlots op 3 read from its bytes (and refused when bad), each player's tier, wear
# and colour, and when the pass runs, how strong and where along the weapon.
#   cmake --build <dir> --target sheen_test --config Release, then run sheen_test
add_executable(sheen_test EXCLUDE_FROM_ALL
	tests/sheen_test.cpp
	h9_sheen_calc.h)

# The implant effects' rules alone (h9_implantfx_calc.h): MSImpGhost read from its bytes (and refused when bad), the Sandevistan's run
# easing in and out, the world's sound factor and whose sounds it takes, the tint and the edge trail, the afterimages' timing, fading and
# frozen frame, and the test command's numbers.
#   cmake --build <dir> --target implantfx_test --config Release, then run implantfx_test
add_executable(implantfx_test EXCLUDE_FROM_ALL
	tests/implantfx_test.cpp
	h9_implantfx_calc.h)

# Strategy's medpack effects' rules alone (h9_medpack_calc.h): the channels (one a medic, replaced, ended, expired after a lost DONE, found
# by medic or patient), the progress, the beam's arc, the patient's flash, the rising number and its text, the motes' rate and carry.
#   cmake --build <dir> --target medpack_test --config Release, then run medpack_test
add_executable(medpack_test EXCLUDE_FROM_ALL
	tests/medpack_test.cpp
	h9_medpack_calc.h)

# Spice's rage haze alone (h9_rage_calc.h): H9Rage read from its bytes (and refused when bad), the haze building in, holding with its
# throb, fading out, taken again while it holds or fades, ended early, the withdrawal's flicker, and the cvar.
#   cmake --build <dir> --target rage_test --config Release, then run rage_test
add_executable(rage_test EXCLUDE_FROM_ALL
	tests/rage_test.cpp
	h9_rage_calc.h)

# The implant gestures (h9_implantpose_calc.h, h9_implantpose_table.h): a use read from two MSImp SHOWs, the slot's gesture, the debounce
# and the timing; with a folder, each gesture swept on every view or player model's left arm; "pose" writes one out for a picture.
#   cmake --build <dir> --target implantpose_test --config Release, then run implantpose_test [view <game>/models | player <game>/models/player]
add_executable(implantpose_test EXCLUDE_FROM_ALL
	tests/implantpose_test.cpp
	h9_implantpose_calc.h
	h9_implantpose_table.h)
target_include_directories(implantpose_test PRIVATE . ../common)
set_target_properties(implantpose_test PROPERTIES CXX_STANDARD 17)
