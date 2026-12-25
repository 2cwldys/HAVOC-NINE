# cmake -DRC=<file.rc> -DFILENAME=<mp.dll> -DDESCRIPTION=<text> -P version_rc.cmake   (Version.cmake runs it)
# Writes the version resource from version.rc.in; an unchanged one is not touched, so nothing is linked again for it.
#
# The version is the game's, from the two files tools/version.mjs reads: H9XASH/ts/h9_patch.txt (1.75c), else h9_release.txt (1.75).
# In a reTS that is not inside HAVOC NINE it is $RETS_VERSION (reTS's own CI: the pushed tag), else git describe, else "unknown".
# The commit is the one the library is built from, "changed since" when a file of reTS differs from it.
# The numeric version has the letter in the place after the numbers: 1.75c is 1.75.3.0, 1.75 is 1.75.0.0; v0.0.1-3-gabc1234 is 0.0.1.3.
cmake_minimum_required(VERSION 3.23)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH _rets)
cmake_path(GET _rets PARENT_PATH _repo)

function(first_word file out)
	set(_word "")
	if(EXISTS "${file}")
		file(READ "${file}" _text)
		string(REGEX MATCH "[^ \t\r\n]+" _word "${_text}")
	endif()
	set(${out} "${_word}" PARENT_SCOPE)
endfunction()

first_word("${_repo}/H9XASH/ts/h9_release.txt" _version)
if(_version STREQUAL "")
	set(_repo "${_rets}")
else()
	first_word("${_repo}/H9XASH/ts/h9_patch.txt" _patch)
	string(REPLACE "." "[.]" _build "${_version}")
	if(_patch MATCHES "^${_build}[a-z]?$")
		set(_version "${_patch}")
	endif()
endif()

function(git out)
	execute_process(COMMAND "${GIT_EXECUTABLE}" --no-optional-locks ${ARGN}
		WORKING_DIRECTORY "${_rets}" OUTPUT_VARIABLE _out ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
	set(${out} "${_out}" PARENT_SCOPE)
endfunction()

set(_commit "")
if(_repo STREQUAL _rets)
	set(_version "$ENV{RETS_VERSION}")
endif()
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${_repo}/.git") # a folder, or a file in a worktree
	git(_commit rev-parse --short HEAD)
	git(_changed status --porcelain --untracked-files=no -- .)
	if(NOT _changed STREQUAL "")
		string(APPEND _commit ", changed since")
	endif()
	if(_version STREQUAL "")
		git(_version describe --tags --match "v*")
	endif()
endif()
if(_commit STREQUAL "")
	set(_commit "unknown")
endif()

set(_numbers 0 0 0 0)
if(_version MATCHES "^v?([0-9]+([.][0-9]+)*)([a-z]?)")
	string(REPLACE "." ";" _numbers "${CMAKE_MATCH_1}")
	if(NOT "${CMAKE_MATCH_3}" STREQUAL "")
		string(FIND "abcdefghijklmnopqrstuvwxyz" "${CMAKE_MATCH_3}" _letter)
		math(EXPR _letter "${_letter} + 1")
		list(APPEND _numbers ${_letter})
	elseif(_version MATCHES "-([0-9]+)-g[0-9a-f]+$")
		list(APPEND _numbers ${CMAKE_MATCH_1})
	endif()
	list(APPEND _numbers 0 0 0)
	list(SUBLIST _numbers 0 4 _numbers)
endif()
if(_version STREQUAL "")
	set(_version "unknown")
endif()
list(JOIN _numbers "," RETS_NUMBERS)
set(RETS_VERSION "${_version}")
set(RETS_COMMIT "${_commit}")

configure_file("${CMAKE_CURRENT_LIST_DIR}/version.rc.in" "${RC}" @ONLY)
message(STATUS "${FILENAME}: version ${RETS_VERSION} (commit ${RETS_COMMIT})")
