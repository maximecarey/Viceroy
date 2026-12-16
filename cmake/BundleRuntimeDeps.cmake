# Bundles required non-system runtime shared libraries and their third-party
# licenses into the install prefix (works for both `cmake --install` and CPack).
#
# Expected variables (passed from install(CODE ...)):
#   VICEROY_BIN_DIR
#   VICEROY_LIB_DIR
#   VICEROY_DOC_DIR
#   VICEROY_MACOS_BUNDLE

function(_viceroy_resolve_install_path out_var raw_path)
    if(IS_ABSOLUTE "${raw_path}")
        set(${out_var} "$ENV{DESTDIR}${raw_path}" PARENT_SCOPE)
    else()
        set(${out_var} "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/${raw_path}" PARENT_SCOPE)
    endif()
endfunction()

function(_viceroy_infer_pkg_name out_var lib_real_path)
    get_filename_component(_lib_file "${lib_real_path}" NAME)
    # Match Homebrew Cellar/<pkg>/<version>/...
    if(lib_real_path MATCHES "/Cellar/([^/]+)/[^/]+/")
        set(${out_var} "${CMAKE_MATCH_1}" PARENT_SCOPE)
        return()
    endif()
    # vcpkg installed tree (<installed>/<triplet>/bin/<name>.dll): derive from DLL stem
    if(lib_real_path MATCHES "[/\\\\][^/\\\\]*-windows[^/\\\\]*[/\\\\]bin[/\\\\]")
        string(REGEX REPLACE "\\.dll$" "" _stem "${_lib_file}")
        string(REGEX REPLACE "-[0-9]+$" "" _stem "${_stem}")
        string(TOLOWER "${_stem}" _stem)
        set(${out_var} "${_stem}" PARENT_SCOPE)
        return()
    endif()
    # Match Nix / vcpkg / generic <prefix>/<pkg>/lib/...
    get_filename_component(_parent1 "${lib_real_path}" DIRECTORY)
    get_filename_component(_parent2 "${_parent1}" DIRECTORY)
    get_filename_component(_parent2_name "${_parent2}" NAME)
    if(_parent2_name AND NOT _parent2_name MATCHES "^(usr|local|opt|homebrew|lib|lib64|bin|System|Frameworks)$")
        set(${out_var} "${_parent2_name}" PARENT_SCOPE)
        return()
    endif()
    string(REGEX REPLACE "\\.(so(\\.[0-9]+)*|dylib|dll)$" "" _stem "${_lib_file}")
    string(REGEX REPLACE "^lib" "" _stem "${_stem}")
    string(REGEX REPLACE "\\.[0-9]+$" "" _stem "${_stem}")
    set(${out_var} "${_stem}" PARENT_SCOPE)
endfunction()

