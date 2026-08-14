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
static cfg_bool cfgLastfmSuspended("Suspended", false);

static std::mutex authMutex;

LastfmAuthState lastfmGetAuthState()
{
    std::lock_guard<std::mutex> lock(authMutex);
    LastfmAuthState state;
    state.isAuthenticated = cfgLastfmAuthenticated.get();
    state.username = cfgLastfmUsername.get();
    state.sessionKey = cfgLastfmSessionKey.get();
    state.isSuspended = cfgLastfmSuspended.get();
    return state;
}

void lastfmSetAuthState(const LastfmAuthState& state)
{
    std::lock_guard<std::mutex> lock(authMutex);
    cfgLastfmAuthenticated.set(state.isAuthenticated);
    cfgLastfmUsername.set(state.username.c_str());
    cfgLastfmSessionKey.set(state.sessionKey.c_str());
    if (state.isAuthenticated)
        cfgLastfmSuspended.set(false);
}

bool lastfmIsAuthenticated()
{
    std::lock_guard<std::mutex> lock(authMutex);
    return cfgLastfmAuthenticated.get();
}

bool lastfmIsSuspended()
{
    std::lock_guard<std::mutex> lock(authMutex);
    return cfgLastfmSuspended.get();
}

void lastfmClearAuthentication()
{
    LFM_DEBUG("Clearing cfg state.");

    pfc::string8 user;
    {
        std::lock_guard<std::mutex> lock(authMutex);
        user = cfgLastfmUsername.get();
        cfgLastfmAuthenticated.set(false);
        cfgLastfmUsername.set("");
        cfgLastfmSessionKey.set("");
        cfgLastfmSuspended.set(false);
    }

    pfc::string_formatter f;
    f << "Now authenticated=" << (lastfmIsAuthenticated() ? 1 : 0) << ", user='" << user << "'";
    LFM_INFO(f.c_str());
}

void lastfmClearSuspension()
{
    LFM_DEBUG("Clearing suspend state.");

    pfc::string8 user;
    {
        std::lock_guard<std::mutex> lock(authMutex);
        cfgLastfmSuspended.set(false);
        user = cfgLastfmUsername.get();
    }

    pfc::string_formatter f;
    f << "Suspended=" << (lastfmIsSuspended() ? "yes" : "no") << ", user='" << user << "'";
    LFM_INFO(f.c_str());
}

void lastfmSuspendCurrentUser()
{
    LFM_DEBUG("Suspending current user.");

    pfc::string8 user;
    {
        std::lock_guard<std::mutex> lock(authMutex);
        cfgLastfmSuspended.set(true);
        user = cfgLastfmUsername.get();
    }

    pfc::string_formatter f;
    f << "Suspended=" << (lastfmIsSuspended() ? "yes" : "no") << ", user='" << user << "'";
    LFM_INFO(f.c_str());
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
