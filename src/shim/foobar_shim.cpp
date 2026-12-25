//
//  foobar_shim.cpp
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#include "foobar_shim.h"

#include "pfc/SmartStrStr.h"

#include <core/player/playercontroller.h>
#include <utils/settings/settingsmanager.h>

#include <QApplication>
#include <QThread>
#include <QTimer>
#include <QThreadPool>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QMessageBox>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QVariant>

#include <algorithm>
#include <cstdlib>
#include <atomic>
#include <chrono>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

Q_LOGGING_CATEGORY(fooScrobblerLog, "fy.fooscrobbler")

namespace console
{
formatter::~formatter()
{
    const std::string line = m_stream.str();
    if (!line.empty())
    {
        qCInfo(fooScrobblerLog).noquote() << QString::fromStdString(line);
    }
}
} // namespace console

namespace
{
constexpr int kTransferTimeout{30000};

std::vector<shim::detail::CfgVar*>& registry()
{
    static std::vector<shim::detail::CfgVar*> vars;
    return vars;
}

Fooyin::SettingsManager*& settingsManager()
{
    static Fooyin::SettingsManager* settings{nullptr};
    return settings;
}

Fooyin::PlayerController*& playerController()
{
    static Fooyin::PlayerController* player{nullptr};
    return player;
}

template <typename Func> auto onMainThread(Func&& func) -> decltype(func())
{
    auto* app = QCoreApplication::instance();
    if (!app || QThread::currentThread() == app->thread() || core_api::is_shutting_down())
    {
        return func();
    }

    using Result = decltype(func());
    Result result{};
    QMetaObject::invokeMethod(app, [&result, &func] { result = func(); }, Qt::BlockingQueuedConnection);
    return result;
}

template <typename Func> void onMainThreadAsync(Func&& func)
{
    auto* app = QCoreApplication::instance();
    if (!app || QThread::currentThread() == app->thread() || core_api::is_shutting_down())
    {
        func();
        return;
    }
    QMetaObject::invokeMethod(app, std::forward<Func>(func), Qt::QueuedConnection);
}

std::atomic<bool>& shuttingDownFlag()
{
    static std::atomic<bool> shuttingDown{false};
    return shuttingDown;
}
} // namespace

namespace
{
std::vector<play_callback_static*>& playCallbackRegistry()
{
    static std::vector<play_callback_static*> callbacks;
    return callbacks;
}

std::vector<initquit*>& initQuitRegistry()
{
    static std::vector<initquit*> handlers;
    return handlers;
}

std::vector<mainmenu_commands*>& mainMenuRegistry()
{
    static std::vector<mainmenu_commands*> menus;
    return menus;
}
} // namespace

namespace shim
{
void registerPlayCallback(play_callback_static* callback)
{
    if (callback)
    {
        playCallbackRegistry().push_back(callback);
    }
}

void registerInitQuit(initquit* handler)
{
    if (handler)
    {
        initQuitRegistry().push_back(handler);
    }
}

const std::vector<play_callback_static*>& playCallbacks()
{
    return playCallbackRegistry();
}

const std::vector<initquit*>& initQuitHandlers()
{
    return initQuitRegistry();
}

void registerMainMenu(mainmenu_commands* commands)
{
    if (commands)
    {
        mainMenuRegistry().push_back(commands);
    }
}

const std::vector<mainmenu_commands*>& mainMenus()
{
    return mainMenuRegistry();
}

void bindSettings(Fooyin::SettingsManager* settings)
{
    settingsManager() = settings;

    for (auto* var : registry())
    {
        var->reload();
    }

    if (auto* app = QCoreApplication::instance())
    {
        QObject::connect(app, &QCoreApplication::aboutToQuit, app, [] { setShuttingDown(true); });
    }
}

void bindPlayer(Fooyin::PlayerController* player)
{
    playerController() = player;
}

void flushSettings()
{
    for (const auto* var : registry())
    {
        var->flush();
    }
}

void setShuttingDown(bool shuttingDown)
{
    shuttingDownFlag().store(shuttingDown, std::memory_order_release);
    if (shuttingDown && !fb2k::mainAborter().is_aborting())
    {
        static_cast<abort_callback_impl&>(fb2k::mainAborter()).set();
    }
}

namespace detail
{
CfgVar::CfgVar(const char* name) : m_key{QStringLiteral("FooScrobblerYin/") + QString::fromUtf8(name ? name : "")}
{
    registry().push_back(this);
}

CfgVar::~CfgVar()
{
    auto& vars = registry();
    std::erase(vars, this);
}

void CfgVar::store(const QVariant& value) const
{
    const QString key = m_key;
    onMainThreadAsync(
        [key, value]
        {
            if (auto* settings = settingsManager())
            {
                settings->fileSet(key, value);
            }
        });
}

QVariant CfgVar::load(const QVariant& defaultValue) const
{
    const QString key = m_key;
    return onMainThread(
        [key, defaultValue]() -> QVariant
        {
            if (auto* settings = settingsManager())
            {
                return settings->fileValue(key, defaultValue);
            }
            return defaultValue;
        });
}
} // namespace detail
} // namespace shim