function(_viceroy_harvest_licenses bundled_real_paths dest_doc_dir)
    if(NOT bundled_real_paths)
        return()
    endif()

    set(_licenses_root "${dest_doc_dir}/licenses")
    file(MAKE_DIRECTORY "${_licenses_root}")

    set(_summary_lines
        "Third-Party Runtime Libraries & Licenses\n"
        "========================================\n\n"
        "This distribution bundles the following third-party runtime shared libraries.\n"
        "Their license texts are included under licenses/<package>/ alongside Viceroy's\n"
        "GNU General Public License v3 (LICENSE).\n\n"
    )

    set(_seen_libs "")
    foreach(_lib_real IN LISTS bundled_real_paths)
        if(_lib_real IN_LIST _seen_libs)
            continue()
        endif()
        list(APPEND _seen_libs "${_lib_real}")

        get_filename_component(_lib_name "${_lib_real}" NAME)
        _viceroy_infer_pkg_name(_pkg_name "${_lib_real}")

        # Collect candidate directories that may hold upstream license files
        set(_search_dirs "")
        set(_cur "${_lib_real}")
        foreach(_depth RANGE 1 4)
            get_filename_component(_cur "${_cur}" DIRECTORY)
            if(_cur AND EXISTS "${_cur}" AND NOT _cur STREQUAL "/" AND NOT _cur STREQUAL "/usr" AND NOT _cur STREQUAL "/usr/local")
                list(APPEND _search_dirs "${_cur}")
            endif()
        endforeach()

        get_filename_component(_lib_dir "${_lib_real}" DIRECTORY)
        get_filename_component(_prefix_dir "${_lib_dir}" DIRECTORY)
        string(REPLACE "_" "-" _pkg_dash "${_pkg_name}")
        list(APPEND _search_dirs
            "${_prefix_dir}/share/${_pkg_dash}"
            "${_prefix_dir}/share/lib${_pkg_name}"
            "${_prefix_dir}/share/licenses/${_pkg_name}"
            "${_prefix_dir}/share/doc/${_pkg_name}"
            "${_prefix_dir}/share/${_pkg_name}"
            "/usr/share/doc/lib${_pkg_name}"
            "/usr/share/doc/${_pkg_name}"
            "/usr/share/licenses/${_pkg_name}"
        )
        list(REMOVE_DUPLICATES _search_dirs)

        set(_found_files "")
        foreach(_dir IN LISTS _search_dirs)
            if(NOT IS_DIRECTORY "${_dir}")
                continue()
            endif()
            file(GLOB _candidates LIST_DIRECTORIES false "${_dir}/*")
            foreach(_cand IN LISTS _candidates)
                if(IS_DIRECTORY "${_cand}")
                    continue()
                endif()
                get_filename_component(_cname "${_cand}" NAME)
                string(TOUPPER "${_cname}" _cname_up)
                if(_cname_up MATCHES "^(LICENSE|COPYING|COPYRIGHT|NOTICE|AUTHORS)(\\..*)?$")
                    list(APPEND _found_files "${_cand}")
                endif()
            endforeach()
        endforeach()
        list(REMOVE_DUPLICATES _found_files)

        set(_copied_rel "")
        if(_found_files)
            set(_pkg_lic_dir "${_licenses_root}/${_pkg_name}")
            file(MAKE_DIRECTORY "${_pkg_lic_dir}")
            foreach(_lf IN LISTS _found_files)
                get_filename_component(_lf_name "${_lf}" NAME)
                file(COPY "${_lf}" DESTINATION "${_pkg_lic_dir}")
                list(APPEND _copied_rel "licenses/${_pkg_name}/${_lf_name}")
            endforeach()
        endif()

        list(APPEND _summary_lines "* ${_lib_name} (package: ${_pkg_name})\n")
        if(_copied_rel)
            list(REMOVE_DUPLICATES _copied_rel)
            foreach(_rel IN LISTS _copied_rel)
                list(APPEND _summary_lines "    License file: ${_rel}\n")
            endforeach()
        else()
            list(APPEND _summary_lines "    License file: (refer to upstream ${_pkg_name} distribution)\n")
        endif()
    endforeach()

    string(JOIN "" _summary_text ${_summary_lines})
    file(WRITE "${dest_doc_dir}/THIRD_PARTY_LICENSES.txt" "${_summary_text}")
endfunction()

function(_viceroy_macos_get_deps target_file out_deps_var)
    execute_process(
        COMMAND otool -L "${target_file}"
        RESULT_VARIABLE _rc
        OUTPUT_VARIABLE _out
        ERROR_QUIET
    )
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "BundleRuntimeDeps: otool -L failed for ${target_file}")
    endif()
    string(REPLACE "\n" ";" _lines "${_out}")
    set(_deps "")
    set(_first TRUE)
    foreach(_line IN LISTS _lines)
        if(_first)
            set(_first FALSE)
            continue()
        endif()
        string(STRIP "${_line}" _trimmed)
        if(_trimmed MATCHES "^([^ ]+) \\(")
            set(_dep "${CMAKE_MATCH_1}")
            list(APPEND _deps "${_dep}")
        endif()
    endforeach()
    set(${out_deps_var} "${_deps}" PARENT_SCOPE)
endfunction()

function(_viceroy_macos_get_rpaths target_file out_rpaths_var)
    execute_process(
        COMMAND otool -l "${target_file}"
        RESULT_VARIABLE _rc
        OUTPUT_VARIABLE _out
        ERROR_QUIET
    )
    set(_rpaths "")
    if(_rc EQUAL 0)
        string(REPLACE "\n" ";" _lines "${_out}")
        set(_expect_path FALSE)
        foreach(_line IN LISTS _lines)
            if(_line MATCHES "cmd LC_RPATH")
                set(_expect_path TRUE)
            elseif(_expect_path AND _line MATCHES "path (.+) \\(offset")
                list(APPEND _rpaths "${CMAKE_MATCH_1}")
                set(_expect_path FALSE)
            endif()
        endforeach()
    endif()
    set(${out_rpaths_var} "${_rpaths}" PARENT_SCOPE)
