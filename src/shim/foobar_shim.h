//
//  foobar_shim.h
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#pragma once

#include <QLoggingCategory>
#include <QString>

#include <core/track.h>
#include <core/scripting/scriptparser.h>
#include <core/scripting/scriptregistry.h>

#include <QByteArray>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <memory>
#include <mutex>
#include <utility>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using t_size = std::size_t;
using t_uint32 = std::uint32_t;
using t_uint64 = std::uint64_t;

Q_DECLARE_LOGGING_CATEGORY(fooScrobblerLog)

class QFile;

namespace Fooyin
{
class PlayerController;
class SettingsManager;
class Track;
} // namespace Fooyin

inline constexpr std::size_t pfc_infinite = static_cast<std::size_t>(-1);

class file_info
{
  public:
    void meta_add(const char* name, const char* value);
    void meta_set(const char* name, const char* value);

    [[nodiscard]] std::size_t meta_find(const char* name) const;
    [[nodiscard]] std::size_t meta_enum_value_count(std::size_t index) const;
    [[nodiscard]] const char* meta_enum_value(std::size_t index, std::size_t valueIndex) const;
    [[nodiscard]] const char* meta_get(const char* name, std::size_t valueIndex) const;

    void copy(const file_info& other);

    [[nodiscard]] double get_length() const noexcept
    {
        return m_length;
    }

    void set_length(double length) noexcept
    {
        m_length = length;
    }

  private:
    struct Field
    {
        std::string name;
        std::vector<std::string> values;
    };

    [[nodiscard]] static bool matches(const std::string& lhs, const char* rhs);

    std::vector<Field> m_fields;
    double m_length{0.0};
};

namespace pfc
{
class string8
{
  public:
    string8() = default;

    string8(const char* str) : m_str{str ? str : ""}
    {
    }

    explicit string8(std::string str) : m_str{std::move(str)}
    {
    }

    [[nodiscard]] const char* c_str() const noexcept
    {
        return m_str.c_str();
    }

    [[nodiscard]] const char* get_ptr() const noexcept
    {
        return m_str.c_str();
    }

    [[nodiscard]] std::size_t length() const noexcept
    {
        return m_str.size();
    }

    [[nodiscard]] std::size_t get_length() const noexcept
    {
        return m_str.size();
    }

    [[nodiscard]] bool is_empty() const noexcept
    {
        return m_str.empty();
    }

    [[nodiscard]] bool contains(const char* str) const
    {
        return str && m_str.find(str) != std::string::npos;
    }

    void reset() noexcept
    {
        m_str.clear();
    }

    void add_string(const char* str)
    {
        if (str)
        {
            m_str += str;
        }
    }

    void set_string(const char* str)
    {
        m_str = str ? str : "";
    }

    string8& operator=(const char* str)
    {
        m_str = str ? str : "";
        return *this;
    }

    string8& operator+=(const char* str)
    {
        if (str)
        {
            m_str += str;
        }
        return *this;
    }

    string8& operator+=(const std::string& str)
    {
        m_str += str;
        return *this;
    }

    string8& operator+=(const string8& str)
    {
        m_str += str.m_str;
        return *this;
    }

    string8& operator+=(char ch)
    {
        m_str += ch;
        return *this;
    }

    string8& operator<<(const char* str)
    {
        return *this += str;
    }

    string8& operator<<(const std::string& str)
    {
        return *this += str;
    }

    string8& operator<<(const string8& str)
    {
        return *this += str;
    }

    template <typename T> string8& operator<<(const T& value)
    {
        std::ostringstream stream;
        stream << value;
        m_str += stream.str();
        return *this;
    }

    operator const char*() const noexcept
    {
        return m_str.c_str();
    }

    friend bool operator==(const string8& lhs, const char* rhs)
    {
        return lhs.m_str == (rhs ? rhs : "");
    }

    [[nodiscard]] const std::string& str() const noexcept
    {
        return m_str;
    }

    [[nodiscard]] std::string& str() noexcept
    {
        return m_str;
    }

  private:
    std::string m_str;
};
class string_formatter
{
  public:
    template <typename T> string_formatter& operator<<(const T& value)
    {
        m_stream << value;
        return *this;
    }

