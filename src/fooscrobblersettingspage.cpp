//
//  fooscrobblersettingspage.cpp
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#include "fooscrobblersettingspage.h"

#include "debug.h"
#include "lastfm_core.h"
#include "settings.h"
#include "lastfm_state.h"
#include "lastfm_web_api.h"
#include "listenbrainz.h"

#include <utils/settings/settingsmanager.h>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <array>
#include <cctype>
#include <string>
#include <vector>

namespace FooScrobbler
{
namespace
{
constexpr int kContentWidth{620};
constexpr int kPopupWidth{260};

struct ExclusionTemplate
{
    const char* label;
    const char* field;
    bool contains;
    std::string (*getValue)();
    void (*setValue)(const std::string&);
};

// Exclusion templates. $stricmp for an exact match, $stristr for "contains"
// (already case-insensitive, so no $lower is needed).
const std::array<ExclusionTemplate, 3> kTemplates{{
    {"Genre is:", "%genre%", false, foo_scrobbler::settings::excludedGenreTemplateValueList,
     foo_scrobbler::settings::setExcludedGenreTemplateValueList},
    {"Path contains:", "$if2(%path%,) $if2(%foo_scrobbler_path%,)", true,
     foo_scrobbler::settings::excludedPathTemplateValueList, foo_scrobbler::settings::setExcludedPathTemplateValueList},
    {"Comment contains:", "%comment%", true, foo_scrobbler::settings::excludedCommentTemplateValueList,
     foo_scrobbler::settings::setExcludedCommentTemplateValueList},
}};

std::string trimCopy(const std::string& in)
{
    std::size_t b{0};
    while (b < in.size() && std::isspace(static_cast<unsigned char>(in[b])))
    {
        ++b;
    }

    std::size_t e{in.size()};
    while (e > b && std::isspace(static_cast<unsigned char>(in[e - 1])))
    {
        --e;
    }

    return (e > b) ? in.substr(b, e - b) : std::string{};
}

// FooScript string literals are double-quoted.
std::string scriptLiteral(const std::string& value)
{
    std::string out{"\""};
    for (const char c : value)
    {
        if (c == '"' || c == '\\')
        {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    out += "\"";
    return out;
}

std::string makeTemplateExpression(const ExclusionTemplate& t, const std::string& rawValues)
{
    std::vector<std::string> conditions;
    std::size_t start{0};
    while (start <= rawValues.size())
    {
        std::size_t end = rawValues.find(';', start);
        if (end == std::string::npos)
        {
            end = rawValues.size();
        }

        const std::string value = trimCopy(rawValues.substr(start, end - start));
        if (!value.empty())
        {
            conditions.push_back(t.contains ? "$stristr(" + std::string{t.field} + "," + scriptLiteral(value) + ")"
                                            : "$stricmp(" + std::string{t.field} + "," + scriptLiteral(value) + ")");
        }

        start = end + 1;
    }

    if (conditions.empty())
    {
        return {};
    }

    std::string predicate = conditions.front();
    if (conditions.size() > 1)
    {
        predicate = "$or(";
        for (std::size_t i{0}; i < conditions.size(); ++i)
        {
            predicate += (i ? "," : "") + conditions[i];
        }
        predicate += ")";
    }

    return "$if(" + predicate + ",1,)";
}

bool hasTemplateExpr(const std::string& text, const std::string& expr)
{
    return !expr.empty() && text.find(expr) != std::string::npos;
}

std::string removeTemplateExpr(std::string text, const std::string& expr)
{
    if (expr.empty())
    {
        return text;
    }

    for (std::size_t pos = text.find(expr); pos != std::string::npos; pos = text.find(expr, pos))
    {
        text.erase(pos, expr.size());
        if (pos < text.size() && text[pos] == ' ')
        {
            text.erase(pos, 1);
        }
        else if (pos > 0 && text[pos - 1] == ' ')
        {
            text.erase(pos - 1, 1);
        }
    }
    return trimCopy(text);
}

std::string appendTemplateExpr(std::string text, const std::string& expr)
{
    if (expr.empty() || hasTemplateExpr(text, expr))
    {
        return text;
    }
    text = trimCopy(text);
    text += text.empty() ? expr : " " + expr;
    return text;
}

QLabel* makeHeader(const QString& text, QWidget* parent)
{
    auto* header = new QLabel(text, parent);
    QFont font = header->font();
    font.setBold(true);
    header->setFont(font);
    return header;
}

QFormLayout* makeForm()
{
    auto* form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    return form;
}

QString toQt(const std::string& value)
{
    return QString::fromStdString(value);
}

QString authenticatedStatusText(const std::string& user, std::size_t pending)
{
    QString text = QObject::tr("Authenticated as %1.").arg(toQt(user));
    if (pending)
        text += QObject::tr(" %1 pending.").arg(pending);
    return text;
}

bool authFlowAwaitsCompletion(LastfmAuthenticator::FlowStatus status)
{
    return status == LastfmAuthenticator::FlowStatus::WaitingForBrowser ||
           status == LastfmAuthenticator::FlowStatus::NotGranted ||
           status == LastfmAuthenticator::FlowStatus::Expired ||
           status == LastfmAuthenticator::FlowStatus::CompletionFailed ||
           status == LastfmAuthenticator::FlowStatus::Completing;
}
} // namespace

class FooScrobblerSettingsPageWidget : public Fooyin::SettingsPageWidget
{
    Q_OBJECT

  public:
    FooScrobblerSettingsPageWidget();

    void load() override;
    void apply() override;
    void reset() override;

  private:
    QWidget* createServicesTab();
    QWidget* createScrobblingTab();
    QWidget* createTagsTab();
    QWidget* createExclusionsTab();

    void refreshAuthStatus();
    void onAuthButtonClicked();
    void onListenBrainzButtonClicked();
    QString authFlowStatusText(LastfmAuthenticator::FlowStatus status) const;
    QString listenbrainzFlowStatusText(ListenBrainzFlow flow) const;
    void refreshTemplateCheckboxStates();
    void refreshDynamicSourcesEnabledState();
    void applyTemplate(std::size_t index);

    QLabel* m_authStatus;
    QPushButton* m_authButton;
    QLabel* m_listenbrainzTokenLabel;
    QLineEdit* m_listenbrainzToken;
    QPushButton* m_listenbrainzButton;
    QLabel* m_listenbrainzStatus;
    QTimer* m_authTimer;

    // Scrobbling
    QCheckBox* m_disableNowPlaying;
    QCheckBox* m_onlyLibrary;
    QLabel* m_dynamicLabel;
    QComboBox* m_dynamicSources;
    QLabel* m_consoleLabel;
    QComboBox* m_consoleLevel;
    QCheckBox* m_showPlaybackMenu;

    // Tags
    QLineEdit* m_artistTf;
    QLineEdit* m_albumArtistTf;
    QLineEdit* m_titleTf;
    QLineEdit* m_albumTf;
    QLineEdit* m_mbidTf;
    QCheckBox* m_treatVariousArtists;

    // Exclusions
    QLineEdit* m_excludeArtists;
    QLineEdit* m_excludeTitles;
    QLineEdit* m_excludeAlbums;
    QLineEdit* m_excludeTf;
    std::array<QCheckBox*, 3> m_templateChecks{};
    std::array<QLineEdit*, 3> m_templateFields{};
};

FooScrobblerSettingsPageWidget::FooScrobblerSettingsPageWidget()
    : m_authStatus{new QLabel(this)}, m_authButton{new QPushButton(tr("Authenticate"), this)},
      m_listenbrainzTokenLabel{new QLabel(tr("User token:"), this)}, m_listenbrainzToken{new QLineEdit(this)},
      m_listenbrainzButton{new QPushButton(tr("Authenticate"), this)}, m_listenbrainzStatus{new QLabel(this)},
      m_authTimer{new QTimer(this)}, m_disableNowPlaying{new QCheckBox(tr("Disable Now Playing notifications"), this)},
      m_onlyLibrary{new QCheckBox(tr("Only scrobble from media library"), this)},
      m_dynamicLabel{new QLabel(tr("Use:"), this)}, m_dynamicSources{new QComboBox(this)},
      m_consoleLabel{new QLabel(tr("Log level:"), this)}, m_consoleLevel{new QComboBox(this)},
      m_showPlaybackMenu{new QCheckBox(tr("Show Scrobbling in the Playback menu"), this)},
      m_artistTf{new QLineEdit(this)}, m_albumArtistTf{new QLineEdit(this)}, m_titleTf{new QLineEdit(this)},
      m_albumTf{new QLineEdit(this)}, m_mbidTf{new QLineEdit(this)},
      m_treatVariousArtists{new QCheckBox(tr("Treat \"Various Artists\" as empty for album artist"), this)},
      m_excludeArtists{new QLineEdit(this)}, m_excludeTitles{new QLineEdit(this)}, m_excludeAlbums{new QLineEdit(this)},
      m_excludeTf{new QLineEdit(this)}
{
    auto* tabs = new QTabWidget(this);
    tabs->addTab(createServicesTab(), tr("Services"));
    tabs->addTab(createScrobblingTab(), tr("Scrobbling"));
    tabs->addTab(createTagsTab(), tr("Tags"));
    tabs->addTab(createExclusionsTab(), tr("Exclusions"));

    const int labelWidth = qMax(m_listenbrainzTokenLabel->sizeHint().width(),
                                qMax(m_consoleLabel->sizeHint().width(), m_dynamicLabel->sizeHint().width()));
    m_listenbrainzTokenLabel->setMinimumWidth(labelWidth);
    m_consoleLabel->setMinimumWidth(labelWidth);
    m_dynamicLabel->setMinimumWidth(labelWidth);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(tabs);

    QObject::connect(m_onlyLibrary, &QCheckBox::toggled, this,
                     [this](bool /*checked*/) { refreshDynamicSourcesEnabledState(); });

    QObject::connect(m_authButton, &QPushButton::clicked, this, &FooScrobblerSettingsPageWidget::onAuthButtonClicked);
    QObject::connect(m_listenbrainzButton, &QPushButton::clicked, this,
                     &FooScrobblerSettingsPageWidget::onListenBrainzButtonClicked);

    m_authTimer->setInterval(1000);
    QObject::connect(m_authTimer, &QTimer::timeout, this, &FooScrobblerSettingsPageWidget::refreshAuthStatus);
    m_authTimer->start();
}

QWidget* FooScrobblerSettingsPageWidget::createServicesTab()
{
    auto* tab = new QWidget(this);
    tab->setMaximumWidth(kContentWidth);
    auto* layout = new QVBoxLayout(tab);

    layout->addWidget(makeHeader(tr("Last.fm"), tab));
    layout->addWidget(m_authButton, 0, Qt::AlignLeft);
    auto* statusForm = makeForm();
    statusForm->addRow(tr("Status:"), m_authStatus);
    layout->addLayout(statusForm);

    layout->addWidget(makeHeader(tr("ListenBrainz"), tab));
    m_listenbrainzToken->setEchoMode(QLineEdit::Password);
    auto* tokenForm = makeForm();
    tokenForm->addRow(m_listenbrainzTokenLabel, m_listenbrainzToken);
    layout->addLayout(tokenForm);
    layout->addWidget(m_listenbrainzButton, 0, Qt::AlignLeft);
    auto* listenbrainzStatusForm = makeForm();
    listenbrainzStatusForm->addRow(tr("Status:"), m_listenbrainzStatus);
    layout->addLayout(listenbrainzStatusForm);

    layout->addStretch();
    return tab;
}

QWidget* FooScrobblerSettingsPageWidget::createScrobblingTab()
{
    auto* tab = new QWidget(this);
    tab->setMaximumWidth(kContentWidth);
    auto* layout = new QVBoxLayout(tab);

    layout->addWidget(makeHeader(tr("Submission Behavior"), tab));
    layout->addWidget(m_disableNowPlaying);
    layout->addWidget(m_onlyLibrary);

    layout->addWidget(makeHeader(tr("Dynamic Sources"), tab));
    m_dynamicSources->addItem(tr("No dynamic sources"));
    m_dynamicSources->addItem(tr("Only Now Playing"));
    m_dynamicSources->addItem(tr("Now Playing and scrobbling"));
    m_dynamicSources->setMinimumWidth(kPopupWidth);

    auto* form = makeForm();
    form->addRow(m_dynamicLabel, m_dynamicSources);
    layout->addLayout(form);

    layout->addWidget(makeHeader(tr("Console"), tab));
    m_consoleLevel->addItem(tr("None"));
    m_consoleLevel->addItem(tr("Basic"));
    m_consoleLevel->addItem(tr("Debug"));
    m_consoleLevel->setMinimumWidth(kPopupWidth);
    auto* consoleForm = makeForm();
    consoleForm->addRow(m_consoleLabel, m_consoleLevel);
    layout->addLayout(consoleForm);

    layout->addWidget(makeHeader(tr("Playback Menu"), tab));
    layout->addWidget(m_showPlaybackMenu);

    layout->addStretch();
    return tab;
}

QWidget* FooScrobblerSettingsPageWidget::createTagsTab()
{
    auto* tab = new QWidget(this);
    tab->setMaximumWidth(kContentWidth);
    auto* layout = new QVBoxLayout(tab);

    layout->addWidget(makeHeader(tr("Tag Formatting"), tab));

    auto* form = makeForm();
    form->addRow(tr("Artist:"), m_artistTf);
    form->addRow(tr("Album artist:"), m_albumArtistTf);
    form->addRow(tr("Title:"), m_titleTf);
    form->addRow(tr("Album:"), m_albumTf);
    form->addRow(tr("MusicBrainz track ID:"), m_mbidTf);
    layout->addLayout(form);

    layout->addWidget(m_treatVariousArtists);
    layout->addStretch();
    return tab;
}

QWidget* FooScrobblerSettingsPageWidget::createExclusionsTab()
{
    auto* tab = new QWidget(this);
    tab->setMaximumWidth(kContentWidth);
    auto* layout = new QVBoxLayout(tab);

    layout->addWidget(makeHeader(tr("Text or Regex"), tab));
    auto* form = makeForm();
    form->addRow(tr("Artists:"), m_excludeArtists);
    form->addRow(tr("Titles:"), m_excludeTitles);
    form->addRow(tr("Albums:"), m_excludeAlbums);
    layout->addLayout(form);

    layout->addWidget(makeHeader(tr("FooScript"), tab));
    auto* expressionLabel = new QLabel(tr("Expression:"), tab);
    auto* expressionForm = makeForm();
    expressionForm->addRow(expressionLabel, m_excludeTf);
    layout->addLayout(expressionForm);
    for (auto* field : {m_excludeArtists, m_excludeTitles, m_excludeAlbums})
        form->labelForField(field)->setMinimumWidth(expressionLabel->sizeHint().width());

    layout->addWidget(makeHeader(tr("FooScript Templates"), tab));
    auto* templateForm = makeForm();
    for (std::size_t i{0}; i < kTemplates.size(); ++i)
    {
        m_templateChecks[i] = new QCheckBox(tr(kTemplates[i].label), tab);
        m_templateFields[i] = new QLineEdit(tab);

        templateForm->addRow(m_templateChecks[i], m_templateFields[i]);

        QObject::connect(m_templateChecks[i], &QCheckBox::toggled, this, [this, i] { applyTemplate(i); });
        QObject::connect(m_templateFields[i], &QLineEdit::editingFinished, this, [this, i] { applyTemplate(i); });
    }
    layout->addLayout(templateForm);

    layout->addStretch();
    return tab;
}

void FooScrobblerSettingsPageWidget::refreshAuthStatus()
{
    const LastfmAuthenticator& authenticator = LastfmCore::instance().authenticator();
    const auto state = lastfmGetAuthState();
    const LastfmAuthenticator::FlowStatus flow = authenticator.flowStatus();
    m_authStatus->setText(state.isAuthenticated
                              ? authenticatedStatusText(state.username, LastfmCore::instance().scrobbler().pendingCount())
                              : authFlowStatusText(flow));
    if (state.isAuthenticated && lastfmApiKeyRejected())
        m_authStatus->setText(tr("Last.fm rejected the API key. Pending scrobbles are kept."));

    if (state.isAuthenticated)
        m_authButton->setText(tr("Clear Authentication"));
    else if (authFlowAwaitsCompletion(flow))
        m_authButton->setText(tr("Complete Authentication"));
    else
        m_authButton->setText(tr("Authenticate"));
    m_authButton->setEnabled(!authenticator.flowBusy());

    const bool listenbrainzAuthenticated = listenbrainzIsAuthenticated();
    const ListenBrainzFlow listenbrainzFlowState = listenbrainzFlow();
    m_listenbrainzStatus->setText(listenbrainzAuthenticated
                                      ? authenticatedStatusText(listenbrainzUsername(), listenbrainzPendingCount())
                                      : listenbrainzFlowStatusText(listenbrainzFlowState));

    if (listenbrainzAuthenticated)
        m_listenbrainzButton->setText(tr("Clear Authentication"));
    else if (listenbrainzFlowState == ListenBrainzFlow::Idle || listenbrainzFlowState == ListenBrainzFlow::Cleared)
        m_listenbrainzButton->setText(tr("Authenticate"));
    else
        m_listenbrainzButton->setText(tr("Complete Authentication"));

    const bool listenbrainzChecking = listenbrainzFlowState == ListenBrainzFlow::Checking;
    m_listenbrainzButton->setEnabled(!listenbrainzChecking);
    m_listenbrainzToken->setEnabled(!listenbrainzAuthenticated && !listenbrainzChecking);
    if (listenbrainzAuthenticated)
        m_listenbrainzToken->clear();
}

void FooScrobblerSettingsPageWidget::onAuthButtonClicked()
{
    LastfmAuthenticator& authenticator = LastfmCore::instance().authenticator();
    if (lastfmIsAuthenticated())
        authenticator.clearAuthentication();
    else
        authenticator.authenticateAsync();

    refreshAuthStatus();
}

void FooScrobblerSettingsPageWidget::onListenBrainzButtonClicked()
{
    if (listenbrainzIsAuthenticated())
        listenbrainzClearAuthentication();
    else
        listenbrainzAuthenticate(m_listenbrainzToken->text().toStdString());

    refreshAuthStatus();
}

QString FooScrobblerSettingsPageWidget::authFlowStatusText(LastfmAuthenticator::FlowStatus status) const
{
    switch (status)
    {
    case LastfmAuthenticator::FlowStatus::Starting:
        return tr("Contacting Last.fm...");
    case LastfmAuthenticator::FlowStatus::WaitingForBrowser:
        return tr("Allow access in the browser, then complete authentication.");
    case LastfmAuthenticator::FlowStatus::Completing:
        return tr("Completing authentication...");
    case LastfmAuthenticator::FlowStatus::StartFailed:
        return tr("Failed to start authentication. Please try again.");
    case LastfmAuthenticator::FlowStatus::NotGranted:
        return tr("Not authorized yet. Allow access in the browser.");
    case LastfmAuthenticator::FlowStatus::Expired:
        return tr("Request expired. Allow access in the new browser page.");
    case LastfmAuthenticator::FlowStatus::CompletionFailed:
        return tr("Could not complete authentication. Please try again.");
    case LastfmAuthenticator::FlowStatus::Failed:
        return tr("Authentication failed. Please try again.");
    case LastfmAuthenticator::FlowStatus::Cleared:
        return tr("Authentication cleared. Pending scrobbles are kept.");
    case LastfmAuthenticator::FlowStatus::Idle:
        break;
    }
    return tr("User not authenticated.");
}

QString FooScrobblerSettingsPageWidget::listenbrainzFlowStatusText(ListenBrainzFlow flow) const
{
    switch (flow)
    {
    case ListenBrainzFlow::AwaitingToken:
        return tr("Paste your user token, then complete authentication.");
    case ListenBrainzFlow::Checking:
        return tr("Checking the user token...");
    case ListenBrainzFlow::Rejected:
        return tr("ListenBrainz rejected the user token.");
    case ListenBrainzFlow::Failed:
        return tr("Could not check the user token. Please try again.");
    case ListenBrainzFlow::Cleared:
        return tr("Authentication cleared. Pending scrobbles are kept.");
    case ListenBrainzFlow::Idle:
        break;
    }
    return tr("User not authenticated.");
}

void FooScrobblerSettingsPageWidget::refreshDynamicSourcesEnabledState()
{
    const bool enabled = !m_onlyLibrary->isChecked();
    m_dynamicSources->setEnabled(enabled);
    m_dynamicLabel->setEnabled(enabled);
}

void FooScrobblerSettingsPageWidget::refreshTemplateCheckboxStates()
{
    const std::string tf = m_excludeTf->text().toStdString();
    for (std::size_t i{0}; i < kTemplates.size(); ++i)
    {
        const bool on = hasTemplateExpr(tf, makeTemplateExpression(kTemplates[i], kTemplates[i].getValue()));
        QSignalBlocker blocker{m_templateChecks[i]};
        m_templateChecks[i]->setChecked(on);
    }
}

void FooScrobblerSettingsPageWidget::applyTemplate(std::size_t index)
{
    const auto& t = kTemplates[index];

    const std::string oldExpr = makeTemplateExpression(t, t.getValue());
    const std::string newValue = m_templateFields[index]->text().toStdString();
    const std::string newExpr = makeTemplateExpression(t, newValue);

    std::string tf = removeTemplateExpr(m_excludeTf->text().toStdString(), oldExpr);
    t.setValue(newValue);

    bool enabled = m_templateChecks[index]->isChecked();
    if (enabled && !newExpr.empty())
    {
        tf = appendTemplateExpr(tf, newExpr);
    }
    else
    {
        enabled = false;
    }

    m_excludeTf->setText(toQt(tf));
    foo_scrobbler::settings::setExcludedTitleFormatExpression(tf);

    QSignalBlocker blocker{m_templateChecks[index]};
    m_templateChecks[index]->setChecked(enabled);
}

void FooScrobblerSettingsPageWidget::load()
{
    m_consoleLevel->setCurrentIndex(foo_scrobbler::settings::consoleLevel());
    m_showPlaybackMenu->setChecked(foo_scrobbler::settings::showPlaybackMenu());
    refreshAuthStatus();

    m_disableNowPlaying->setChecked(foo_scrobbler::settings::disableNowPlaying());
    m_onlyLibrary->setChecked(foo_scrobbler::settings::onlyScrobbleFromMediaLibrary());
    m_dynamicSources->setCurrentIndex(foo_scrobbler::settings::configuredDynamicSourcesMode());
    refreshDynamicSourcesEnabledState();

    m_artistTf->setText(toQt(foo_scrobbler::settings::artistTitleFormat()));
    m_albumArtistTf->setText(toQt(foo_scrobbler::settings::albumArtistTitleFormat()));
    m_titleTf->setText(toQt(foo_scrobbler::settings::titleTitleFormat()));
    m_albumTf->setText(toQt(foo_scrobbler::settings::albumTitleFormat()));
    m_mbidTf->setText(toQt(foo_scrobbler::settings::mbidTitleFormat()));
    m_treatVariousArtists->setChecked(foo_scrobbler::settings::treatVariousArtistsAsEmpty());

    m_excludeArtists->setText(toQt(foo_scrobbler::settings::excludedArtistsPatternList()));
    m_excludeTitles->setText(toQt(foo_scrobbler::settings::excludedTitlesPatternList()));
    m_excludeAlbums->setText(toQt(foo_scrobbler::settings::excludedAlbumsPatternList()));
    m_excludeTf->setText(toQt(foo_scrobbler::settings::excludedTitleFormatExpression()));

    for (std::size_t i{0}; i < kTemplates.size(); ++i)
    {
        m_templateFields[i]->setText(toQt(kTemplates[i].getValue()));
    }
    refreshTemplateCheckboxStates();
}

void FooScrobblerSettingsPageWidget::apply()
{
    foo_scrobbler::settings::setConsoleLevel(m_consoleLevel->currentIndex());
    foo_scrobbler::settings::setShowPlaybackMenu(m_showPlaybackMenu->isChecked());

    foo_scrobbler::settings::setDisableNowPlaying(m_disableNowPlaying->isChecked());
    foo_scrobbler::settings::setOnlyScrobbleFromMediaLibrary(m_onlyLibrary->isChecked());
    foo_scrobbler::settings::setDynamicSourcesMode(m_dynamicSources->currentIndex());

    foo_scrobbler::settings::setArtistTitleFormat(m_artistTf->text().toStdString());
    foo_scrobbler::settings::setAlbumArtistTitleFormat(m_albumArtistTf->text().toStdString());
    foo_scrobbler::settings::setTitleTitleFormat(m_titleTf->text().toStdString());
    foo_scrobbler::settings::setAlbumTitleFormat(m_albumTf->text().toStdString());
    foo_scrobbler::settings::setMbidTitleFormat(m_mbidTf->text().toStdString());
    foo_scrobbler::settings::setTreatVariousArtistsAsEmpty(m_treatVariousArtists->isChecked());

    foo_scrobbler::settings::setExcludedArtistsPatternList(m_excludeArtists->text().toStdString());
    foo_scrobbler::settings::setExcludedTitlesPatternList(m_excludeTitles->text().toStdString());
    foo_scrobbler::settings::setExcludedAlbumsPatternList(m_excludeAlbums->text().toStdString());
    foo_scrobbler::settings::setExcludedTitleFormatExpression(m_excludeTf->text().toStdString());

    for (std::size_t i{0}; i < kTemplates.size(); ++i)
    {
        kTemplates[i].setValue(m_templateFields[i]->text().toStdString());
    }

    syncLogLevelFromPrefs();
}

void FooScrobblerSettingsPageWidget::reset()
{
    load();
}

FooScrobblerSettingsPage::FooScrobblerSettingsPage(Fooyin::SettingsManager* settings, QObject* parent)
    : Fooyin::SettingsPage{settings->settingsDialog(), parent}
{
    setId("Fooyin.Page.Integrations.FooScrobbler");
    setName(tr("Foo Scrobbler"));
    setCategory({tr("Integrations"), tr("Foo Scrobbler")});
    setWidgetCreator([] { return new FooScrobblerSettingsPageWidget(); });
}
} // namespace FooScrobbler

#include "fooscrobblersettingspage.moc"
