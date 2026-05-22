#include "TwTwitchClient.hpp"
#include "TwAlertLayer.hpp"
#include "TwUtil.hpp"
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/utils/web.hpp>
#include <vector>

using namespace geode::prelude;
namespace web = geode::utils::web;

namespace twint {

    // twitch endpoints. idk why its different
    static constexpr char const* kDeviceUrl = "https://id.twitch.tv/oauth2/device";
    static constexpr char const* kTokenUrl = "https://id.twitch.tv/oauth2/token";
    static constexpr char const* kUsersUrl = "https://api.twitch.tv/helix/users";
    static constexpr char const* kSubsUrl = "https://api.twitch.tv/helix/subscriptions";
    static constexpr char const* kBitsUrl = "https://api.twitch.tv/helix/bits/leaderboard";

    // poll intervals. twitch rate limit is 800/min per client id
    // https://dev.twitch.tv/docs/api/guide#twitch-rate-limits
    // https://discuss.dev.twitch.com/t/how-many-api-calls-can-you-make-to-twitch-in-24-hours/19385
    static constexpr int kSubPollSecs = 35;
    static constexpr int kBitsPollSecs = 25;

    static std::string toQuery(std::string const& key, std::string const& value) {
        return util::encodeUrl(key) + "=" + util::encodeUrl(value);
    }

    // every twitch thing wants the same header so stamp them out
    static web::WebRequest twitchFormRequest() {
        auto req = web::WebRequest();
        req.header("Content-Type", "application/x-www-form-urlencoded");
        req.userAgent("Twitch Integration");
        req.timeout(std::chrono::seconds(20));
        return req;
    }

    // helix endpoints
    // client id is mandatory even with bearer token (fucking why)
    // https://discuss.dev.twitch.com/t/use-get-users-without-client-id/33880
    static web::WebRequest twitchApiRequest(
        std::string const& clientId,
        std::string const& accessToken
    ) {
        auto req = web::WebRequest();
        req.header("Client-Id", clientId);
        req.header("Authorization", "Bearer " + accessToken);
        req.userAgent("Twitch Integration");
        req.timeout(std::chrono::seconds(20));
        return req;
    }

    static void popup(std::string const& title, std::string const& msg) {
        FLAlertLayer::create(title.c_str(), msg.c_str(), "OK")->show();
    }

    // pulls every obj out of data array of helix response
    static std::vector<std::string> dataObjects(std::string const& body) {
        std::vector<std::string> out;

        auto dataAt = body.find("\"data\"");
        if (dataAt == std::string::npos) return out;

        auto arr = body.find('[', dataAt);
        if (arr == std::string::npos) return out;

        bool inString = false;
        bool escaped = false;
        int depth = 0;
        size_t objStart = std::string::npos;

        for (size_t i = arr + 1; i < body.size(); ++i) {
            auto ch = body[i];

            // quotes inside string dont count -> escapes eat next char
            if (inString) {
                if (escaped) { escaped = false; continue; }
                if (ch == '\\') { escaped = true; continue; }
                if (ch == '"') inString = false;
                continue;
            }

            if (ch == '"') { inString = true; continue; }

            if (ch == '{') {
                if (depth == 0) objStart = i;
                ++depth;
                continue;
            }
            if (ch == '}') {
                if (depth > 0) --depth;
                if (depth == 0 && objStart != std::string::npos) {
                    out.push_back(body.substr(objStart, i - objStart + 1));
                    objStart = std::string::npos;
                }
                continue;
            }

            // hit closing ']' at depth 0 -> done
            if (ch == ']' && depth == 0) break;
        }

        return out;
    }

    TwTwitchClient& TwTwitchClient::get() {
        static TwTwitchClient inst;
        return inst;
    }

    void TwTwitchClient::boot() {
        if (m_booted) return;
        m_booted = true;

        loadSavedTokens();

        // has token -> use it
        // about to expire -> refresh
        if (!m_accessToken.empty()) {
            log::info("Twitch token found, starting Helix polling");
            if (m_tokenExpiresAt - util::unixTimeNow() < 120) refreshToken();
            else fetchUserThenPoll();
        }
    }

