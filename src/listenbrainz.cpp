//
//  listenbrainz.cpp
//  foo_scrobbler_mac
//
//  (c) 2025-2026 by Konstantinos Kyriakopoulos
//

#include "listenbrainz.h"
#include "listenbrainz_client.h"
#include "settings.h"
#include "util.h"
#include "scrobble_pipeline.h"
#include "debug.h"

#include <foobar2000/SDK/foobar2000.h>
#include <foobar2000/SDK/threadPool.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <memory>

static cfg_string cfgListenBrainzToken("ListenBrainzToken", "");
static cfg_string cfgListenBrainzUsername("ListenBrainzUsername", "");
static cfg_string cfgListenBrainzQueueOwner("ListenBrainzQueueOwner", "");
static cfg_string cfgListenBrainzPendingScrobbles("ListenBrainzPendingScrobbles", "");
static cfg_int cfgListenBrainzDailyBudget("ListenBrainzDailyBudget", 0);
static cfg_int cfgListenBrainzScrobblesToday("ListenBrainzScrobblesToday", 0);
static cfg_int cfgListenBrainzDayStamp("ListenBrainzDayStamp", 0);

static std::atomic<ListenBrainzFlow> flow{ListenBrainzFlow::Idle};
static ListenBrainzClient client;
static std::unique_ptr<ScrobblePipeline> pipeline;

bool listenbrainzIsAuthenticated()
{
    return !cfgListenBrainzToken.get().is_empty();
}

std::string listenbrainzToken()
{
    return cfgListenBrainzToken.get().c_str();
}

std::string listenbrainzUsername()
{
    return cfgListenBrainzUsername.get().c_str();
}

std::size_t listenbrainzPendingCount()
{
    ScrobblePipeline* scrobbler = listenbrainzScrobbler();
    return scrobbler ? scrobbler->pendingCount() : 0;
}

ListenBrainzFlow listenbrainzFlow()
{
    return flow.load();
}

ScrobblePipeline* listenbrainzScrobbler()
{
    if (!pipeline && client.hasAccount() && !core_api::is_shutting_down())
        pipeline = std::make_unique<ScrobblePipeline>(
            client, ScrobbleQueue::Store{cfgListenBrainzPendingScrobbles, cfgListenBrainzDailyBudget,
                                         cfgListenBrainzScrobblesToday, cfgListenBrainzDayStamp});
    return pipeline.get();
}

static void finishAuthentication(const std::string& token, const std::string& user)
{
    if (core_api::is_shutting_down())
        return;

    cfgListenBrainzToken.set(token.c_str());
    cfgListenBrainzUsername.set(user.c_str());
    flow.store(ListenBrainzFlow::Idle);
    FS_INFO("ListenBrainz authentication complete. User: " << user.c_str());
    scrobblingSetPaused(ScrobbleService::ListenBrainz, false);

    ScrobblePipeline* scrobbler = listenbrainzScrobbler();
    const pfc::string8 owner = cfgListenBrainzQueueOwner.get();
    if (!owner.is_empty() && user != owner.c_str())
        scrobbler->clearQueue();
    cfgListenBrainzQueueOwner.set(user.c_str());

    scrobbler->onAuthenticationRecovered();
    scrobbler->retryAsync();
}

void listenbrainzAuthenticate(std::string token)
{
    if (flow.load() == ListenBrainzFlow::Checking)
        return;

    token.erase(std::remove_if(token.begin(), token.end(), [](unsigned char c) { return std::isspace(c); }),
                token.end());
    if (token.empty())
    {
        flow.store(ListenBrainzFlow::AwaitingToken);
        fb2k::inWorkerThread([] { foo_scrobbler::util::openBrowserUrl("https://listenbrainz.org/settings/"); });
        return;
    }

    flow.store(ListenBrainzFlow::Checking);
    fb2k::inWorkerThread(
        [token]
        {
            std::string user;
            switch (listenbrainzValidateToken(token, user, fb2k::mainAborter()))
            {
            case ListenBrainzTokenCheck::Valid:
                fb2k::inMainThread([token, user] { finishAuthentication(token, user); });
                break;
            case ListenBrainzTokenCheck::Invalid:
                flow.store(ListenBrainzFlow::Rejected);
                break;
            case ListenBrainzTokenCheck::Failed:
                flow.store(ListenBrainzFlow::Failed);
                break;
            }
        });
}

void listenbrainzClearAuthentication(ListenBrainzFlow next)
{
    FS_DEBUG("ListenBrainz clearing cfg state.");

    const pfc::string8 user = cfgListenBrainzUsername.get();
    cfgListenBrainzToken.set("");
    if (next == ListenBrainzFlow::Cleared)
        cfgListenBrainzUsername.set("");
    flow.store(next);

    FS_INFO("ListenBrainz now authenticated=" << (listenbrainzIsAuthenticated() ? 1 : 0) << ", user='" << user << "'");
}

namespace
{
class ListenBrainzInitQuit : public initquit
{
  public:
    void on_quit() override
    {
        if (pipeline)
            pipeline->shutdown();
    }
};

initquit_factory_t<ListenBrainzInitQuit> listenbrainzInitQuitFactory;
} // namespace