namespace core_api
{
bool is_shutting_down()
{
    return shuttingDownFlag().load(std::memory_order_acquire);
}
} // namespace core_api

cfg_int::cfg_int(const char* name, int defaultValue) : CfgVar{name}, m_default{defaultValue}, m_value{defaultValue}
{
}

void cfg_int::set(int value)
{
    m_value = value;
    store(value);
}

void cfg_int::reload()
{
    m_value = load(m_default).toInt();
}

void cfg_int::flush() const
{
    store(m_value);
}

cfg_bool::cfg_bool(const char* name, bool defaultValue) : CfgVar{name}, m_default{defaultValue}, m_value{defaultValue}
{
}

void cfg_bool::set(bool value)
{
    m_value = value;
    store(value);
}

void cfg_bool::reload()
{
    m_value = load(m_default).toBool();
}

void cfg_bool::flush() const
{
    store(m_value);
}

cfg_string::cfg_string(const char* name, const char* defaultValue)
    : CfgVar{name}, m_default{defaultValue ? defaultValue : ""}, m_value{m_default}
{
}

void cfg_string::set(const char* value)
{
    m_value = value ? value : "";
    store(QString::fromStdString(m_value));
}

void cfg_string::set(const pfc::string8& value)
{
    set(value.c_str());
}

void cfg_string::set(const std::string& value)
{
    set(value.c_str());
}

void cfg_string::reload()
{
    m_value = load(QString::fromStdString(m_default)).toString().toStdString();
}

void cfg_string::flush() const
{
    store(QString::fromStdString(m_value));
}

playback_control* playback_control::get()
{
    static playback_control instance;
    return &instance;
}

bool playback_control::is_paused() const
{
    return onMainThread(
        []
        {
            auto* player = playerController();
            return player && player->playState() == Fooyin::Player::PlayState::Paused;
        });
}

// ---- file_info ----
bool file_info::matches(const std::string& lhs, const char* rhs)
{
    if (!rhs)
    {
        return false;
    }
    return QString::fromStdString(lhs).compare(QString::fromUtf8(rhs), Qt::CaseInsensitive) == 0;
}

void file_info::meta_add(const char* name, const char* value)
{
    if (!name || !value)
    {
        return;
    }

    for (auto& field : m_fields)
    {
        if (matches(field.name, name))
        {
            field.values.emplace_back(value);
            return;
        }
    }

    m_fields.push_back({name, {value}});
}

std::size_t file_info::meta_find(const char* name) const
{
    for (std::size_t i{0}; i < m_fields.size(); ++i)
    {
        if (matches(m_fields[i].name, name))
        {
            return i;
        }
    }
    return pfc_infinite;
}

std::size_t file_info::meta_enum_value_count(std::size_t index) const
{
    return index < m_fields.size() ? m_fields[index].values.size() : 0;
}

const char* file_info::meta_enum_value(std::size_t index, std::size_t valueIndex) const
{
    if (index >= m_fields.size() || valueIndex >= m_fields[index].values.size())
    {
        return "";
    }
    return m_fields[index].values[valueIndex].c_str();
}

const char* file_info::meta_get(const char* name, std::size_t valueIndex) const
{
    const auto index = meta_find(name);
    return index == pfc_infinite ? nullptr : meta_enum_value(index, valueIndex);
}

// ---- Hashing ----
hasher_md5* hasher_md5::get()
{
    static hasher_md5 instance;
    return &instance;
}

md5_digest hasher_md5::process_single(const void* data, std::size_t size) const
{
    QCryptographicHash hash{QCryptographicHash::Md5};
    hash.addData(QByteArrayView{static_cast<const char*>(data), static_cast<qsizetype>(size)});
    const QByteArray result = hash.result();

    md5_digest digest{};
    const auto count = std::min<std::size_t>(sizeof(digest.m_data), static_cast<std::size_t>(result.size()));
    std::memcpy(digest.m_data, result.constData(), count);
    return digest;
}

