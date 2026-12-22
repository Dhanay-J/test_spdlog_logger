cmake_minimum_required(VERSION 3.16)
project(test_log CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Build mode: CLI | GUI | LIB
# Default: CLI
# ---------------------------------------------------------------------------
set(BUILD_MODE "CLI" CACHE STRING "Build mode: CLI, GUI, or LIB")
set_property(CACHE BUILD_MODE PROPERTY STRINGS CLI GUI LIB)

if(NOT BUILD_MODE MATCHES "^(CLI|GUI|LIB)$")
    message(FATAL_ERROR "BUILD_MODE must be CLI, GUI, or LIB (got: '${BUILD_MODE}')")
endif()

find_package(spdlog CONFIG REQUIRED)

# Shared include directory for app headers (app/application.hpp, app/log_queue.hpp)
set(APP_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(BUILD_MODE STREQUAL "CLI")
    add_executable(test_log
        src/main.cpp
        src/log_queue.cpp
    )
    target_include_directories(test_log PRIVATE "${APP_INCLUDE_DIR}")
    target_link_libraries(test_log PRIVATE spdlog::spdlog)
    set(TARGET_NAME test_log)

elseif(BUILD_MODE STREQUAL "GUI")
    # raylib
    find_package(raylib 5.5 QUIET)
    if(NOT raylib_FOUND)
        include(FetchContent)
        set(RAYLIB_VERSION 5.5)
        FetchContent_Declare(
            raylib
            URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP OFF
        )
        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(raylib)
    endif()

    add_executable(test_log_gui
        src/gui.cpp
        src/log_queue.cpp
    )
    target_include_directories(test_log_gui PRIVATE "${APP_INCLUDE_DIR}")
    target_link_libraries(test_log_gui PRIVATE
        spdlog::spdlog
        raylib
    )
    set(TARGET_NAME test_log_gui)

elseif(BUILD_MODE STREQUAL "LIB")
    # -----------------------------------------------------------------------
    # pybind11: try vcpkg config first, else fetch from GitHub.
    # vcpkg's pybind11:x64-mingw-dynamic is unusable because its python3
    # dependency is marked unsupported on MinGW, so FetchContent is the
    # reliable path on Windows/MinGW.
    # -----------------------------------------------------------------------
    find_package(pybind11 CONFIG QUIET)
    if(NOT pybind11_FOUND)
        include(FetchContent)
        set(PYBIND11_VERSION 2.13.6)
        FetchContent_Declare(
            pybind11
            URL https://github.com/pybind/pybind11/archive/refs/tags/v${PYBIND11_VERSION}.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP OFF
        )
        # Let pybind11 locate the interpreter/library itself.
        set(PYBIND11_FINDPYTHON ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(pybind11)
    endif()

    # Locate Python explicitly so pybind11 does not rely on vcpkg's python3.
    find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)

    # Info used in stub generator
    file(WRITE "${CMAKE_BINARY_DIR}/python_interpreter.txt"
     "${Python_EXECUTABLE}\n")

    pybind11_add_module(logger_module
        python/bindings.cpp
        src/log_queue.cpp
        src/application.cpp
    )
    target_include_directories(logger_module PRIVATE "${APP_INCLUDE_DIR}")
    target_link_libraries(logger_module PRIVATE spdlog::spdlog)
    set(TARGET_NAME logger_module)
endif()

# ---------------------------------------------------------------------------
# Windows-only runtime deployment (vcpkg DLLs + MinGW runtime DLLs)
# ---------------------------------------------------------------------------
if(WIN32)
    set(_vcpkg_installed "${VCPKG_INSTALLED_DIR}")
    if(NOT _vcpkg_installed AND DEFINED _VCPKG_INSTALLED_DIR)
        set(_vcpkg_installed "${_VCPKG_INSTALLED_DIR}")
    endif()
    if(NOT _vcpkg_installed AND DEFINED CMAKE_TOOLCHAIN_FILE)
        get_filename_component(_tc_dir "${CMAKE_TOOLCHAIN_FILE}" DIRECTORY)
        get_filename_component(_vcpkg_root "${_tc_dir}/../.." ABSOLUTE)
        if(EXISTS "${_vcpkg_root}/installed")
            set(_vcpkg_installed "${_vcpkg_root}/installed")
        endif()
    endif()

    if(_vcpkg_installed AND DEFINED VCPKG_TARGET_TRIPLET)
        set(_rel_bin "${_vcpkg_installed}/${VCPKG_TARGET_TRIPLET}/bin")
        set(_dbg_bin "${_vcpkg_installed}/${VCPKG_TARGET_TRIPLET}/debug/bin")
        set(_dll_dirs "")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            if(EXISTS "${_dbg_bin}")
                list(APPEND _dll_dirs "${_dbg_bin}")
            endif()
            if(EXISTS "${_rel_bin}")
                list(APPEND _dll_dirs "${_rel_bin}")
            endif()
        else()
            if(EXISTS "${_rel_bin}")
                list(APPEND _dll_dirs "${_rel_bin}")
            endif()
            if(EXISTS "${_dbg_bin}")
                list(APPEND _dll_dirs "${_dbg_bin}")
            endif()
        endif()

        set(_vcpkg_dlls "")
        foreach(_dir IN LISTS _dll_dirs)
            file(GLOB _found "${_dir}/*.dll")
            list(APPEND _vcpkg_dlls ${_found})
        endforeach()

        if(_vcpkg_dlls)
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_vcpkg_dlls}
                $<TARGET_FILE_DIR:${TARGET_NAME}>
                COMMENT "Copying vcpkg runtime DLLs (${CMAKE_BUILD_TYPE}) next to ${TARGET_NAME}"
            )
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# MinGW-specific runtime DLLs (only when building with MinGW, not MSVC)
# ---------------------------------------------------------------------------
if(MINGW)
    get_filename_component(_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(_mingw_runtime_dlls
        "${_mingw_bin}/libgcc_s_seh-1.dll"
        "${_mingw_bin}/libstdc++-6.dll"
        "${_mingw_bin}/libwinpthread-1.dll"
    )
    set(_existing_mingw_dlls "")
    foreach(_dll IN LISTS _mingw_runtime_dlls)
        if(EXISTS "${_dll}")
            list(APPEND _existing_mingw_dlls "${_dll}")
        endif()
    endforeach()

    if(_existing_mingw_dlls)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${_existing_mingw_dlls}
            $<TARGET_FILE_DIR:${TARGET_NAME}>
            COMMENT "Copying MinGW runtime DLLs next to ${TARGET_NAME}"
        )
    endif()
endif()