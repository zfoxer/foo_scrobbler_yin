//
//  fooscrobblerplugin.cpp
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#include "fooscrobblerplugin.h"

#include "fooscrobblersettingspage.h"
#include "fooscrobblerstatswindow.h"

#include "foobar_shim.h"

#include "debug.h"
#include "lastfm_core.h"
#include "version.h"

#include <core/coresettings.h>
#include <core/player/playercontroller.h>
#include <gui/guiconstants.h>
#include <utils/actions/actioncontainer.h>
#include <utils/actions/actionmanager.h>

#include <QAction>
#include <QMenu>
#include <core/track.h>
#include <utils/settings/settingsmanager.h>

namespace FooScrobbler
{
void FooScrobblerPlugin::initialise(const Fooyin::CorePluginContext& context)
{
    m_playerController = context.playerController;
    m_settings = context.settingsManager;

    shim::bindSettings(m_settings);
    shim::bindPlayer(m_playerController);

    m_settings->subscribe<Fooyin::Settings::Core::Shutdown>(this, [] { shim::setShuttingDown(true); });

    QObject::connect(m_playerController, &Fooyin::PlayerController::currentTrackChanged, this,
                     &FooScrobblerPlugin::handleTrackChanged);
    QObject::connect(m_playerController, &Fooyin::PlayerController::positionMoved, this,
                     &FooScrobblerPlugin::handleSeek);
    QObject::connect(m_playerController, &Fooyin::PlayerController::currentTrackUpdated, this,
                     &FooScrobblerPlugin::handleTrackUpdated);
    QObject::connect(m_playerController, &Fooyin::PlayerController::positionChangedSeconds, this,
                     &FooScrobblerPlugin::handlePosition);
    QObject::connect(m_playerController, &Fooyin::PlayerController::trackChangeRequested, this,
                     [this] { m_trackChangePending = true; });

    QObject::connect(m_playerController, &Fooyin::PlayerController::playStateChanged, this,
                     &FooScrobblerPlugin::handlePlayState);

    qCInfo(fooScrobblerLog) << "bridged" << shim::playCallbacks().size() << "playback callback(s)";

    syncLogLevelFromPrefs();

    console::formatter banner;
    banner << FOOSCROBBLER_NAME << " " << FOOSCROBBLER_VERSION;

    for (auto* handler : shim::initQuitHandlers())
    {
        handler->on_init();
    }
}

void FooScrobblerPlugin::initialise(const Fooyin::GuiPluginContext& context)
{
    m_actionManager = context.actionManager;
    buildMenu();

    m_settingsPage = new FooScrobblerSettingsPage(m_settings, this);
}

void FooScrobblerPlugin::buildMenu()
{
    auto* playback = m_actionManager->actionContainer(Fooyin::Constants::Menus::Playback);
    if (!playback)
    {
        qCWarning(fooScrobblerLog) << "playback menu unavailable; menu not installed";
        return;
    }

    auto* container = m_actionManager->createMenu("Fooyin.Menu.Playback.FooScrobbler");
    container->menu()->setTitle(QStringLiteral("Scrobbling"));
    playback->addMenu(container);

    for (auto* commands : shim::mainMenus())
    {
        const t_uint32 count = commands->get_command_count();
        for (t_uint32 i{0}; i < count; ++i)
        {
            pfc::string8 name;
            commands->get_name(i, name);

            auto* action = new QAction(QString::fromUtf8(name.c_str()), this);
            QObject::connect(action, &QAction::triggered, this, [commands, i] { commands->execute(i, {}); });
            container->addAction(action);
        }

        auto refresh = [commands, container]
        {
            const auto actions = container->menu()->actions();
            const t_uint32 total = commands->get_command_count();

            bool anyVisible{false};
            for (t_uint32 i{0}; i < total && i < static_cast<t_uint32>(actions.size()); ++i)
            {
                pfc::string8 text;
                uint32_t flags{0};
                const bool visible = commands->get_display(i, text, flags);
                if (visible)
                {
                    actions[static_cast<int>(i)]->setText(QString::fromUtf8(text.c_str()));
                    actions[static_cast<int>(i)]->setEnabled((flags & mainmenu_commands::flag_disabled) == 0);
                    anyVisible = true;
                }
                actions[static_cast<int>(i)]->setVisible(visible);
            }

            container->menu()->menuAction()->setVisible(anyVisible);
        };

        QObject::connect(playback->menu(), &QMenu::aboutToShow, this, refresh);
        QObject::connect(container->menu(), &QMenu::aboutToShow, this, refresh);
        refresh();
    }

    qCInfo(fooScrobblerLog) << "installed Scrobbling menu from" << shim::mainMenus().size() << "command set(s)";
}

void FooScrobblerPlugin::shutdown()
{
    shim::setShuttingDown(true);

    destroyStatsWindow();

    LastfmCore::instance().scrobbler().shutdown();

    for (auto* handler : shim::initQuitHandlers())
    {
        handler->on_quit();
    }

    shim::flushSettings();

    qCInfo(fooScrobblerLog) << "Foo Scrobbler shutting down";
}

void FooScrobblerPlugin::handleTrackChanged(const Fooyin::Track& track)
{
    m_trackChangePending = false;

    m_currentHandle = metadb_handle_ptr{std::make_shared<metadb_handle>(track)};

    for (auto* callback : shim::playCallbacks())
    {
        callback->on_playback_new_track(m_currentHandle);
    }
}

void FooScrobblerPlugin::handleTrackUpdated(const Fooyin::Track& track)
{
    m_currentHandle = metadb_handle_ptr{std::make_shared<metadb_handle>(track)};

    const QString path = track.filepath();
    if (path.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
        path.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive))
    {
        file_info_impl info;
        m_currentHandle->get_info(info);

        for (auto* callback : shim::playCallbacks())
        {
            callback->on_playback_dynamic_info_track(info);
        }
        return;
    }

    for (auto* callback : shim::playCallbacks())
    {
        callback->on_playback_edited(m_currentHandle);
    }
}

void FooScrobblerPlugin::handleSeek(uint64_t ms)
{
    const double seconds = static_cast<double>(ms) / 1000.0;
    for (auto* callback : shim::playCallbacks())
    {
        callback->on_playback_seek(seconds);
    }
}

void FooScrobblerPlugin::handlePosition(uint64_t seconds)
{
    for (auto* callback : shim::playCallbacks())
    {
        callback->on_playback_time(static_cast<double>(seconds));
    }
}

void FooScrobblerPlugin::handlePlayState(Fooyin::Player::PlayState state, Fooyin::Player::PlayState previous)
{
    const auto& callbacks = shim::playCallbacks();

    switch (state)
    {
    case Fooyin::Player::PlayState::Playing:
        if (previous == Fooyin::Player::PlayState::Paused)
        {
            if (m_trackChangePending)
            {
                m_trackChangePending = false;
                break;
            }

            for (auto* callback : callbacks)
            {
                callback->on_playback_pause(false);
            }
        }
        break;
    case Fooyin::Player::PlayState::Paused:
        for (auto* callback : callbacks)
        {
            callback->on_playback_pause(true);
        }
        break;
    case Fooyin::Player::PlayState::Stopped:
        if (m_settings->value<Fooyin::Settings::Core::Shutdown>())
        {
            shim::setShuttingDown(true);
        }

        for (auto* callback : callbacks)
        {
            callback->on_playback_stop(play_control::stop_reason_user);
        }
        m_currentHandle.release();
        break;
    }
}
} // namespace FooScrobbler