    string_formatter& operator<<(const string8& value)
    {
        m_stream << value.c_str();
        return *this;
    }

    [[nodiscard]] const char* c_str() const
    {
        m_cache = m_stream.str();
        return m_cache.c_str();
    }

    [[nodiscard]] std::string str() const
    {
        return m_stream.str();
    }

  private:
    std::ostringstream m_stream;
    mutable std::string m_cache;
};

using string_base = string8;
} // namespace pfc

#define PFC_string_formatter() ::pfc::string8()

namespace console
{
class formatter
{
  public:
    formatter() = default;
    ~formatter();

    formatter(const formatter&) = delete;
    formatter& operator=(const formatter&) = delete;

    template <typename T> formatter& operator<<(const T& value)
    {
        m_stream << value;
        return *this;
    }

    formatter& operator<<(const pfc::string8& value)
    {
        m_stream << value.c_str();
        return *this;
    }

  private:
    std::ostringstream m_stream;
};
} // namespace console

class play_callback_static;
class initquit;
class mainmenu_commands;

namespace shim
{
void bindSettings(Fooyin::SettingsManager* settings);
void bindPlayer(Fooyin::PlayerController* player);
void setShuttingDown(bool shuttingDown);
void flushSettings();

void registerPlayCallback(::play_callback_static* callback);
void registerInitQuit(::initquit* handler);
void registerMainMenu(::mainmenu_commands* commands);

[[nodiscard]] const std::vector<::play_callback_static*>& playCallbacks();
[[nodiscard]] const std::vector<::initquit*>& initQuitHandlers();
[[nodiscard]] const std::vector<::mainmenu_commands*>& mainMenus();

namespace detail
{
class CfgVar
{
  public:
    explicit CfgVar(const char* name);
    virtual ~CfgVar();

    CfgVar(const CfgVar&) = delete;
    CfgVar& operator=(const CfgVar&) = delete;

    virtual void reload() = 0;
    virtual void flush() const = 0;

  protected:
    [[nodiscard]] const QString& key() const noexcept
    {
        return m_key;
    }

    void store(const QVariant& value) const;
    [[nodiscard]] QVariant load(const QVariant& defaultValue) const;

  private:
    QString m_key;
};
} // namespace detail
} // namespace shim

namespace core_api
{
bool is_shutting_down();
} // namespace core_api

class cfg_int : public shim::detail::CfgVar
{
  public:
    cfg_int(const char* name, int defaultValue);

    [[nodiscard]] int get() const noexcept
    {
        return m_value;
    }

    operator int() const noexcept
    {
        return m_value;
    }

    void set(int value);
    void reload() override;
    void flush() const override;

  private:
    int m_default;
    int m_value;
};

class cfg_bool : public shim::detail::CfgVar
{
  public:
    cfg_bool(const char* name, bool defaultValue);

    [[nodiscard]] bool get() const noexcept
    {
        return m_value;
    }

    operator bool() const noexcept
    {
        return m_value;
    }

    void set(bool value);
    void reload() override;
    void flush() const override;

  private:
    bool m_default;
    bool m_value;
};

class cfg_string : public shim::detail::CfgVar
{
  public:
    cfg_string(const char* name, const char* defaultValue);

    [[nodiscard]] pfc::string8 get() const
    {
        return pfc::string8{m_value};
    }

    [[nodiscard]] const char* c_str() const noexcept
    {
        return m_value.c_str();
    }

    operator const char*() const noexcept
    {
        return m_value.c_str();
    }

    void set(const char* value);
    void set(const pfc::string8& value);
    void set(const std::string& value);
    void reload() override;
    void flush() const override;

  private:
    std::string m_default;
    std::string m_value;
};

// ---- Hashing ----
struct md5_digest
{
    unsigned char m_data[16];
};

class hasher_md5
{
  public:
    static hasher_md5* get();
    [[nodiscard]] md5_digest process_single(const void* data, std::size_t size) const;
};

namespace pfc
{
pfc::string8 format_hexdump_lowercase(const void* data, std::size_t size, const char* separator);

std::size_t utf8_decode_char(const char* input, unsigned& out, std::size_t available);

int stricmp_ascii(const char* lhs, const char* rhs);

class string_extension
{
  public:
    explicit string_extension(const char* path);

