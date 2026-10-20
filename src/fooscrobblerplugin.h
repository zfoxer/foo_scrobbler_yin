//
//  fooscrobblerplugin.h
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#pragma once

#include "foobar_shim.h"

#include <core/player/playerdefs.h>
#include <core/plugins/coreplugin.h>
#include <core/plugins/plugin.h>
#include <gui/plugins/guiplugin.h>

#include <QObject>

#include <memory>

namespace Fooyin
{
class ActionManager;
class PlayerController;
class SettingsManager;
class Track;
} // namespace Fooyin

namespace FooScrobbler
{
class FooScrobblerSettingsPage;

class FooScrobblerPlugin : public QObject, public Fooyin::Plugin, public Fooyin::CorePlugin, public Fooyin::GuiPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.fooyin.fooyin.plugin/1.0" FILE "foo_scrobbler_yin.json")
    Q_INTERFACES(Fooyin::Plugin Fooyin::CorePlugin Fooyin::GuiPlugin)

  public:
    void initialise(const Fooyin::CorePluginContext& context) override;
    void initialise(const Fooyin::GuiPluginContext& context) override;
    void shutdown() override;

  private:
    void handleTrackChanged(const Fooyin::Track& track);
    void handleTrackUpdated(const Fooyin::Track& track);
    void handleSeek(uint64_t ms);
    void handlePosition(uint64_t seconds);
    void handlePlayState(Fooyin::Player::PlayState state, Fooyin::Player::PlayState previous);

    void buildMenu();

    FooScrobblerSettingsPage* m_settingsPage{nullptr};

    metadb_handle_ptr m_currentHandle;
    bool m_trackChangePending{false};
    Fooyin::ActionManager* m_actionManager{nullptr};
    Fooyin::PlayerController* m_playerController{nullptr};
    Fooyin::SettingsManager* m_settings{nullptr};
};
} // namespace FooScrobbler
