//
//  scrobbling_menu.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "scrobbling_menu.h"
#include "lastfm_state.h"
#include "settings.h"
#include "lastfm_stats.h"
#include "scrobbling.h"

#include <foobar2000/SDK/foobar2000.h>

static constexpr const char* kScrobblingMenuGroup = "LastfmMenu";
static constexpr const char* kScrobblingSuspend = "Suspend";
static constexpr const char* kLastfmStats = "Statistics";

namespace
{

static bool playbackMenuVisible()
{
    return foo_scrobbler::settings::showPlaybackMenu() && scrobblingAnyAuthenticated();
}

class ScrobblingMenuGroup : public mainmenu_group_popup_v2
{
  public:
    const char* get_id() override
    {
        return kScrobblingMenuGroup;
    }
    const char* get_parent() override
    {
        return mainmenu_groups::playback;
    }
    t_uint32 get_sort_priority() override
    {
        return mainmenu_commands::sort_priority_dontcare;
    }
    void get_display_string(pfc::string_base& out) override
    {
        out = "Scrobbling";
    }
    bool popup_condition() override
    {
        return playbackMenuVisible();
    }
};

FB2K_SERVICE_FACTORY(ScrobblingMenuGroup);
} // namespace

t_uint32 ScrobblingMenu::get_command_count()
{
    return CMD_COUNT;
}

const char* ScrobblingMenu::get_command(t_uint32 index)
{
    switch (index)
    {
    case CMD_SUSPEND:
        return kScrobblingSuspend;
    case CMD_STATS:
        return kLastfmStats;
    default:
        uBugCheck();
    }
}

void ScrobblingMenu::get_name(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_SUSPEND:
        out = scrobblingIsPaused() ? "Resume scrobbling" : "Pause scrobbling";
        break;
    case CMD_STATS:
        out = "Last.fm Statistics";
        break;
    default:
        uBugCheck();
    }
}

bool ScrobblingMenu::get_description(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_SUSPEND:
        out = "Pause scrobbling to all services.";
        return true;
    case CMD_STATS:
        out = "Show Last.fm statistics.";
        return true;
    default:
        return false;
    }
}

const char* ScrobblingMenu::get_parent()
{
    return kScrobblingMenuGroup;
}

t_uint32 ScrobblingMenu::get_sort_priority()
{
    return sort_priority_dontcare;
}

bool ScrobblingMenu::get_display(t_uint32 index, pfc::string_base& text, uint32_t& flags)
{
    flags = 0;
    if (!playbackMenuVisible())
        return false;

    get_name(index, text);
    if (index == CMD_STATS && !lastfmIsAuthenticated())
        flags = flag_disabled;
    return true;
}

void ScrobblingMenu::execute(t_uint32 index, ctx_t)
{
    switch (index)
    {
    case CMD_SUSPEND:
    {
        if (scrobblingIsPaused())
        {
            scrobblingResume();

            // The tracker notices the resume on its next playback tick and re-sends
            // Now Playing for the current track (NP-only path).

            // Do NOT retryAsync() here.
            // Queue will be retried on natural boundaries (next track -> onNowPlaying, stop -> retryAsync, etc).
        }
        else
        {
            scrobblingPause();
        }
        break;
    }
    case CMD_STATS:
        lastfmShowStatsWindow();
        break;

    default:
        uBugCheck();
    }
}

static mainmenu_commands_factory_t<ScrobblingMenu> scrobblingMenuFactory;
