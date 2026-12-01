//
//  lastfm_menu.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "lastfm_menu.h"
#include "lastfm_state.h"
#include "lastfm_settings.h"

#include <foobar2000/SDK/foobar2000.h>

static constexpr const char* kLastfmMenuGroup = "LastfmMenu";
static constexpr const char* kLastfmSuspend = "Suspend";

namespace
{

static bool playbackMenuVisible()
{
    return lastfm::settings::showPlaybackMenu() && lastfmIsAuthenticated();
}

class LastfmMenuGroup : public mainmenu_group_popup_v2
{
  public:
    const char* get_id() override
    {
        return kLastfmMenuGroup;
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
        out = "Last.fm";
    }
    bool popup_condition() override
    {
        return playbackMenuVisible();
    }
};

FB2K_SERVICE_FACTORY(LastfmMenuGroup);
} // namespace

t_uint32 LastfmMenu::get_command_count()
{
    return CMD_COUNT;
}

const char* LastfmMenu::get_command(t_uint32 index)
{
    switch (index)
    {
    case CMD_SUSPEND:
        return kLastfmSuspend;
    default:
        uBugCheck();
    }
}

void LastfmMenu::get_name(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_SUSPEND:
        out = lastfmIsSuspended() ? "Resume scrobbling" : "Pause scrobbling";
        break;
    default:
        uBugCheck();
    }
}

bool LastfmMenu::get_description(t_uint32 index, pfc::string_base& out)
{
    switch (index)
    {
    case CMD_SUSPEND:
        out = "Suspend user from scrobbling.";
        return true;
    default:
        return false;
    }
}

const char* LastfmMenu::get_parent()
{
    return kLastfmMenuGroup;
}

t_uint32 LastfmMenu::get_sort_priority()
{
    return sort_priority_dontcare;
}

bool LastfmMenu::get_display(t_uint32 index, pfc::string_base& text, uint32_t& flags)
{
    flags = 0;
    if (index != CMD_SUSPEND || !playbackMenuVisible())
        return false;

    get_name(index, text);
    return true;
}

void LastfmMenu::execute(t_uint32 index, ctx_t)
{
    switch (index)
    {
    case CMD_SUSPEND:
    {
        if (lastfmIsSuspended())
        {
            lastfmClearSuspension();

            // The tracker notices the resume on its next playback tick and re-sends
            // Now Playing for the current track (NP-only path).

            // Do NOT retryAsync() here.
            // Queue will be retried on natural boundaries (next track -> onNowPlaying, stop -> retryAsync, etc).
        }
        else
        {
            lastfmSuspendCurrentUser();
        }
        break;
    }

    default:
        uBugCheck();
    }
}

static mainmenu_commands_factory_t<LastfmMenu> lastfmMenuFactory;
