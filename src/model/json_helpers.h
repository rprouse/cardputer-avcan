/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <initializer_list>
#include <string>

// Lenient accessors for forecast APIs, where any field may be missing or null.
namespace model::json_helpers {

using nlohmann::json;

// Follows a chain of object keys; nullptr when any step is missing or not an object.
inline const json* find(const json& root, std::initializer_list<const char*> path) {
    const json* node = &root;
    for (const char* key : path) {
        if (!node->is_object()) {
            return nullptr;
        }
        const auto it = node->find(key);
        if (it == node->end()) {
            return nullptr;
        }
        node = &*it;
    }
    return node;
}

inline std::string string_at(const json& root, std::initializer_list<const char*> path) {
    const json* node = find(root, path);
    return node && node->is_string() ? node->get<std::string>() : std::string{};
}

inline const json& array_at(const json& root, std::initializer_list<const char*> path) {
    static const json kEmpty = json::array();
    const json* node = find(root, path);
    return node && node->is_array() ? *node : kEmpty;
}

// A number, or a string holding one (APIs send sizes as "1.0"); 0 otherwise.
inline double number_of(const json* node) {
    if (!node) {
        return 0;
    }
    if (node->is_number()) {
        return node->get<double>();
    }
    if (node->is_string()) {
        return std::atof(node->get_ref<const std::string&>().c_str());
    }
    return 0;
}

} // namespace model::json_helpers