namespace pfc
{
pfc::string8 format_hexdump_lowercase(const void* data, std::size_t size, const char* separator)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    const std::string sep{separator ? separator : ""};

    std::string out;
    out.reserve(size * (2 + sep.size()));

    for (std::size_t i{0}; i < size; ++i)
    {
        if (i > 0 && !sep.empty())
        {
            out += sep;
        }
        out += QStringLiteral("%1").arg(bytes[i], 2, 16, QLatin1Char('0')).toStdString();
    }

    return pfc::string8{out};
}

std::size_t utf8_decode_char(const char* input, unsigned& out, std::size_t available)
{
    if (!input || available == 0)
    {
        return 0;
    }

    const auto* bytes = reinterpret_cast<const unsigned char*>(input);
    const unsigned char lead = bytes[0];

    std::size_t length{0};
    unsigned code{0};

    if (lead < 0x80)
    {
        out = lead;
        return 1;
    }
    if ((lead & 0xE0) == 0xC0)
    {
        length = 2;
        code = lead & 0x1FU;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
        length = 3;
        code = lead & 0x0FU;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
        length = 4;
        code = lead & 0x07U;
    }
    else
    {
        return 0;
    }

    if (available < length)
    {
        return 0;
    }

    for (std::size_t i{1}; i < length; ++i)
    {
        if ((bytes[i] & 0xC0) != 0x80)
        {
            return 0;
        }
        code = (code << 6) | (bytes[i] & 0x3FU);
    }

    out = code;
    return length;
}

int stricmp_ascii(const char* lhs, const char* rhs)
{
    const auto* a = reinterpret_cast<const unsigned char*>(lhs ? lhs : "");
    const auto* b = reinterpret_cast<const unsigned char*>(rhs ? rhs : "");
    for (;; ++a, ++b)
    {
        const int ca = (*a >= 'A' && *a <= 'Z') ? *a + ('a' - 'A') : *a;
        const int cb = (*b >= 'A' && *b <= 'Z') ? *b + ('a' - 'A') : *b;
        if (ca != cb || ca == 0)
        {
            return ca - cb;
        }
    }
}

string_extension::string_extension(const char* path)
{
    const std::string_view text{path ? path : ""};
    const std::size_t slash = text.find_last_of("/\\");
    const std::size_t dot = text.find_last_of('.');
    if (dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash))
    {
        m_extension = std::string{text.substr(dot + 1)};
    }
}
} // namespace pfc

// ---- HTTP ----
namespace fb2k
{
abort_callback_impl noAbort;

abort_callback& mainAborter()
{
    static abort_callback_impl aborter;
    return aborter;
}
} // namespace fb2k

bool abort_callback::sleep_ex(double seconds) const
{
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                              std::chrono::duration<double>{seconds});
    while (!is_aborting())
    {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline)
        {
            return true;
        }
        std::this_thread::sleep_for(
            std::min<std::chrono::steady_clock::duration>(deadline - now, std::chrono::milliseconds{10}));
    }
    return false;
}

void file::read_string_raw(pfc::string8& out, const abort_callback&)
{
    if (m_consumed)
    {
        out.reset();
        return;
    }

    out = pfc::string8{std::string{m_body.constData(), static_cast<std::size_t>(m_body.size())}};
    m_consumed = true;
}

bool file::service_query_t(http_reply::ptr& out) const
{
    out = http_reply::ptr{std::make_shared<http_reply>(m_status)};
    return true;
}

void file::read_object(void* buffer, t_size bytes, const abort_callback&)
{
    if (!m_device ||
        m_device->read(static_cast<char*>(buffer), static_cast<qint64>(bytes)) != static_cast<qint64>(bytes))
    {
        throw std::runtime_error{"File read failed"};
    }
}

void file::seek(t_uint64 position, const abort_callback&)
{
    if (!m_device || !m_device->seek(static_cast<qint64>(position)))
    {
        throw std::runtime_error{"File seek failed"};
    }
}

void filesystem::g_open_read(file_ptr& out, const char* path, const abort_callback&)
{
    auto device = std::make_shared<QFile>(QString::fromUtf8(path ? path : ""));
    if (!device->open(QIODevice::ReadOnly))
    {
        throw std::runtime_error{"File open failed"};
    }
    out = file_ptr{std::make_shared<file>(std::move(device))};
}

