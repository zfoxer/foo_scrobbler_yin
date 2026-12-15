//
//  lastfm_core.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "lastfm_core.h"

static cfg_string cfgLastfmPendingScrobbles("PendingScrobbles", "");

static cfg_int cfgLastfmDailyBudget("DailyBudget",
                                    900 // default to revise if needed
);

static cfg_int cfgLastfmScrobblesToday("ScrobblesToday", 0);

static cfg_int cfgLastfmDayStamp("DayStamp", 0);

LastfmCore& LastfmCore::instance()
{
    static LastfmCore g;
    return g;
}

LastfmCore::LastfmCore()
    : m_client(), m_scrobbler(m_client, {cfgLastfmPendingScrobbles, cfgLastfmDailyBudget, cfgLastfmScrobblesToday,
                                         cfgLastfmDayStamp}),
      m_authenticator(m_client, m_scrobbler) // LastfmClient implements ILastfmAuthApi
{
}
