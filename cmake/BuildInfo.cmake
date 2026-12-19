include_guard(GLOBAL)

set(APP_GIT_SHA "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        RESULT_VARIABLE _result OUTPUT_VARIABLE _sha
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
    )
    if(_result EQUAL 0)
        set(APP_GIT_SHA "${_sha}")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE _status OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
        )
        if(NOT _status STREQUAL "")
            string(APPEND APP_GIT_SHA "-dirty")
        endif()
    endif()
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --absolute-git-dir
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _git_dir OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
    )
    # The reflog changes on every commit and checkout: re-run CMake so the SHA stays current.
    if(EXISTS "${_git_dir}/logs/HEAD")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_git_dir}/logs/HEAD")
    endif()
endif()

# The build target as <os>-<arch>, the same for every platform: macos-arm64, windows-x86_64.
function(_app_target_platform out)
    if(ANDROID)
        set(os android)
    elseif(APPLE)
        set(os macos)
    else()
        string(TOLOWER "${CMAKE_SYSTEM_NAME}" os)
    endif()
    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" arch)
    if(arch MATCHES "^(arm64|aarch64)$")
        set(arch arm64)
    elseif(arch MATCHES "^(amd64|x86_64|x64)$")
        set(arch x86_64)
    endif()
    set(${out} "${os}-${arch}" PARENT_SCOPE)
endfunction()

function(app_add_build_info target)
    # Honors SOURCE_DATE_EPOCH for reproducible builds.
    string(TIMESTAMP APP_BUILD_TIMESTAMP "%Y-%m-%d %H:%M" UTC)
    # Major.minor.patch: AppleClang appends its own build number (21.0.0.21000401).
    string(REGEX MATCH "^[0-9]+(\\.[0-9]+)?(\\.[0-9]+)?" APP_COMPILER_VERSION
        "${CMAKE_CXX_COMPILER_VERSION}")
    _app_target_platform(APP_TARGET_PLATFORM)

    set(_dir "${CMAKE_CURRENT_BINARY_DIR}/buildinfo")
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/BuildInfo.hpp.in" "${_dir}/BuildInfo.hpp.in" @ONLY)
    # Second pass resolves $<CONFIG>, so multi-config generators get one file per configuration.
    file(GENERATE OUTPUT "${_dir}/$<CONFIG>/App/Gen/BuildInfo.hpp" INPUT "${_dir}/BuildInfo.hpp.in")
    set_property(TARGET ${target} PROPERTY APP_BUILD_INFO_HEADER "${_dir}/$<CONFIG>/App/Gen/BuildInfo.hpp")
    target_include_directories(${target} PUBLIC "${_dir}/$<CONFIG>")
endfunction()
