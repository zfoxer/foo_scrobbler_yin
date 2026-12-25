//
//  scrobbling_menu.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "scrobbling_menu.h"
#include "settings.h"
#include "lastfm_stats.h"
#include "listenbrainz_stats.h"
#include "scrobbling.h"

#include <foobar2000/SDK/foobar2000.h>

static constexpr const char* kScrobblingMenuGroup = "LastfmMenu";
static constexpr const char* kLastfmSuspend = "Suspend";
static constexpr const char* kListenBrainzSuspend = "ListenBrainzSuspend";
static constexpr const char* kLastfmStats = "Statistics";
static constexpr const char* kListenBrainzStats = "ListenBrainzStatistics";

namespace
{

static bool playbackMenuVisible()
{
    return foo_scrobbler::settings::showPlaybackMenu() && scrobblingAnyAuthenticated();
}

static ScrobbleStats& statsFor(t_uint32 index)
{
    return index == ScrobblingMenu::CMD_LASTFM_SUSPEND || index == ScrobblingMenu::CMD_LASTFM_STATS
               ? lastfmStats()
               : listenbrainzStats();
}

static ScrobbleService serviceFor(t_uint32 index)
{
    return index == ScrobblingMenu::CMD_LASTFM_SUSPEND ? ScrobbleService::Lastfm : ScrobbleService::ListenBrainz;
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
    case CMD_LASTFM_SUSPEND:
        return kLastfmSuspend;
    case CMD_LISTENBRAINZ_SUSPEND:
        return kListenBrainzSuspend;
    case CMD_LASTFM_STATS:
        return kLastfmStats;
    case CMD_LISTENBRAINZ_STATS:
        return kListenBrainzStats;
    default:
        uBugCheck();
    }
}

void ScrobblingMenu::get_name(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_LASTFM_SUSPEND:
    case CMD_LISTENBRAINZ_SUSPEND:
        out = ((scrobblingIsPaused(serviceFor(index)) ? "Resume " : "Pause ") + statsFor(index).name + " scrobbling")
                  .c_str();
        break;
    case CMD_LASTFM_STATS:
    case CMD_LISTENBRAINZ_STATS:
        out = (statsFor(index).name + " Statistics").c_str();
        break;
    default:
        uBugCheck();
    }
}

bool ScrobblingMenu::get_description(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_LASTFM_SUSPEND:
    case CMD_LISTENBRAINZ_SUSPEND:
        out = ("Pause scrobbling to " + statsFor(index).name + ".").c_str();
        return true;
    case CMD_LASTFM_STATS:
    case CMD_LISTENBRAINZ_STATS:
        out = ("Show " + statsFor(index).name + " statistics.").c_str();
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
    if (!playbackMenuVisible() || statsFor(index).user().empty())
        return false;

    get_name(index, text);
    return true;
}

void ScrobblingMenu::execute(t_uint32 index, ctx_t)
{
    if (statsFor(index).user().empty())
        return;

    switch (index)
    {
    case CMD_LASTFM_SUSPEND:
    case CMD_LISTENBRAINZ_SUSPEND:
    {
        if (scrobblingIsPaused(serviceFor(index)))
        {
            scrobblingSetPaused(serviceFor(index), false);

            // The tracker notices the resume on its next playback tick and re-sends
            // Now Playing for the current track (NP-only path).

            // Do NOT retryAsync() here.
            // Queue will be retried on natural boundaries (next track -> onNowPlaying, stop -> retryAsync, etc).
        }
        else
        {
            scrobblingSetPaused(serviceFor(index), true);
        }
        break;
    }
    case CMD_LASTFM_STATS:
    case CMD_LISTENBRAINZ_STATS:
        showStatsWindow(statsFor(index));
        break;

    default:
        uBugCheck();
    }
}

static mainmenu_commands_factory_t<ScrobblingMenu> scrobblingMenuFactory;
