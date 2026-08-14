//
//  fooscrobblersettingspage.h
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#pragma once

#include <utils/settings/settingspage.h>

namespace Fooyin
{
class SettingsManager;
} // namespace Fooyin

namespace FooScrobbler
{
/*!
 * Settings → Integrations → Foo Scrobbler.
 */
class FooScrobblerSettingsPage : public Fooyin::SettingsPage
{
    Q_OBJECT

  public:
    explicit FooScrobblerSettingsPage(Fooyin::SettingsManager* settings, QObject* parent = nullptr);
};
} // namespace FooScrobbler