    operator const char*() const noexcept
    {
        return m_extension.c_str();
    }

  private:
    std::string m_extension;
};
} // namespace pfc

class abort_callback
{
  public:
    using handler_id = std::uint64_t;

    virtual ~abort_callback() = default;

    [[nodiscard]] virtual bool is_aborting() const = 0;

    bool sleep_ex(double seconds) const;

    virtual handler_id add_handler(std::function<void()> handler) = 0;
    virtual void remove_handler(handler_id id) = 0;
};

class abort_callback_impl : public abort_callback
{
  public:
    [[nodiscard]] bool is_aborting() const override
    {
        return m_aborted.load(std::memory_order_acquire);
    }

    handler_id add_handler(std::function<void()> handler) override
    {
        if (!handler)
            return 0;

        if (is_aborting())
        {
            handler();
            return 0;
        }

        const std::lock_guard lock{m_mutex};
        const handler_id id = ++m_nextId;
        m_handlers.emplace_back(id, std::move(handler));
        return id;
    }

    void remove_handler(handler_id id) override
    {
        if (id == 0)
            return;

        const std::lock_guard lock{m_mutex};
        std::erase_if(m_handlers, [id](const auto& entry) { return entry.first == id; });
    }

    void set()
    {
        m_aborted.store(true, std::memory_order_release);

        const std::lock_guard lock{m_mutex};
        for (const auto& entry : m_handlers)
            entry.second();
    }

    void reset()
    {
        m_aborted.store(false, std::memory_order_release);
    }

  private:
    std::atomic<bool> m_aborted{false};

    mutable std::mutex m_mutex;
    handler_id m_nextId{0};
    std::vector<std::pair<handler_id, std::function<void()>>> m_handlers;
};

// ---- HTTP ----
namespace fb2k
{
extern abort_callback_impl noAbort;

abort_callback& mainAborter();
} // namespace fb2k

template <typename T> class service_ptr_t
{
  public:
    service_ptr_t() = default;

    service_ptr_t(std::shared_ptr<T> ptr) : m_ptr{std::move(ptr)}
    {
    }

    T* operator->() const
    {
        return m_ptr.get();
    }

    [[nodiscard]] bool is_valid() const noexcept
    {
        return static_cast<bool>(m_ptr);
    }

    [[nodiscard]] bool is_empty() const noexcept
    {
        return !m_ptr;
    }

    explicit operator bool() const noexcept
    {
        return is_valid();
    }

    void release() noexcept
    {
        m_ptr.reset();
    }

    [[nodiscard]] const std::shared_ptr<T>& shared() const noexcept
    {
        return m_ptr;
    }

  private:
    std::shared_ptr<T> m_ptr;
};

class http_reply
{
  public:
    using ptr = service_ptr_t<http_reply>;

    explicit http_reply(std::string status) : m_status{std::move(status)}
    {
    }

    void get_status(pfc::string8& out) const
    {
        out = m_status.c_str();
    }

  private:
    std::string m_status;
};

class file
{
  public:
    using ptr = service_ptr_t<file>;

    explicit file(QByteArray body, std::string status = {}) : m_body{std::move(body)}, m_status{std::move(status)}
    {
    }

    explicit file(std::shared_ptr<QFile> device) : m_device{std::move(device)}
    {
    }

    [[nodiscard]] bool is_eof(const abort_callback&) const noexcept
    {
        return m_consumed;
    }

    void read_string_raw(pfc::string8& out, const abort_callback&);

    bool service_query_t(http_reply::ptr& out) const;

    void read_object(void* buffer, t_size bytes, const abort_callback&);
    void seek(t_uint64 position, const abort_callback&);

  private:
    QByteArray m_body;
    std::string m_status;
    std::shared_ptr<QFile> m_device;
    bool m_consumed{false};
};

using file_ptr = file::ptr;

class filesystem
{
  public:
    static void g_open_read(file_ptr& out, const char* path, const abort_callback&);
};

class http_request
{
  public:
    using ptr = service_ptr_t<http_request>;

    virtual ~http_request() = default;

