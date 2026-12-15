//
//  lastfm_state.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "lastfm_state.h"
#include "debug.h"

#include <foobar2000/SDK/foobar2000.h>

#include <mutex>

static cfg_string cfgLastfmQueueOwner("QueueOwnerUsername", "");
static cfg_bool cfgLastfmAuthenticated("Authenticated", false);
static cfg_string cfgLastfmUsername("Username", "");
static cfg_string cfgLastfmSessionKey("SessionKey", "");

static std::mutex authMutex;

LastfmAuthState lastfmGetAuthState()
{
    std::lock_guard<std::mutex> lock(authMutex);
    LastfmAuthState state;
    state.isAuthenticated = cfgLastfmAuthenticated.get();
    state.username = cfgLastfmUsername.get();
    state.sessionKey = cfgLastfmSessionKey.get();
    return state;
}

void lastfmSetAuthState(const LastfmAuthState& state)
{
    std::lock_guard<std::mutex> lock(authMutex);
    cfgLastfmAuthenticated.set(state.isAuthenticated);
    cfgLastfmUsername.set(state.username.c_str());
    cfgLastfmSessionKey.set(state.sessionKey.c_str());
}

bool lastfmIsAuthenticated()
{
    std::lock_guard<std::mutex> lock(authMutex);
    return cfgLastfmAuthenticated.get();
}

void lastfmClearAuthentication()
{
    FS_DEBUG("Last.fm clearing cfg state.");

    pfc::string8 user;
    {
        std::lock_guard<std::mutex> lock(authMutex);
        user = cfgLastfmUsername.get();
        cfgLastfmAuthenticated.set(false);
        cfgLastfmUsername.set("");
        cfgLastfmSessionKey.set("");
    }

    pfc::string_formatter f;
    f << "Last.fm now authenticated=" << (lastfmIsAuthenticated() ? 1 : 0) << ", user='" << user << "'";
    FS_INFO(f.c_str());
}

pfc::string8 lastfmGetQueueOwnerUsername()
{
    std::lock_guard<std::mutex> lock(authMutex);
    return cfgLastfmQueueOwner.get();
}

void lastfmSetQueueOwnerUsername(const char* username)
{
    std::lock_guard<std::mutex> lock(authMutex);
    cfgLastfmQueueOwner.set(username ? username : "");
}

void lastfmClearQueueOwnerUsername()
{
    std::lock_guard<std::mutex> lock(authMutex);
    cfgLastfmQueueOwner.set("");
}