endfunction()

function(_viceroy_macos_bundle_set exe_list dest_lib_dir exe_rpath out_reals_var)
    file(MAKE_DIRECTORY "${dest_lib_dir}")

    set(_queue "")
    set(_processed_reals "")
    set(_copied_dylibs "")

    foreach(_exe IN LISTS exe_list)
        if(NOT EXISTS "${_exe}")
            continue()
        endif()
        _viceroy_macos_get_deps("${_exe}" _exe_deps)
        foreach(_dep IN LISTS _exe_deps)
            if(_dep MATCHES "^(/System/|/usr/lib/|@)")
                continue()
            endif()
            if(EXISTS "${_dep}")
                list(APPEND _queue "${_dep}")
            endif()
        endforeach()
    endforeach()

    # Recursively discover transitive non-system dylibs (plus sdl2-compat -> SDL3)
    while(_queue)
        list(POP_FRONT _queue _cand)
        file(REAL_PATH "${_cand}" _real)
        if(_real IN_LIST _processed_reals)
            continue()
        endif()
        list(APPEND _processed_reals "${_real}")

        get_filename_component(_cname "${_real}" NAME)
        set(_dst "${dest_lib_dir}/${_cname}")
        file(COPY_FILE "${_real}" "${_dst}")
        file(CHMOD "${_dst}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
        list(APPEND _copied_dylibs "${_dst}")

        _viceroy_macos_get_deps("${_real}" _sub_deps)
        foreach(_sdep IN LISTS _sub_deps)
            if(_sdep MATCHES "^(/System/|/usr/lib/|@)")
                continue()
            endif()
            if(EXISTS "${_sdep}")
                list(APPEND _queue "${_sdep}")
            endif()
        endforeach()

        # sdl2-compat loads libSDL3.dylib dynamically via dlopen("@loader_path/libSDL3.dylib").
        if(_cname MATCHES "^libSDL2-2\\.0.*\\.dylib$")
            set(_sdl3_candidates
                "/opt/homebrew/opt/sdl3/lib/libSDL3.0.dylib"
                "/usr/local/opt/sdl3/lib/libSDL3.0.dylib"
            )
            get_filename_component(_sdl2_lib_dir "${_cand}" DIRECTORY)
            get_filename_component(_sdl2_opt_dir "${_sdl2_lib_dir}" DIRECTORY)
            get_filename_component(_homebrew_opt "${_sdl2_opt_dir}" DIRECTORY)
            list(PREPEND _sdl3_candidates "${_homebrew_opt}/sdl3/lib/libSDL3.0.dylib")

            foreach(_sdl3_cand IN LISTS _sdl3_candidates)
                if(EXISTS "${_sdl3_cand}")
                    list(APPEND _queue "${_sdl3_cand}")
                    execute_process(
                        COMMAND "${CMAKE_COMMAND}" -E create_symlink "libSDL3.0.dylib" "${dest_lib_dir}/libSDL3.dylib"
                    )
                    break()
                endif()
            endforeach()
        endif()
    endwhile()

    # Rewrite LC_ID_DYLIB, LC_LOAD_DYLIB, and RPATHs in copied dylibs
    foreach(_dylib IN LISTS _copied_dylibs)
        get_filename_component(_dname "${_dylib}" NAME)
        execute_process(COMMAND install_name_tool -id "@rpath/${_dname}" "${_dylib}" RESULT_VARIABLE _rc)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "install_name_tool -id failed on ${_dylib}")
        endif()

        _viceroy_macos_get_deps("${_dylib}" _ddeps)
        foreach(_ddep IN LISTS _ddeps)
            if(_ddep MATCHES "^(/System/|/usr/lib/|@)")
                continue()
            endif()
            if(EXISTS "${_ddep}")
                file(REAL_PATH "${_ddep}" _ddep_real)
                get_filename_component(_dep_leaf "${_ddep_real}" NAME)
            else()
                get_filename_component(_dep_leaf "${_ddep}" NAME)
            endif()
            execute_process(
                COMMAND install_name_tool -change "${_ddep}" "@rpath/${_dep_leaf}" "${_dylib}"
                RESULT_VARIABLE _rc
            )
        endforeach()

        _viceroy_macos_get_rpaths("${_dylib}" _existing_rpaths)
        set(_has_loader_rpath FALSE)
        foreach(_rp IN LISTS _existing_rpaths)
            if(_rp STREQUAL "@loader_path")
                set(_has_loader_rpath TRUE)
            elseif(_rp MATCHES "^/")
                execute_process(COMMAND install_name_tool -delete_rpath "${_rp}" "${_dylib}" ERROR_QUIET)
            endif()
        endforeach()
        if(NOT _has_loader_rpath)
            execute_process(COMMAND install_name_tool -add_rpath "@loader_path" "${_dylib}" ERROR_QUIET)
        endif()
    endforeach()

    # Rewrite LC_LOAD_DYLIB and RPATHs in installed executables
    foreach(_exe IN LISTS exe_list)
        if(NOT EXISTS "${_exe}")
            continue()
        endif()
        file(CHMOD "${_exe}" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
        _viceroy_macos_get_deps("${_exe}" _edeps)
        foreach(_edep IN LISTS _edeps)
            if(_edep MATCHES "^(/System/|/usr/lib/|@)")
                continue()
            endif()
            if(EXISTS "${_edep}")
                file(REAL_PATH "${_edep}" _edep_real)
                get_filename_component(_dep_leaf "${_edep_real}" NAME)
            else()
                get_filename_component(_dep_leaf "${_edep}" NAME)
            endif()
            execute_process(
                COMMAND install_name_tool -change "${_edep}" "@rpath/${_dep_leaf}" "${_exe}"
                RESULT_VARIABLE _rc
            )
            if(NOT _rc EQUAL 0)
                message(FATAL_ERROR "install_name_tool -change ${_edep} failed on ${_exe}")
            endif()
        endforeach()

        _viceroy_macos_get_rpaths("${_exe}" _existing_rpaths)
        set(_has_target_rpath FALSE)
        foreach(_rp IN LISTS _existing_rpaths)
            if(_rp STREQUAL "${exe_rpath}")
                set(_has_target_rpath TRUE)
            elseif(_rp MATCHES "^/")
                execute_process(COMMAND install_name_tool -delete_rpath "${_rp}" "${_exe}" ERROR_QUIET)
            endif()
        endforeach()
        if(NOT _has_target_rpath)
            execute_process(COMMAND install_name_tool -add_rpath "${exe_rpath}" "${_exe}" ERROR_QUIET)
        endif()
    endforeach()

    # Refresh ad-hoc code signatures after Mach-O rewrites
    find_program(_codesign_exe codesign)
    if(_codesign_exe)
        foreach(_dylib IN LISTS _copied_dylibs)
            execute_process(COMMAND "${_codesign_exe}" --force --sign - "${_dylib}" RESULT_VARIABLE _rc)
            if(NOT _rc EQUAL 0)
                message(FATAL_ERROR "codesign failed on ${_dylib}")
            endif()
        endforeach()
        foreach(_exe IN LISTS exe_list)
            if(EXISTS "${_exe}")
                execute_process(COMMAND "${_codesign_exe}" --force --sign - "${_exe}" RESULT_VARIABLE _rc)
                if(NOT _rc EQUAL 0)
                    message(FATAL_ERROR "codesign failed on ${_exe}")
                endif()
            endif()
        endforeach()
    endif()

    set(${out_reals_var} "${_processed_reals}" PARENT_SCOPE)
endfunction()

_viceroy_resolve_install_path(_dest_bin "${VICEROY_BIN_DIR}")
_viceroy_resolve_install_path(_dest_lib "${VICEROY_LIB_DIR}")
_viceroy_resolve_install_path(_dest_doc "${VICEROY_DOC_DIR}")
set(_dest_prefix "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")

set(_all_bundled_reals "")

if(APPLE)
    set(_cli_exes "")
    foreach(_candidate "${_dest_bin}/viceroy" "${_dest_bin}/viewer")
        if(EXISTS "${_candidate}")
            list(APPEND _cli_exes "${_candidate}")
        endif()
    endforeach()
    if(_cli_exes)
        _viceroy_macos_bundle_set("${_cli_exes}" "${_dest_lib}" "@executable_path/../lib" _cli_reals)
        list(APPEND _all_bundled_reals ${_cli_reals})
    endif()

    set(_app_exe "${_dest_prefix}/Viceroy.app/Contents/MacOS/Viceroy")
    if(EXISTS "${_app_exe}")
        _viceroy_macos_bundle_set("${_app_exe}" "${_dest_prefix}/Viceroy.app/Contents/Frameworks" "@executable_path/../Frameworks" _app_reals)
        list(APPEND _all_bundled_reals ${_app_reals})
    endif()
elseif(WIN32)
    set(_win_exes "")
    foreach(_candidate "${_dest_bin}/viceroy.exe" "${_dest_bin}/viewer.exe")
        if(EXISTS "${_candidate}")
            list(APPEND _win_exes "${_candidate}")
        endif()
    endforeach()
    if(_win_exes)
        file(GET_RUNTIME_DEPENDENCIES
            EXECUTABLES ${_win_exes}
            DIRECTORIES ${VICEROY_RUNTIME_SEARCH_DIRS}
            RESOLVED_DEPENDENCIES_VAR _resolved
            UNRESOLVED_DEPENDENCIES_VAR _unresolved
            PRE_EXCLUDE_REGEXES
                "api-ms-.*"
                "ext-ms-.*"
            POST_EXCLUDE_REGEXES
                ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\].*"
                ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\][Ww][Ii][Nn][Ss][Xx][Ss][/\\\\].*"
        )
        foreach(_dep IN LISTS _resolved)
            file(REAL_PATH "${_dep}" _real)
            file(INSTALL DESTINATION "${_dest_bin}" TYPE SHARED_LIBRARY FILES "${_real}")
            list(APPEND _all_bundled_reals "${_real}")
        endforeach()
    endif()