namespace
{
QNetworkAccessManager& threadNetworkManager()
{
    static thread_local QNetworkAccessManager manager;
    return manager;
}
} // namespace

void http_request::set_post_data(const void* data, std::size_t size, const char* contentType)
{
    m_postData = QByteArray{static_cast<const char*>(data), static_cast<qsizetype>(size)};
    m_contentType = contentType ? contentType : "";
}

void http_request::add_header(const char* line)
{
    const QByteArray header{line ? line : ""};
    const qsizetype colon = header.indexOf(':');
    if (colon <= 0)
    {
        return;
    }
    m_headers.emplace_back(header.left(colon).trimmed(), header.mid(colon + 1).trimmed());
}

file::ptr http_request::run_ex(const char* url, const abort_callback& abort)
{
    if (!url || !*url)
    {
        return {};
    }

    QNetworkRequest request{QUrl{QString::fromUtf8(url)}};
    if (!m_contentType.empty())
    {
        request.setHeader(QNetworkRequest::ContentTypeHeader, QString::fromStdString(m_contentType));
    }
    for (const auto& [name, value] : m_headers)
    {
        request.setRawHeader(name, value);
    }

    request.setTransferTimeout(kTransferTimeout);

    auto& manager = threadNetworkManager();

    QNetworkReply* reply{nullptr};
    if (m_method == "POST")
    {
        reply = manager.post(request, m_postData);
    }
    else if (m_method == "GET")
    {
        reply = manager.get(request);
    }
    else
    {
        reply = manager.sendCustomRequest(request, QByteArray::fromStdString(m_method), m_postData);
    }

    if (!reply)
    {
        return {};
    }

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

    auto& mutableAbort = const_cast<abort_callback&>(abort);
    const auto handlerId = mutableAbort.add_handler(
        [reply, &loop]
        {
            QMetaObject::invokeMethod(reply, [reply] { reply->abort(); }, Qt::QueuedConnection);
            QMetaObject::invokeMethod(&loop, [&loop] { loop.quit(); }, Qt::QueuedConnection);
        });

    if (!abort.is_aborting())
    {
        loop.exec();
    }

    mutableAbort.remove_handler(handlerId);

    const std::unique_ptr<QNetworkReply> owned{reply};
    QObject::disconnect(reply, nullptr, &loop, nullptr);

    if (reply->isRunning())
    {
        reply->abort();
    }

    const QByteArray body = reply->readAll();
    const auto error = reply->error();

    if (error != QNetworkReply::NoError && body.isEmpty())
    {
        return {};
    }

    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toByteArray();
    const bool http2 = reply->attribute(QNetworkRequest::Http2WasUsedAttribute).toBool();
    std::string status = (http2 ? "HTTP/2 " : "HTTP/1.1 ") + std::to_string(code);
    if (!reason.isEmpty())
    {
        status += " " + reason.toStdString();
    }

    return file::ptr{std::make_shared<file>(body, std::move(status))};
}

http_request::ptr http_client::create_request(const char* method)
{
    auto request = std::make_shared<http_request>(method ? method : "GET");
    request->bindSelf(request);
    return http_request::ptr{request};
}

// ---- file_info additions ----
void file_info::meta_set(const char* name, const char* value)
{
    if (!name || !value)
    {
        return;
    }

    for (auto& field : m_fields)
    {
        if (matches(field.name, name))
        {
            field.values.assign(1, value);
            return;
        }
    }

    m_fields.push_back({name, {value}});
}

// ---- Title formatting, on FooScript ----
namespace
{
QString varScrobblerPath(const Fooyin::ScriptContext& ctx)
{
    return ctx.track ? ctx.track->extraTag(QStringLiteral("FOO_SCROBBLER_PATH")).join(QString{}) : QString{};
}

QString varMbid(const Fooyin::ScriptContext& ctx)
{
    return ctx.track ? ctx.track->extraTag(QStringLiteral("MUSICBRAINZ_TRACKID")).join(QString{}) : QString{};
}

Fooyin::ScriptRegistry* createScrobblerRegistry()
{
    using Fooyin::makeScriptVariableDescriptor;
    using K = Fooyin::VariableKind;

    auto* registry = new Fooyin::ScriptRegistry;
    registry->registerVariable(
        makeScriptVariableDescriptor<&varMbid>(K::Generic, QStringLiteral("musicbrainz_trackid")));
    registry->registerVariable(
        makeScriptVariableDescriptor<&varScrobblerPath>(K::Generic, QStringLiteral("foo_scrobbler_path")));
    registry->finalise();
    return registry;
}

Fooyin::ScriptRegistry* scrobblerRegistry()
{
    static Fooyin::ScriptRegistry* const registry = createScrobblerRegistry();
    return registry;
}
} // namespace

