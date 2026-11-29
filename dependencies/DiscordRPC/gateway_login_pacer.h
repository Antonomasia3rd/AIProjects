#pragma once
// Paces the presence writer's personal-account Discord Gateway logins. Each
// login is a full IDENTIFY plus a READY that measured 9.55 MiB for the tile's
// account, so a connection that keeps failing or dropping must not log in
// again on every presence refresh. Pure policy: callers pass the time.
#include <algorithm>
#include <chrono>
#include <string>

namespace aip { namespace discord {
class GatewayLoginPacer {
public:
    using Clock = std::chrono::steady_clock;
    // The wait after the first failed or dropped login. It doubles with each
    // further one, up to LongestRetry. A connection that stayed open for
    // StableAfter starts the count again.
    static constexpr std::chrono::seconds FirstRetry{15};
    static constexpr std::chrono::seconds LongestRetry{15 * 60};
    static constexpr std::chrono::seconds StableAfter{10 * 60};

    // False while a login must wait; `wait` is then the time left. It stays
    // zero once Discord has rejected the credential, which no wait can fix.
    bool MayLogIn(Clock::time_point now, Clock::duration& wait) const {
        wait = Clock::duration::zero();
        if (rejected_) return false;
        if (now < notBefore_) { wait = notBefore_ - now; return false; }
        return true;
    }
    // IDENTIFY was answered with READY.
    void LoggedIn(Clock::time_point now) { ++logins_; connected_ = true; connectedSince_ = now; }
    // IDENTIFY was sent but no session followed. `credentialRejected` is
    // Discord's close code 4004.
    void LoginFailed(Clock::time_point now, bool credentialRejected) {
        ++logins_; connected_ = false; rejected_ = rejected_ || credentialRejected;
        notBefore_ = now + Delay(logins_);
    }
    // Called when a new login is needed. If the previous login connected,
    // that connection has closed since: back off unless it had been stable.
    void ConnectionClosed(Clock::time_point now) {
        if (!connected_) return;
        connected_ = false;
        if (now - connectedSince_ >= StableAfter) { logins_ = 0; notBefore_ = now; }
        else notBefore_ = now + Delay(logins_);
    }
    bool CredentialRejected() const { return rejected_; }
    unsigned Logins() const { return logins_; }
    // Tile text while a login waits.
    std::string PausedText(Clock::duration wait) const {
        if (rejected_) return "Discord rejected the saved token (4004). Gateway login is paused until the Discord profile changes.";
        const auto seconds = std::chrono::ceil<std::chrono::seconds>(wait).count();
        const std::string left = seconds < 90 ? std::to_string(seconds) + " s" : std::to_string((seconds + 59) / 60) + " min";
        return "Gateway login paused after " + std::to_string(logins_) + (logins_ == 1 ? " failed or dropped login" : " failed or dropped logins") +
            "; next attempt in about " + left + ".";
    }
private:
    unsigned logins_ = 0; // logins since the last stable connection
    bool connected_ = false, rejected_ = false;
    Clock::time_point notBefore_{}, connectedSince_{};
    static Clock::duration Delay(unsigned logins) {
        if (logins == 0) return Clock::duration::zero();
        const auto doubled = FirstRetry * (1LL << (std::min)(logins - 1, 10u));
        return std::chrono::duration_cast<Clock::duration>((std::min)(doubled, LongestRetry));
    }
};
} }
