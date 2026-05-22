#pragma once

#include <Geode/Geode.hpp>

#include <optional>
#include <string>

namespace twint::util {

	std::string trimText(std::string text);
	std::string cleanDisplay(std::string text, size_t maxLen);
	std::string encodeUrl(std::string const& input);

	std::optional<std::string> jsonString(std::string const& body, char const* key);
	std::optional<std::string> jsonStringAfter(std::string const& body, char const* marker, char const* key);
	std::optional<int> jsonInt(std::string const& body, char const* key);
	std::optional<bool> jsonBool(std::string const& body, char const* key);

	std::string timeToString();
	std::int64_t unixTimeNow();

} // twint::util