    void TwTwitchClient::tick(float) {
        boot();

        auto now = util::unixTimeNow();

        // poll if ready and not already polling out
        if (m_device.active && !m_device.inFlight && now >= m_device.nextPollAt) {
            pollDeviceCode();
        }

        // check every 90s if token expires -> refresh if true
        if (!m_accessToken.empty() && !m_refreshToken.empty() && !m_refreshing) {
            if (m_tokenExpiresAt > 0 && m_tokenExpiresAt - now < 90) {
                refreshToken();
            }
        }

        // not connected yet
        if (m_accessToken.empty() || m_broadcasterId.empty()) return;

        if (now >= m_nextSubPollAt) pollSubscriptions();
        if (now >= m_nextBitsPollAt) pollBits();
    }

    std::string TwTwitchClient::clientId() const {
        // trim just incase
        return util::trimText(Mod::get()->getSettingValue<std::string>("twitch-client-id"));
    }

    std::string TwTwitchClient::scopes() const {
        // bits:read needs channel to have bits enabled
        return "channel:read:subscriptions bits:read";
    }

    // tokens stored in savedata, ah well
    void TwTwitchClient::loadSavedTokens() {
        m_accessToken = Mod::get()->getSavedValue<std::string>("twitch-access-token", "");
        m_refreshToken = Mod::get()->getSavedValue<std::string>("twitch-refresh-token", "");
        m_tokenExpiresAt = Mod::get()->getSavedValue<int64_t>("twitch-expires-at", 0);
        m_broadcasterId = Mod::get()->getSavedValue<std::string>("twitch-broadcaster-id", "");
        m_broadcasterName = Mod::get()->getSavedValue<std::string>("twitch-broadcaster-name", "");
    }

    void TwTwitchClient::saveTokens() {
        Mod::get()->setSavedValue<std::string>("twitch-access-token", m_accessToken);
        Mod::get()->setSavedValue<std::string>("twitch-refresh-token", m_refreshToken);
        Mod::get()->setSavedValue<int64_t>("twitch-expires-at", m_tokenExpiresAt);
        Mod::get()->setSavedValue<std::string>("twitch-broadcaster-id", m_broadcasterId);
        Mod::get()->setSavedValue<std::string>("twitch-broadcaster-name", m_broadcasterName);
    }

    void TwTwitchClient::clearTokens() {
        m_accessToken.clear();
        m_refreshToken.clear();
        m_tokenExpiresAt = 0;
        m_broadcasterId.clear();
        m_broadcasterName.clear();
        saveTokens(); // overwrite with blank data
    }

    void TwTwitchClient::startLogin() {
        boot();

        if (!m_broadcasterId.empty() || !m_broadcasterName.empty()) {
            // already logged in
            popup(
                "Twitch Integration",
                "You are already logged in."
            );
            return;
        }

        if (clientId().empty()) {
            popup(
                "Twitch Integration",
                "Set your <cy>Twitch Client ID</c> first, then press <cg>Connect</c> again."
            );
            return;
        }

        // dont forgot old token
        disconnect(false);
        requestDeviceCode();
    }

    void TwTwitchClient::disconnect(bool forgetTokens) {
        m_device = DeviceAuth();
        m_subPollBusy = false;
        m_bitsPollBusy = false;
        m_userFetchInFlight = false;
        m_nextSubPollAt = 0;
        m_nextBitsPollAt = 0;
        m_subsSeeded = false;
        m_bitsSeeded = false;
        m_knownSubs.clear();
        m_knownBits.clear();

        if (forgetTokens) {
            clearTokens();
            popup(
                "Twitch Integration",
                "Twitch login was cleared.\n\nPress <cy>Connect</c> when you want to authorize again."
            );
            log::info("Twitch login and tokens were cleared");
        }
    }

