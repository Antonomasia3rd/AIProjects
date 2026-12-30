#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace aip { namespace discord {
using Cancel = std::function<bool()>;
struct Profile {
    std::map<std::pair<std::wstring, std::wstring>, std::wstring> values;
};
// Actual-send credential selection. Explicit inputs only: no file, migration,
// encryption or transport. A configured protected value is authoritative,
// including decode failure; plaintext is used only when it is absent.
using CredentialDecoder = std::function<std::wstring(const std::wstring&)>;
bool ResolveConfiguredToken(const std::wstring& plaintext, const std::wstring& protectedValue,
    const CredentialDecoder& decoder, std::wstring& token, std::wstring& error);
struct Context {
    std::map<std::wstring, std::wstring, std::less<>> tokens;
    int idleSeconds = 0;
};
struct SessionInfo {
    std::wstring accountName;
    std::wstring transportName;
    bool voiceActive = false;
    bool voiceSelfMute = true;
    bool voiceSelfDeaf = true;
    std::wstring voiceGuildId;
    std::wstring voiceChannelId;
    std::wstring voiceChannelName;
    std::wstring voiceGuildName;
    int voiceMemberCount = -1;
    std::int64_t voiceConnectedAtUtc = 0;
    std::int64_t voiceChannelStartUtc = 0;
};
// Injection seam for deterministic tests or a host-provided transport.
// Implementations must honor cancellation; the service owns their lifetime.
class Transport {
public:
    virtual ~Transport() = default;
    // Connection setup the service runs before every Send, outside the
    // per-update deadline. `abort` reports only Stop and Reload, so the setup
    // must bound itself. A Discord Gateway login belongs here: a personal
    // account's READY measured 9.55 MiB and arrived 4.8 s after IDENTIFY,
    // longer than the default 5000 ms update deadline. The default does nothing.
    virtual void Prepare(const std::string& activityJson, const std::wstring& status, const Cancel& abort) {
        (void)activityJson; (void)status; (void)abort;
    }
    virtual bool IsHealthy() const { return true; }
    virtual SessionInfo CurrentSessionInfo() const { return {}; }
    virtual void Send(const std::string& activityJson, const std::wstring& status, const Cancel& cancel) = 0;
    virtual void Clear(const std::wstring& status, const Cancel& cancel) = 0;
};
struct Options {
    std::wstring profilePath;
    bool sendEnabled = false;
    int refreshMs = 5000;
    int operationTimeoutMs = 5000;
    bool clearOnStop = true;
    // IPC remains the default. Personal-token Gateway fallback may connect
    // only after the host has shown and bound the experimental warning.
    bool experimentalGatewayAcknowledged = false;
    // Opt-in Gateway OP 4 voice-channel idle over the same Gateway session
    // (no audio/WebRTC). Off by default.
    bool voiceIdleEnabled = false;
    std::wstring voiceIdleGuildId;
    std::wstring voiceIdleChannelId;
    bool voiceIdleSelfMute = true;
    bool voiceIdleSelfDeaf = true;
    // Null means read the explicit file and actual foreground/system context.
    // Overrides permit testing real template/presence code without user data.
    std::shared_ptr<const Profile> profileOverride;
    std::shared_ptr<const Context> contextOverride;
    std::function<std::unique_ptr<Transport>()> transportFactory;
};
enum class Phase { Stopped, Starting, Preview, Sending, Active, Error, Stopping };
struct Snapshot {
    std::uint64_t revision = 0;
    Phase phase = Phase::Stopped;
    bool running = false;
    bool sendingEnabled = false;
    std::wstring name, details, state, status, error;
    std::string activityJson;
    // Structured presence and live session metadata (in-memory only; never raw tokens).
    std::wstring accountName;
    std::wstring transportName;
    std::wstring button1Label;
    std::wstring button2Label;
    bool voiceIdleEnabled = false;
    bool voiceActive = false;
    bool voiceSelfMute = true;
    bool voiceSelfDeaf = true;
    std::wstring voiceGuildId;
    std::wstring voiceChannelId;
    std::wstring voiceChannelName;
    std::wstring voiceGuildName;
    int voiceMemberCount = -1;
    std::int64_t voiceConnectedAtUtc = 0;
    std::int64_t voiceChannelStartUtc = 0;
    std::int64_t activityStartUtc = 0;
};
class Service {
public:
    Service();
    ~Service();
    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;
    bool Start(const Options& options, std::wstring& error);
    bool Reload(const Options& options, std::wstring& error);
    bool Stop(unsigned timeoutMs = 5000);
    Snapshot Read() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} }