struct titleformat_object::Impl
{
    Fooyin::ScriptParser parser{scrobblerRegistry()};
    Fooyin::ParsedScript parsed;
};

titleformat_object::titleformat_object(std::string expression)
    : m_expression{std::move(expression)}, m_impl{std::make_unique<Impl>()}
{
    m_impl->parsed = m_impl->parser.parse(QString::fromStdString(m_expression));
}

titleformat_object::~titleformat_object() = default;

void titleformat_compiler::compile_safe(service_ptr_t<titleformat_object>& out, const char* expression)
{
    out = service_ptr_t<titleformat_object>{std::make_shared<titleformat_object>(expression ? expression : "")};
}

bool titleformat_compiler::compile(service_ptr_t<titleformat_object>& out, const char* expression)
{
    compile_safe(out, expression);
    return out.is_valid() && out->impl().parsed.isValid();
}

// ---- metadb_handle ----
struct metadb_handle::Data
{
    Fooyin::Track track;
};

metadb_handle::metadb_handle(Fooyin::Track track) : m_data{std::make_unique<Data>(Data{std::move(track)})}
{
}

metadb_handle::~metadb_handle() = default;

const Fooyin::Track& metadb_handle::track() const
{
    static const Fooyin::Track empty;
    return m_data ? m_data->track : empty;
}

const char* metadb_handle::get_path() const
{
    m_pathCache = track().filepath().toStdString();
    return m_pathCache.c_str();
}

void file_info::copy(const file_info& other)
{
    m_fields = other.m_fields;
    m_length = other.m_length;
}

bool library_manager::is_item_in_library(const metadb_handle_ptr& track) const
{
    return track.is_valid() && track->track().isInLibrary();
}

bool metadb_handle::get_info(file_info& out) const
{
    if (!m_data)
    {
        return false;
    }

    const auto& t = track();
    out.meta_set("ARTIST", t.artist().toUtf8().constData());
    out.meta_set("ALBUMARTIST", t.albumArtist().toUtf8().constData());
    out.meta_set("TITLE", t.title().toUtf8().constData());
    out.meta_set("ALBUM", t.album().toUtf8().constData());
    out.meta_set("GENRE", t.genres().join(QStringLiteral(", ")).toUtf8().constData());
    out.meta_set("COMMENT", t.comment().toUtf8().constData());

    const QString scrobblerTag = t.extraTag(QStringLiteral("FOO_SCROBBLER")).join(QString{});
    if (!scrobblerTag.isEmpty())
    {
        out.meta_set("FOO_SCROBBLER", scrobblerTag.toUtf8().constData());
    }
    out.meta_set("FOO_SCROBBLER_PATH", t.filepath().toUtf8().constData());

    out.set_length(static_cast<double>(t.duration()) / 1000.0);
    return true;
}

void metadb_handle::format_title(void* /*hook*/, pfc::string8& out, const service_ptr_t<titleformat_object>& script,
                                 void* /*unknownHandler*/) const
{
    out.reset();
    if (!script.is_valid() || !m_data)
    {
        return;
    }

    auto& impl = script->impl();
    out = pfc::string8{impl.parser.evaluate(impl.parsed, m_data->track).toStdString()};
}

void metadb_handle::format_title_from_external_info(const file_info& info, void* /*hook*/, pfc::string8& out,
                                                    const service_ptr_t<titleformat_object>& script,
                                                    void* /*unknownHandler*/) const
{
    out.reset();
    if (!script.is_valid())
    {
        return;
    }

    Fooyin::Track overlaid = m_data ? m_data->track : Fooyin::Track{};

    if (const char* artist = info.meta_get("ARTIST", 0))
    {
        overlaid.setArtists({QString::fromUtf8(artist)});
    }
    if (const char* title = info.meta_get("TITLE", 0))
    {
        overlaid.setTitle(QString::fromUtf8(title));
    }
    if (const char* album = info.meta_get("ALBUM", 0))
    {
        overlaid.setAlbum(QString::fromUtf8(album));
    }
    if (const char* path = info.meta_get("FOO_SCROBBLER_PATH", 0))
    {
        overlaid.replaceExtraTag(QStringLiteral("FOO_SCROBBLER_PATH"), QString::fromUtf8(path));
    }

    auto& impl = script->impl();
    out = pfc::string8{impl.parser.evaluate(impl.parsed, overlaid).toStdString()};
}

