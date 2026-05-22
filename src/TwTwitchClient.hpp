#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace twint {

    class TwTwitchClient {
    public:
        static TwTwitchClient& get();

        void boot();
        void tick(float dt);
        void startLogin();
        void disconnect(bool forgetTokens); // true = wipe saved tokens
        void testAlert();
        bool isConnected() const { return !m_accessToken.empty(); }
        std::string const& broadcasterName() const { return m_broadcasterName; }
    private:
        struct DeviceAuth {
            bool active = false;
            bool inFlight = false; // poll already in flight -> dont dobule up
            std::string deviceCode;
            std::string userCode;
            std::string verificationUri;
            int interval = 5; // twitch doesnt like polling for live data apprently but like idc womp womp
            std::int64_t expiresAt = 0;
            std::int64_t nextPollAt = 0;
        };

        TwTwitchClient() = default;

        std::string clientId() const;
        std::string scopes() const;

        void loadSavedTokens();
        void saveTokens();
        void clearTokens();

        // OAuth
        void requestDeviceCode();
        void pollDeviceCode();
        void refreshToken();
        void fetchUserThenPoll();
        void pollSubscriptions();
        void pollBits();

        void handleSubsBody(std::string const& body);
        void handleBitsBody(std::string const& body);
        void storeTokenBody(std::string const& body);

        // one taskholder per endpoint
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_deviceReq;   // device
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_tokenReq;    // token
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_refreshReq;  // refresh token
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_userReq;     // user
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_subsReq;     // subs
        geode::async::TaskHolder<geode::utils::web::WebResponse> m_bitsReq;     // bits

        DeviceAuth m_device;
        bool m_booted = false;
        bool m_refreshing = false;
        bool m_userFetchInFlight = false; // true if req pending
        bool m_subPollBusy = false; // prevents overlapping polls
        bool m_bitsPollBusy = false; // ^
        bool m_subsSeeded = false; // first poll just snapshots. no alerts
        bool m_bitsSeeded = false; // ^

        std::int64_t m_nextSubPollAt = 0;
        std::int64_t m_nextBitsPollAt = 0;

        std::string m_accessToken;
        std::string m_refreshToken;
        std::int64_t m_tokenExpiresAt = 0;

        std::string m_broadcasterId; // id from `/users`
        std::string m_broadcasterName;

        // user_id -> subs
        // user_id -> last seen score for bits
        std::unordered_set<std::string> m_knownSubs;
        std::unordered_map<std::string, int> m_knownBits;
    };

} // namespace twint