    void TwTwitchClient::testAlert() {
        // from debug custom setting button
        if (m_accessToken.empty() || m_broadcasterId.empty()) {
            popup(
                "Twitch Integration",
                "Connect to Twitch first before testing alerts."
            );
            return;
        }

        TwAlertBus::get().pushTest();
    }

    void TwTwitchClient::requestDeviceCode() {
        auto id = clientId();
        auto body = toQuery("client_id", id) + "&" + toQuery("scopes", scopes());

        auto req = twitchFormRequest();
        req.bodyString(body);

        log::info("requesting Twitch device code");
        //log::debug("url: {}", kDeviceUrl);
        //log::debug("body: {}", body);

        m_deviceReq.spawn(
            req.post(kDeviceUrl),
            [this](web::WebResponse res) {
                //log::info("device code callback: status={}", res.code());
                auto body = res.string().unwrapOr("");
                //log::debug("body: {}", body);

                if (!res.ok()) {
                    // 400 client id is prob bad
                    log::warn("device code failed: {}", body);
                    popup("Twitch Login Failed", "Could not start Twitch device login.\n\nCheck your Client ID.");
                    return;
                }

                auto deviceCode = util::jsonString(body, "device_code").value_or("");
                auto userCode = util::jsonString(body, "user_code").value_or("");
                auto verifyUri = util::jsonString(body, "verification_uri").value_or("https://www.twitch.tv/activate");
                auto interval = util::jsonInt(body, "interval").value_or(5);
                auto expiresIn = util::jsonInt(body, "expires_in").value_or(900); // about 15 mins

                if (deviceCode.empty() || userCode.empty()) {
                    // shouldnt happen
                    log::warn("bad Twitch device response: {}", body);
                    popup("Twitch Login Failed", "Twitch gave a weird device login response.");
                    return;
                }

                m_device.active = true;
                m_device.inFlight = false;
                m_device.deviceCode = deviceCode;
                m_device.userCode = userCode;
                m_device.verificationUri = verifyUri;
                m_device.interval = interval;
                m_device.expiresAt = util::unixTimeNow() + expiresIn;
                m_device.nextPollAt = util::unixTimeNow() + interval;

                // not default popup since i want users to press a button to lead them to the activate
                createQuickPopup(
                    "Connect Twitch",
                    fmt::format(
                        "Enter this code on Twitch:\n\n"
                        "<cg>{}</c>\n\n"
                        "Open Twitch's device page in your browser?",
                        userCode
                    ),
                    "Cancel",
                    "Open",
                    360.0f,
                    [verifyUri](FLAlertLayer*, bool btn2) {
                        if (!btn2) return;
                        web::openLinkInBrowser(verifyUri);
                    }
                );
            }
        );
    }

    void TwTwitchClient::pollDeviceCode() {
        if (!m_device.active || m_device.deviceCode.empty()) return;

        if (util::unixTimeNow() >= m_device.expiresAt) {
            // device code is dead -> start over
            m_device = DeviceAuth();
            popup("Twitch Login Expired", "The Twitch login code expired. Press <cy>Connect</c> again.");
            return;
        }

        m_device.inFlight = true;

        auto body = toQuery("client_id", clientId())
            + "&" + toQuery("device_code", m_device.deviceCode)
            + "&" + toQuery("grant_type", "urn:ietf:params:oauth:grant-type:device_code");

        auto req = twitchFormRequest();
        req.bodyString(body);

        m_tokenReq.spawn(
            req.post(kTokenUrl),
            [this](web::WebResponse res) {
                auto body = res.string().unwrapOr("");
                m_device.inFlight = false;

                if (!res.ok()) {
                    // why does twitch use http status codes for state???/?!?1?2/gfq/gew/g
                    if (body.find("authorization_pending") != std::string::npos) {
                        m_device.nextPollAt = util::unixTimeNow() + m_device.interval;
                        return;
                    }
                    if (body.find("slow_down") != std::string::npos) {
                        // bump interval permently
                        m_device.interval += 2;
                        m_device.nextPollAt = util::unixTimeNow() + m_device.interval;
                        return;
                    }

                    log::warn("Twitch token poll failed: {}", body);

                    if (body.find("expired") != std::string::npos) {
                        m_device = DeviceAuth();
                        popup("Twitch Login Expired", "The Twitch login code expired. Press <cy>Connect</c> again.");
                    }
                    return;
                }

                storeTokenBody(body);
                m_device = DeviceAuth(); // done -> reset

                popup(
                    "Twitch Connected",
                    "<cg>Twitch authorized successfully.</c>"
                );

                fetchUserThenPoll();
            }  
        );
    }