// ---- Config store ----
namespace
{
QString configKey(const char* key)
{
    return QStringLiteral("FooScrobblerYin/") + QString::fromUtf8(key ? key : "");
}
} // namespace

namespace fb2k
{
void inMainThread(std::function<void()> task)
{
    if (!task)
    {
        return;
    }
    QMetaObject::invokeMethod(QCoreApplication::instance(), std::move(task), Qt::QueuedConnection);
}

void inWorkerThread(std::function<void()> task)
{
    if (!task)
    {
        return;
    }
    QThreadPool::globalInstance()->start(std::move(task));
}

bool openUrl(const char* url)
{
    if (!url || !*url)
    {
        return false;
    }

    const QUrl target{QString::fromUtf8(url)};
    bool opened{false};
    QMetaObject::invokeMethod(
        QCoreApplication::instance(), [target, &opened] { opened = QDesktopServices::openUrl(target); },
        Qt::BlockingQueuedConnection);
    return opened;
}

configStore* configStore::get()
{
    static configStore instance;
    return &instance;
}

bool configStore::getConfigBool(const char* key, bool defaultValue) const
{
    const QString k = configKey(key);
    return onMainThread(
        [k, defaultValue]
        {
            auto* settings = settingsManager();
            return settings ? settings->fileValue(k, defaultValue).toBool() : defaultValue;
        });
}

void configStore::setConfigBool(const char* key, bool value)
{
    const QString k = configKey(key);
    onMainThreadAsync(
        [k, value]
        {
            if (auto* settings = settingsManager())
            {
                settings->fileSet(k, value);
            }
        });
}

std::shared_ptr<pfc::string8> configStore::getConfigString(const char* key, const char* defaultValue) const
{
    const QString fallback = QString::fromUtf8(defaultValue ? defaultValue : "");
    const QString k = configKey(key);
    const QString value = onMainThread(
        [k, fallback]
        {
            auto* settings = settingsManager();
            return settings ? settings->fileValue(k, fallback).toString() : fallback;
        });
    return std::make_shared<pfc::string8>(value.toStdString());
}

void configStore::setConfigString(const char* key, const char* value)
{
    const QString k = configKey(key);
    const QString v = QString::fromUtf8(value ? value : "");
    onMainThreadAsync(
        [k, v]
        {
            if (auto* settings = settingsManager())
            {
                settings->fileSet(k, v);
            }
        });
}

int configStore::getConfigInt(const char* key, int defaultValue) const
{
    const QString k = configKey(key);
    return onMainThread(
        [k, defaultValue]
        {
            auto* settings = settingsManager();
            return settings ? settings->fileValue(k, defaultValue).toInt() : defaultValue;
        });
}

void configStore::setConfigInt(const char* key, int value)
{
    const QString k = configKey(key);
    onMainThreadAsync(
        [k, value]
        {
            if (auto* settings = settingsManager())
            {
                settings->fileSet(k, value);
            }
        });
}
} // namespace fb2k

void uBugCheck()
{
    qCCritical(fooScrobblerLog) << "unreachable code path reached";
    std::abort();
}

namespace mainmenu_groups
{
const char* const playback = "Playback";
} // namespace mainmenu_groups

void popup_message::g_show(const char* message, const char* title)
{
    const QString text = QString::fromUtf8(message ? message : "");
    const QString caption = QString::fromUtf8(title ? title : "Information");

    qCInfo(fooScrobblerLog).noquote() << caption << "-" << text;

    fb2k::inMainThread(
        [text, caption]
        {
            if (QApplication::instance())
            {
                QMessageBox::information(nullptr, caption, text);
            }
        });
}

// ---- SmartStrStr ----
const SmartStrStr& SmartStrStr::global()
{
    static SmartStrStr instance;
    return instance;
}

pfc::string8 SmartStrStr::transformStr(const char* input) const
{
    if (!input)
    {
        return {};
    }

    const QString decomposed = QString::fromUtf8(input).normalized(QString::NormalizationForm_D);

    QString stripped;
    stripped.reserve(decomposed.size());
    for (const QChar ch : decomposed)
    {
        if (ch.category() != QChar::Mark_NonSpacing)
        {
            stripped.append(ch);
        }
    }

    return pfc::string8{stripped.toCaseFolded().toStdString()};
}