elseif(UNIX)
    set(_lin_exes "")
    foreach(_candidate "${_dest_bin}/viceroy" "${_dest_bin}/viewer")
        if(EXISTS "${_candidate}")
            list(APPEND _lin_exes "${_candidate}")
        endif()
    endforeach()
    if(_lin_exes)
        file(GET_RUNTIME_DEPENDENCIES
            EXECUTABLES ${_lin_exes}
            DIRECTORIES ${VICEROY_RUNTIME_SEARCH_DIRS}
            RESOLVED_DEPENDENCIES_VAR _resolved
            UNRESOLVED_DEPENDENCIES_VAR _unresolved
            POST_EXCLUDE_REGEXES
                ".*/ld-linux[^/]*$"
                ".*/libc\\.so.*"
                ".*/libm\\.so.*"
                ".*/libpthread\\.so.*"
                ".*/libdl\\.so.*"
                ".*/librt\\.so.*"
                ".*/libstdc\\+\\+\\.so.*"
                ".*/libgcc_s\\.so.*"
                ".*/libGL[^/]*\\.so.*"
                ".*/libEGL[^/]*\\.so.*"
                ".*/libX[^/]*\\.so.*"
                ".*/libxcb[^/]*\\.so.*"
                ".*/libwayland[^/]*\\.so.*"
                ".*/libasound\\.so.*"
                ".*/libpulse[^/]*\\.so.*"
                ".*/libdbus[^/]*\\.so.*"
                ".*/libdrm\\.so.*"
                ".*/libgbm\\.so.*"
                ".*/libudev\\.so.*"
                ".*/libpipewire[^/]*\\.so.*"
        )
        file(MAKE_DIRECTORY "${_dest_lib}")
        foreach(_dep IN LISTS _resolved)
            file(REAL_PATH "${_dep}" _real)
            get_filename_component(_soname "${_dep}" NAME)
            file(COPY_FILE "${_real}" "${_dest_lib}/${_soname}")
            list(APPEND _all_bundled_reals "${_real}")
        endforeach()
    endif()
endif()

_viceroy_harvest_licenses("${_all_bundled_reals}" "${_dest_doc}")

# Re-seal the macOS .app bundle after license files were added to Resources
if(APPLE AND EXISTS "${_dest_prefix}/Viceroy.app")
    find_program(_codesign_bundle codesign)
    if(_codesign_bundle)
        execute_process(
            COMMAND "${_codesign_bundle}" --force --deep --sign - "${_dest_prefix}/Viceroy.app"
            RESULT_VARIABLE _rc
        )
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "codesign failed on ${_dest_prefix}/Viceroy.app")
        endif()
    endif()
endif()