    explicit http_request(std::string method) : m_method{std::move(method)}
    {
    }

    file::ptr run_ex(const char* url, const abort_callback& abort);

    void set_post_data(const void* data, std::size_t size, const char* contentType);

    void add_header(const char* line);

    template <typename T> bool service_query_t(service_ptr_t<T>& out);

    void bindSelf(const std::shared_ptr<http_request>& self)
    {
        m_self = self;
    }

  protected:
    std::string m_method;
    QByteArray m_postData;
    std::string m_contentType;
    std::vector<std::pair<QByteArray, QByteArray>> m_headers;
    std::weak_ptr<http_request> m_self;
};

using http_request_post_v2 = http_request;

template <typename T> bool http_request::service_query_t(service_ptr_t<T>& out)
{
    auto self = m_self.lock();
    if (!self)
    {
        return false;
    }
    out = service_ptr_t<T>{self};
    return true;
}

class http_client
{
  public:
    http_request::ptr create_request(const char* method);
};

template <typename T> service_ptr_t<T> standard_api_create_t()
{
    return service_ptr_t<T>{std::make_shared<T>()};
}

// ---- Playback callbacks and track handles ----
class file_info_impl : public file_info
{
};

struct play_control
{
    enum t_track_command : unsigned
    {
        track_command_default = 0,
        track_command_play,
        track_command_next,
        track_command_prev,
        track_command_settrack,
        track_command_rand,
        track_command_resume,
    };

    enum t_stop_reason : unsigned
    {
        stop_reason_user = 0,
        stop_reason_eof,
        stop_reason_starting_another,
        stop_reason_shutting_down,
    };
};

class playback_control
{
  public:
    static playback_control* get();

    [[nodiscard]] bool is_paused() const;
};

class titleformat_object
{
  public:
    struct Impl;

    explicit titleformat_object(std::string expression);
    ~titleformat_object();

    titleformat_object(const titleformat_object&) = delete;
    titleformat_object& operator=(const titleformat_object&) = delete;

    [[nodiscard]] const std::string& expression() const noexcept
    {
        return m_expression;
    }

    [[nodiscard]] Impl& impl() const noexcept
    {
        return *m_impl;
    }

  private:
    std::string m_expression;
    std::unique_ptr<Impl> m_impl;
};

class titleformat_compiler
{
  public:
    void compile_safe(service_ptr_t<titleformat_object>& out, const char* expression);
    bool compile(service_ptr_t<titleformat_object>& out, const char* expression);
};

class metadb_handle
{
  public:
    metadb_handle() = default;
    explicit metadb_handle(Fooyin::Track track);
    ~metadb_handle();

    [[nodiscard]] const char* get_path() const;
    bool get_info(file_info& out) const;

    void format_title(void* hook, pfc::string8& out, const service_ptr_t<titleformat_object>& script,
                      void* unknownHandler) const;
    void format_title_from_external_info(const file_info& info, void* hook, pfc::string8& out,
                                         const service_ptr_t<titleformat_object>& script, void* unknownHandler) const;

    [[nodiscard]] const Fooyin::Track& track() const;

  private:
    struct Data;
    std::unique_ptr<Data> m_data;
    mutable std::string m_pathCache;
};

using metadb_handle_ptr = service_ptr_t<metadb_handle>;

class play_callback_static
{
  public:
    enum : unsigned
    {
        flag_on_playback_starting = 1U << 0,
        flag_on_playback_new_track = 1U << 1,
        flag_on_playback_stop = 1U << 2,
        flag_on_playback_seek = 1U << 3,
        flag_on_playback_pause = 1U << 4,
        flag_on_playback_edited = 1U << 5,
        flag_on_playback_dynamic_info = 1U << 6,
        flag_on_playback_dynamic_info_track = 1U << 7,
        flag_on_playback_time = 1U << 8,
        flag_on_volume_change = 1U << 9,
        flag_on_playback_all = 0x3FFU,
    };

    virtual ~play_callback_static() = default;

