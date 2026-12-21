# Resolves Viceroy version metadata from Git tags at configure or build time.
# Intended for inclusion from CMakeLists.txt and cmake -P script invocations.

function(viceroy_resolve_git_version SOURCE_DIR)
    set(VICEROY_FALLBACK_VERSION "0.9.5")

    if(NOT GIT_EXECUTABLE)
        find_program(GIT_EXECUTABLE NAMES git)
    endif()

    set(_version "${VICEROY_FALLBACK_VERSION}")
    set(_version_full "${VICEROY_FALLBACK_VERSION}")
    set(_git_commit "unknown")
    set(_commits_ahead "0")

    if(GIT_EXECUTABLE)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" describe --tags --long
                    --match "[0-9]*.[0-9]*.[0-9]*"
                    --match "v[0-9]*.[0-9]*.[0-9]*"
            WORKING_DIRECTORY "${SOURCE_DIR}"
            RESULT_VARIABLE _git_describe_result
            OUTPUT_VARIABLE _git_describe
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )

        set(_matched FALSE)
        if(_git_describe_result EQUAL 0)
            if(_git_describe MATCHES "^v?([0-9]+\\.[0-9]+\\.[0-9]+)-([0-9]+)-g([0-9a-f]+)$")
                set(_version "${CMAKE_MATCH_1}")
                set(_commits_ahead "${CMAKE_MATCH_2}")
                set(_git_commit "${CMAKE_MATCH_3}")
                if(_commits_ahead STREQUAL "0")
                    set(_version_full "${_version}")
                else()
                    set(_version_full "${_version}+${_commits_ahead}.g${_git_commit}")
                endif()
                set(_matched TRUE)
            elseif(_git_describe MATCHES "^v?([0-9]+\\.[0-9]+\\.[0-9]+)-([0-9A-Za-z.]+)-([0-9]+)-g([0-9a-f]+)$")
                set(_version "${CMAKE_MATCH_1}")
                set(_prerelease "${CMAKE_MATCH_2}")
                set(_commits_ahead "${CMAKE_MATCH_3}")
                set(_git_commit "${CMAKE_MATCH_4}")
                if(_commits_ahead STREQUAL "0")
                    set(_version_full "${_version}-${_prerelease}")
                else()
                    set(_version_full "${_version}-${_prerelease}+${_commits_ahead}.g${_git_commit}")
                endif()
                set(_matched TRUE)
            endif()
        endif()

        if(NOT _matched)
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
                WORKING_DIRECTORY "${SOURCE_DIR}"
                RESULT_VARIABLE _git_rev_result
                OUTPUT_VARIABLE _git_rev
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_git_rev_result EQUAL 0 AND NOT _git_rev STREQUAL "")
                set(_git_commit "${_git_rev}")
                set(_version_full "${_version}+g${_git_commit}")
            endif()
        endif()
    endif()

    # Generate build date in original game format: day-MonthAbbrev-year (e.g., 19-Nov-2026)
    string(TIMESTAMP _build_date "%d-%b-%Y")

    set(VICEROY_VERSION "${_version}" PARENT_SCOPE)
    set(VICEROY_VERSION_FULL "${_version_full}" PARENT_SCOPE)
    set(VICEROY_GIT_COMMIT "${_git_commit}" PARENT_SCOPE)
    set(VICEROY_GIT_COMMITS_AHEAD "${_commits_ahead}" PARENT_SCOPE)
    set(VICEROY_BUILD_DATE "${_build_date}" PARENT_SCOPE)
endfunction()
