cmake_minimum_required(VERSION 3.21)

project(
    foo_scrobbler_yin
    VERSION 2.0.2
    DESCRIPTION "Foo Scrobbler for fooyin"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Fooyin QUIET)
if(NOT Fooyin_FOUND)
    message(FATAL_ERROR
        "fooyin's development files were not found.\n"
        "A normal fooyin install does not ship them: it must be built with INSTALL_HEADERS=ON.\n"
        "  cmake -B build -DCMAKE_INSTALL_PREFIX=$ENV{HOME}/.local -DINSTALL_HEADERS=ON\n"
        "  cmake --build build && cmake --install build\n"
        "Then point this build at the same prefix with -DCMAKE_PREFIX_PATH=$ENV{HOME}/.local"
    )
endif()
find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)

# fooyin_set_rpath() reads LIB_INSTALL_DIR, which the Fooyin package config does not set.
# The resulting path is wrong because FOOYIN_PLUGIN_INSTALL_DIR is absolute, so the RPATH is
# corrected on the target below.
if(NOT DEFINED LIB_INSTALL_DIR)
    set(LIB_INSTALL_DIR "lib/fooyin")
endif()

# ---- Compatibility shim ----
# Implements the foobar2000 API surface on top of fooyin. Linked into the plugin so config
# binding and logging are live at runtime.

add_library(foo_scrobbler_yin_shim STATIC src/shim/foobar_shim.cpp)

target_include_directories(foo_scrobbler_yin_shim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/shim)

target_link_libraries(foo_scrobbler_yin_shim PUBLIC Fooyin::Core Qt6::Core Qt6::Network Qt6::Widgets)

set_target_properties(foo_scrobbler_yin_shim PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---- The plugin ----

create_fooyin_plugin(
    foo_scrobbler_yin
    JSON_IN src/foo_scrobbler_yin.json.in
    DEPENDS Fooyin::Core
            Fooyin::Gui
            Qt6::Network
            foo_scrobbler_yin_shim
    SOURCES src/fooscrobblerplugin.cpp
            src/fooscrobblerplugin.h
            src/fooscrobblersettingspage.cpp
            src/fooscrobblersettingspage.h
)

# Plugins install to <prefix>/lib/fooyin/plugins; the libraries are one level up.
set_target_properties(foo_scrobbler_yin PROPERTIES INSTALL_RPATH "$ORIGIN/..")

target_include_directories(
    foo_scrobbler_yin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/shim ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(foo_scrobbler_yin PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/src/shim/foobar_shim.h)


target_link_libraries(foo_scrobbler_yin PRIVATE foo_scrobbler_yin_core)

# ---- Core sources ----
# The shim is force-included rather than #included from the sources themselves.

add_library(
    foo_scrobbler_yin_core OBJECT
    src/lastfm_worker.cpp
    src/lastfm_queue.cpp
    src/lastfm_web_api.cpp
    src/lastfm_client.cpp
    src/lastfm_util.cpp
    src/debug.cpp
    src/lastfm_core.cpp
    src/lastfm_state.cpp
    src/lastfm_auth.cpp
    src/lastfm_authenticator.cpp
    src/lastfm_tracker.cpp
    src/lastfm_settings.cpp
    src/lastfm_exclusion_filters.cpp
    src/lastfm_scrobbler.cpp
    src/lastfm_menu.cpp
)

# ---- Last.fm API credentials ----
# Read from the environment at configure time and written into a generated header. Nothing
# is cached, so the values never land in CMakeCache.txt. Sources include "lastfm_no.h" and
# call __key()/__sec(); this supplies both.

if(NOT DEFINED ENV{LASTFM_API_KEY} OR "$ENV{LASTFM_API_KEY}" STREQUAL "")
    message(FATAL_ERROR "LASTFM_API_KEY is not set. Configure with:\n"
                        "  LASTFM_API_KEY=... LASTFM_API_SECRET=... cmake -B build ..."
    )
endif()
if(NOT DEFINED ENV{LASTFM_API_SECRET} OR "$ENV{LASTFM_API_SECRET}" STREQUAL "")
    message(FATAL_ERROR "LASTFM_API_SECRET is not set.")
endif()

set(GENERATED_NO_HEADER "${CMAKE_BINARY_DIR}/generated/lastfm_no.h")

set(LASTFM_KEY_VALUE "$ENV{LASTFM_API_KEY}")
set(LASTFM_SECRET_VALUE "$ENV{LASTFM_API_SECRET}")

file(
    WRITE "${GENERATED_NO_HEADER}"
    "#pragma once\n"
    "\n"
    "// Generated at configure time from LASTFM_API_KEY / LASTFM_API_SECRET.\n"
    "// Not part of the source tree; never commit this file.\n"
    "\n"
    "#include <string>\n"
    "\n"
    "inline std::string __key()\n"
    "{\n"
    "    return \"${LASTFM_KEY_VALUE}\";\n"
    "}\n"
    "\n"
    "inline std::string __sec()\n"
    "{\n"
    "    return \"${LASTFM_SECRET_VALUE}\";\n"
    "}\n"
)

message(STATUS "Last.fm credentials: taken from the environment (not cached)")

target_include_directories(foo_scrobbler_yin_core PRIVATE "${CMAKE_BINARY_DIR}/generated")

target_include_directories(foo_scrobbler_yin_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/shim
                                                          ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(foo_scrobbler_yin_core PRIVATE Fooyin::Core Qt6::Core Qt6::Network Qt6::Widgets)

target_compile_options(foo_scrobbler_yin_core PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/src/shim/foobar_shim.h)

set_target_properties(foo_scrobbler_yin_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
