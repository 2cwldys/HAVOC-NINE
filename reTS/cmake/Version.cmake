# The version resource of the Windows libraries (Explorer: Properties, Details). version_rc.cmake writes it when this is configured
# and again at every build, so a new version or commit reaches the library by itself, whichever way it is built.
# <target> <OriginalFilename> <FileDescription>
function(rets_version_resource target filename description)
	if(NOT WIN32)
		return()
	endif()
	set(_rc "${CMAKE_CURRENT_BINARY_DIR}/${target}_version.rc")
	set(_write "${CMAKE_COMMAND}" "-DRC=${_rc}" "-DFILENAME=${filename}" "-DDESCRIPTION=${description}"
		-P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/version_rc.cmake")
	execute_process(COMMAND ${_write} COMMAND_ERROR_IS_FATAL ANY)
	add_custom_target(${target}_version COMMAND ${_write} BYPRODUCTS "${_rc}" COMMENT "Version resource of ${filename}" VERBATIM)
	add_dependencies(${target} ${target}_version)
	target_sources(${target} PRIVATE "${_rc}")
endfunction()