    virtual unsigned get_flags() = 0;
    virtual void on_playback_starting(play_control::t_track_command command, bool paused) = 0;
    virtual void on_playback_new_track(metadb_handle_ptr track) = 0;
    virtual void on_playback_stop(play_control::t_stop_reason reason) = 0;
    virtual void on_playback_seek(double time) = 0;
    virtual void on_playback_pause(bool paused) = 0;
    virtual void on_playback_edited(metadb_handle_ptr track) = 0;
    virtual void on_playback_dynamic_info(const file_info& info) = 0;
    virtual void on_playback_dynamic_info_track(const file_info& info) = 0;
    virtual void on_playback_time(double time) = 0;
    virtual void on_volume_change(float volume) = 0;
};

class library_manager
{
  public:
    [[nodiscard]] bool is_item_in_library(const metadb_handle_ptr& track) const;
};

template <typename T> class play_callback_static_factory_t
{
  public:
    play_callback_static_factory_t()
    {
        shim::registerPlayCallback(&get_static_instance());
    }

    T& get_static_instance()
    {
        static T instance;
        return instance;
    }
};

class initquit
{
  public:
    virtual ~initquit() = default;
    virtual void on_init()
    {
    }
    virtual void on_quit()
    {
    }
};

template <typename T> class initquit_factory_t
{
  public:
    initquit_factory_t()
    {
        shim::registerInitQuit(&get_static_instance());
    }

    T& get_static_instance()
    {
        static T instance;
        return instance;
    }
};

template <typename T> class static_api_ptr_t
{
  public:
    T* operator->() const
    {
        static T instance;
        return &instance;
    }
};

// ---- Config store ----
namespace fb2k
{
class configStore
{
  public:
    struct TransactionScope
    {
    };

    static configStore* get();

    [[nodiscard]] bool getConfigBool(const char* key, bool defaultValue) const;
    void setConfigBool(const char* key, bool value);

    [[nodiscard]] std::shared_ptr<pfc::string8> getConfigString(const char* key, const char* defaultValue) const;
    void setConfigString(const char* key, const char* value);

    [[nodiscard]] int getConfigInt(const char* key, int defaultValue) const;
    void setConfigInt(const char* key, int value);

    [[nodiscard]] TransactionScope acquireTransactionScope() const
    {
        return {};
    }
};

void inMainThread(std::function<void()> task);

void inWorkerThread(std::function<void()> task);

bool openUrl(const char* url);
} // namespace fb2k

[[noreturn]] void uBugCheck();

class popup_message
{
  public:
    static void g_show(const char* message, const char* title = "Information");
};

// ---- Main menu ----
namespace mainmenu_groups
{
extern const char* const playback;
} // namespace mainmenu_groups

class mainmenu_commands
{
  public:
    using ctx_t = std::function<void()>;

    enum
    {
        sort_priority_base = 0,
        sort_priority_dontcare = 0x7FFFFFFF,
    };

    enum
    {
        flag_disabled = 1U << 0,
        flag_checked = 1U << 1,
    };

    virtual ~mainmenu_commands() = default;

    virtual t_uint32 get_command_count() = 0;
    virtual const char* get_command(t_uint32 index) = 0;
    virtual void get_name(t_uint32 index, pfc::string_base& out) = 0;
    virtual bool get_description(t_uint32 index, pfc::string_base& out) = 0;
    virtual const char* get_parent() = 0;
    virtual t_uint32 get_sort_priority()
    {
        return sort_priority_dontcare;
    }
    virtual bool get_display(t_uint32 index, pfc::string_base& text, uint32_t& flags) = 0;
    virtual void execute(t_uint32 index, ctx_t callback) = 0;
};

class mainmenu_group_popup_v2
{
  public:
    virtual ~mainmenu_group_popup_v2() = default;

    virtual const char* get_id() = 0;
    virtual const char* get_parent() = 0;
    virtual t_uint32 get_sort_priority() = 0;
    virtual void get_display_string(pfc::string_base& out) = 0;
    virtual bool popup_condition() = 0;
};

template <typename T> class mainmenu_commands_factory_t
{
  public:
    mainmenu_commands_factory_t()
    {
        shim::registerMainMenu(&get_static_instance());
    }

    T& get_static_instance()
    {
        static T instance;
        return instance;
    }
};

#define FB2K_SERVICE_FACTORY(TYPE) static TYPE g_##TYPE##_instance