    void TwTwitchClient::storeTokenBody(std::string const& body) {
        m_accessToken = util::jsonString(body, "access_token").value_or("");
        // refresh token sometimes doesnt return on refresh call
        // so keep old one
        m_refreshToken = util::jsonString(body, "refresh_token").value_or(m_refreshToken);
        auto expiresIn = util::jsonInt(body, "expires_in").value_or(14400); // 4h default
        m_tokenExpiresAt = util::unixTimeNow() + expiresIn;
        saveTokens();
    }

    void TwTwitchClient::refreshToken() {
        if (m_refreshing || m_refreshToken.empty() || clientId().empty()) return;
        m_refreshing = true;

        auto body = toQuery("client_id", clientId())
            + "&" + toQuery("grant_type", "refresh_token")
            + "&" + toQuery("refresh_token", m_refreshToken);

        auto req = twitchFormRequest();
        req.bodyString(body);

        m_refreshReq.spawn(
            req.post(kTokenUrl),
            [this](web::WebResponse res) {
                m_refreshing = false;
                auto body = res.string().unwrapOr("");

                if (!res.ok()) {
                    // refresh tokens can be revoked so wipe state
                    log::warn("Twitch refresh failed: {}", body);
                    clearTokens();
                    return;
                }

                storeTokenBody(body);
                log::info("Twitch token refreshed");

                // if startup refresh -> start user fetch
                if (m_broadcasterId.empty()) fetchUserThenPoll();
            }
        );
    }

    void TwTwitchClient::fetchUserThenPoll() {
        if (m_userFetchInFlight) return;
        if (m_accessToken.empty() || clientId().empty()) return;

        m_userFetchInFlight = true;

        auto req = twitchApiRequest(clientId(), m_accessToken);

        m_userReq.spawn(
            req.get(kUsersUrl),
            [this](web::WebResponse res) {
                m_userFetchInFlight = false;
                auto body = res.string().unwrapOr("");

                if (!res.ok()) {
                    log::warn("Twitch /users failed: {}", body);
                    // 401 -> token died from refresh to now
                    // refresh once
                    if (res.code() == 401) refreshToken();
                    return;
                }

                m_broadcasterId = util::jsonString(body, "id").value_or("");
                m_broadcasterName = util::jsonString(body, "display_name").value_or("");

                if (m_broadcasterId.empty()) {
                    log::warn("Twitch /users response missing id: {}", body);
                    return;
                }

                saveTokens();
                log::info("Twitch account: {} ({})", m_broadcasterName, m_broadcasterId);

                // first poll after fresh login -> snapshot
                // ohterwise existing sub would fire alert
                m_subsSeeded = false;
                m_bitsSeeded = false;
                m_nextSubPollAt = 0;
                m_nextBitsPollAt = 0;
                m_knownSubs.clear();
                m_knownBits.clear();
            }
        );
    }

