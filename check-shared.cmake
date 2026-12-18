# The shared code's guard: stops the build when a file in this folder no longer matches the 'shared'
# branch it was pulled from.
#
# NeoBeat, Batchcut and MidiJaQ each keep a copy of this folder at Source/neobeat, pulled from the
# repository's 'shared' branch with git subtree (README.md beside this file says how). SHARED.sha256
# lists every file with its hash, as the 'shared' branch has it. A file edited inside one plugin's
# tree alone no longer matches, and the build stops here, before the programs drift apart again.
#
# Line endings are ignored, because a Windows checkout may turn LF into CRLF: only a real edit fails.
#
#   include (Source/neobeat/check-shared.cmake)        configure time, in each plugin's CMakeLists.txt
#   cmake -P Source/neobeat/check-shared.cmake          build time (the plugin's check_shared target)
#   cmake -DNEOBEAT_SHARED_UPDATE=ON -P check-shared.cmake    on the 'shared' branch only: rewrite SHARED.sha256

# include() gives this file its own policy scope, so this does not change the including project's.
cmake_policy (VERSION 3.22)

# The hash of a file as the 'shared' branch stores it: CRLF read as LF.
function (_neobeat_shared_hash file out)
    file (READ "${file}" content)
    string (REPLACE "\r\n" "\n" content "${content}")
    string (SHA256 hash "${content}")
    set (${out} "${hash}" PARENT_SCOPE)
endfunction()

# Every file the manifest covers: all of them except the manifest itself, git's own link (a worktree
# of the 'shared' branch has one) and what an operating system leaves behind (.DS_Store, Thumbs.db,
# desktop.ini).
function (_neobeat_shared_files dir out)
    file (GLOB_RECURSE found LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    set (kept "")
    foreach (rel IN LISTS found)
        get_filename_component (name "${rel}" NAME)
        if (rel STREQUAL "SHARED.sha256" OR rel STREQUAL ".git" OR rel MATCHES "^\\.git/"
            OR name STREQUAL ".DS_Store" OR name STREQUAL "Thumbs.db" OR name STREQUAL "desktop.ini")
            continue()
        endif()
        list (APPEND kept "${rel}")
    endforeach()
    list (SORT kept)
    set (${out} "${kept}" PARENT_SCOPE)
endfunction()

function (_neobeat_check_shared dir update)
    _neobeat_shared_files ("${dir}" files)

    if (update)
        set (text "")
        foreach (rel IN LISTS files)
            _neobeat_shared_hash ("${dir}/${rel}" hash)
            string (APPEND text "${hash}  ${rel}\n")
        endforeach()
        file (WRITE "${dir}/SHARED.sha256" "${text}")
        list (LENGTH files n)
        message (STATUS "Wrote SHARED.sha256: ${n} files.")
        return()
    endif()

    if (NOT EXISTS "${dir}/SHARED.sha256")
        message (FATAL_ERROR "${dir}/SHARED.sha256 is missing, so the shared code cannot be checked. "
                             "It comes from the 'shared' branch; see ${dir}/README.md.")
    endif()

    file (STRINGS "${dir}/SHARED.sha256" lines)
    set (listed "")
    set (problems "")
    foreach (line IN LISTS lines)
        if (NOT line MATCHES "^([0-9a-f]+)  (.+)$")
            continue()
        endif()
        set (want "${CMAKE_MATCH_1}")
        set (rel "${CMAKE_MATCH_2}")
        list (APPEND listed "${rel}")
        if (NOT EXISTS "${dir}/${rel}")
            string (APPEND problems "  missing:  ${rel}\n")
        else()
            _neobeat_shared_hash ("${dir}/${rel}" got)
            if (NOT got STREQUAL want)
                string (APPEND problems "  changed:  ${rel}\n")
            endif()
        endif()
    endforeach()
    foreach (rel IN LISTS files)
        if (NOT rel IN_LIST listed)
            string (APPEND problems "  added:    ${rel}\n")
        endif()
    endforeach()

    if (NOT problems STREQUAL "")
        message (FATAL_ERROR "The shared code in ${dir} no longer matches the 'shared' branch:\n${problems}"
                             "Shared code is changed on the 'shared' branch and pulled into each plugin with git subtree, "
                             "so NeoBeat, Batchcut and MidiJaQ keep the same copy. How: ${dir}/README.md")
    endif()
    list (LENGTH listed n)
    message (STATUS "Shared code: all ${n} files match the 'shared' branch.")
endfunction()

# Rewriting the manifest is for the 'shared' branch, by hand: never while a plugin configures.
if (NEOBEAT_SHARED_UPDATE AND NOT CMAKE_SCRIPT_MODE_FILE)
    message (FATAL_ERROR "NEOBEAT_SHARED_UPDATE rewrites SHARED.sha256 and only works as: cmake -DNEOBEAT_SHARED_UPDATE=ON -P check-shared.cmake")
endif()
_neobeat_check_shared ("${CMAKE_CURRENT_LIST_DIR}" "${NEOBEAT_SHARED_UPDATE}")
