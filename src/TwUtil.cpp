#include "TwUtil.hpp"
#include <chrono>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <matjson.hpp>

namespace twint::util {

    std::string trimText(std::string text) {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
            text.erase(text.begin());

        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())))
            text.pop_back();

        return text;
    }

    // scrub text
    std::string cleanDisplay(std::string text, size_t maxLen) {
        std::string out;
        out.reserve(text.size());

        for (auto ch : text) {
            // white spaces -> actual spaces
            if (ch == '\n' || ch == '\t') {
                out.push_back(' ');
                continue;
            }

            // anything else -> control char
            auto c = static_cast<unsigned char>(ch);
            if (c < 32) continue;

            out.push_back(ch);
        }

        out = trimText(out);
        if (out.size() > maxLen) {
            out.resize(maxLen);
            out += "...";
        }

        return out;
    }

    /**
     * application/x-www-form-urlencoded only
     * i didnt want to pull `curl` just for encoding url
     * https://stackoverflow.com/questions/154536/encode-decode-urls-in-c
     */
    std::string encodeUrl(std::string const& input) {
        std::ostringstream out;

        out << std::hex << std::uppercase;

        for (auto ch : input) {
            auto c = static_cast<unsigned char>(ch);
            // unreserved set
            if (
                (c >= 'a' && c <= 'z') ||
                (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.'
            ) {
                out << ch;
                // form encoding: space -> '+'
            } else if (c == ' ') {
                out << '+';
            } else {
                // percent escape
                out << '%' << std::setw(2) << std::setfill('0') << static_cast<int>(c);
            }
        }

        return out.str();
    }

    // finds "key":"value" in body and returns value
    std::optional<std::string> jsonString(std::string const& body, char const* key) {
        auto needle = "\"" + std::string(key) + "\"";
        auto at = body.find(needle);

        if (at == std::string::npos) return std::nullopt;

        // skip key + colon
        at = body.find(':', at + needle.size());
        if (at == std::string::npos) return std::nullopt;

        ++at;

        // skip ws before opening quote
        while (at < body.size() && std::isspace(static_cast<unsigned char>(body[at]))) ++at;

        // not a string
        if (at >= body.size() || body[at] != '"') return std::nullopt;

        ++at;

        std::string val;

        for (; at < body.size(); ++at) {
            auto ch = body[at];

            if (ch == '\\') {
                if (at + 1 >= body.size()) break; // truncated escape -> bail

                auto next = body[++at];

                switch (next) {
                    case '"': val.push_back('"'); break;
                    case '\\': val.push_back('\\'); break;
                    case 'n': val.push_back(' '); break; // newlines collapse to spaces
                    case 't': val.push_back(' '); break; // ^

                    // todo: unicode escape currenlty shit.
                    // better to parse \uXXXX
                    default: val.push_back(next); break;
                }

                continue;
            }

            if (ch == '"') return val; // closing quote -> done

            val.push_back(ch);
        }

        // didnt find closing quote -> treated as missing
        return std::nullopt;
    }

    // skip to `marker` first. grabs fields inside first data[] entry
    std::optional<std::string> jsonStringAfter(std::string const& body, char const* marker, char const* key) {
		auto at = body.find(marker);
		if (at == std::string::npos) return std::nullopt;

        // substr makes copy which isnt good for big responses
        // could fix but eh
		return jsonString(body.substr(at), key);
	}

    // finds "key"<number>
    // negatives are fine
    std::optional<int> jsonInt(std::string const& body, char const* key) {
        auto needle = "\"" + std::string(key) + "\"";
		auto at = body.find(needle);

        if (at == std::string::npos) return std::nullopt;

        at = body.find(':', at + needle.size());
        if (at == std::string::npos) return std::nullopt;

        ++at;

        while (at < body.size() && std::isspace(static_cast<unsigned char>(body[at]))) ++at;

        auto start = at;

        // minus if negative
        if (at < body.size() && body[at] == '-') ++at;

        while (at < body.size() && std::isdigit(static_cast<unsigned char>(body[at]))) ++at;

        // no digits after colon
        if (start == at) return std::nullopt;

        try { return std::stoi(body.substr(start, at - start)); }
        catch (...) { return std::nullopt; } // i read somewhere on the gode docs that this isnt allowed. oh well. womp womp
    }

    // "key":true/false
    std::optional<bool> jsonBool(std::string const& body, char const* key) {
        auto needle = "\"" + std::string(key) + "\"";
		auto at = body.find(needle);
        
        if (at == std::string::npos) return std::nullopt;

        at = body.find(':', at + needle.size());
        if (at == std::string::npos) return std::nullopt;

        ++at;

        while (at < body.size() && std::isspace(static_cast<unsigned char>(body[at]))) ++at;

        // return 0 on match
        if (body.compare(at, 4, "true") == 0) return true;
        if (body.compare(at, 5, "false") == 0) return false;

        return std::nullopt;
    }

    std::int64_t unixTimeNow() { return duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

    // only for logging atm
    std::string timeToString() { return std::to_string(unixTimeNow()); }

} // namespace twint::util