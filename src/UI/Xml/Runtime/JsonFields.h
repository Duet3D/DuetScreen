/*
 * JsonFields.h
 *
 * Reading the fields of a bundle's JSON files (its manifest, widget files and layout files) the one way: a field may
 * be missing, or there with the wrong type, as a file edited by hand or restored from a backup may well have it.
 * nlohmann's value() throws when a field is there with another type; field() says so instead, so the file can be
 * reported as a load issue. A whole number too big for its field counts as another type, not as the value get() would
 * cut it down to.
 */

#pragma once

#include <algorithm>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace UI::Xml::JsonFields
{
	/** Whether `json` holds a T: text, a whole number that fits in T, true or false, or a list of text */
	template <typename T>
	bool holds(const nlohmann::json& json)
	{
		if constexpr (std::is_same_v<T, std::string>)
		{
			return json.is_string();
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			return json.is_boolean();
		}
		else if constexpr (std::is_same_v<T, std::vector<std::string>>)
		{
			return json.is_array() &&
				   std::all_of(json.begin(), json.end(), [](const nlohmann::json& item) { return item.is_string(); });
		}
		else
		{
			static_assert(std::is_integral_v<T>, "a field is text, a whole number, true or false, or a list of text");
			// One too big for T would be cut down to another value by get<T>()
			if (json.is_number_unsigned())
			{
				return std::in_range<T>(json.get<uint64_t>());
			}
			return json.is_number_integer() && std::in_range<T>(json.get<int64_t>());
		}
	}

	/** `json[key]` if it is a T; `fallback` if `json` has no `key`; nullopt if it has, but it isn't a T */
	template <typename T>
	std::optional<T> field(const nlohmann::json& json, std::string_view key, T fallback)
	{
		const auto it = json.find(key);
		if (it == json.end())
		{
			return fallback;
		}
		if (!holds<T>(*it))
		{
			return std::nullopt;
		}
		return it->template get<T>();
	}
} // namespace UI::Xml::JsonFields