    void TwTwitchClient::pollSubscriptions() {
        if (m_subPollBusy || m_accessToken.empty() || m_broadcasterId.empty()) return;

        m_subPollBusy = true;
        m_nextSubPollAt = util::unixTimeNow() + kSubPollSecs;

        auto req = twitchApiRequest(clientId(), m_accessToken);
        req.param("broadcaster_id", m_broadcasterId);
        req.param("first", "100"); // 100 is max per page

        m_subsReq.spawn(
            req.get(kSubsUrl),
            [this](web::WebResponse res) {
                m_subPollBusy = false;
                auto body = res.string().unwrapOr("");

                if (!res.ok()) {
                    log::warn("Twitch subs poll failed: {}", body);
                    if (res.code() == 401) refreshToken();
                    return;
                }

                handleSubsBody(body);
            }
        );
    }

    void TwTwitchClient::handleSubsBody(std::string const& body) {
        auto rows = dataObjects(body);
        auto firstSnapshot = !m_subsSeeded;

        for (auto const& obj : rows) {
            auto userId = util::jsonString(obj, "user_id").value_or("");
            if (userId.empty()) continue; // shouldnd happen

            auto userName = util::cleanDisplay(
                util::jsonString(obj, "user_name").value_or("Someone"), 36
            );
            auto isGift = util::jsonBool(obj, "is_gift").value_or(false);

            // insert returns {it, true} for new entries
            auto [it, inserted] = m_knownSubs.insert(userId);
            if (firstSnapshot || !inserted) continue;

            TwEvent ev;
            ev.kind = TwKind::Sub;
            ev.user = userName.empty() ? "Someone" : userName;
            if (isGift) ev.message = "received a gifted sub";

            TwAlertBus::get().push(ev);
            TwAlertLayer::installIntoCurrentScene();
        }

        if (!m_subsSeeded) {
            m_subsSeeded = true;
            log::info("Twitch sub snapshot seeded: {} rows", rows.size());
        }
    }

    void TwTwitchClient::pollBits() {
        if (m_bitsPollBusy || m_accessToken.empty()) return;

        m_bitsPollBusy = true;
        m_nextBitsPollAt = util::unixTimeNow() + kBitsPollSecs;

        auto req = twitchApiRequest(clientId(), m_accessToken);
        req.param("count", "100");

        m_bitsReq.spawn(
            req.get(kBitsUrl),
            [this](web::WebResponse res) {
                m_bitsPollBusy = false;
                auto body = res.string().unwrapOr("");

                if (!res.ok()) {
                    log::warn("Twitch bits poll failed: {}", body);
                    if (res.code() == 401) refreshToken();
                    return;
                }

                handleBitsBody(body);
            }
        );
    }

    void TwTwitchClient::handleBitsBody(std::string const& body) {
        // bits leaderboard is total, not stream of events
        auto rows = dataObjects(body);
        auto firstSnapshot = !m_bitsSeeded;

        for (auto const& obj : rows) {
            auto userId = util::jsonString(obj, "user_id").value_or("");
            if (userId.empty()) continue;

            auto score = util::jsonInt(obj, "score").value_or(0);
            if (score <= 0) continue; // shouldnt be on leaderboard with 0 but ok just incase cant be too carefyul

            auto userName = util::cleanDisplay(
                util::jsonString(obj, "user_name").value_or("Someone"), 36
            );

            auto old = m_knownBits.find(userId);

            if (firstSnapshot) {
                m_knownBits[userId] = score;
                continue;
            }

            int delta = 0;
            if (old == m_knownBits.end()) {
                // new cheerer on leaderboard mid session. cant know how
                // much already there so credit full ammount
                delta = score;
            } else if (score > old->second) {
                delta = score - old->second;
            }
            // score < old->second can happen at day rollover -> ignore

            m_knownBits[userId] = score;
            if (delta <= 0) continue;

            TwEvent ev;
            ev.kind = TwKind::Cheer;
            ev.user = userName.empty() ? "Someone" : userName;
            ev.bits = delta;
            ev.amount = std::to_string(delta) + " bits";

            TwAlertBus::get().push(ev);
            TwAlertLayer::installIntoCurrentScene();
        }

        if (!m_bitsSeeded) {
            m_bitsSeeded = true;
            log::info("Twitch bits snapshot seeded: {} rows", rows.size());
        }
    }

} // namespace twint