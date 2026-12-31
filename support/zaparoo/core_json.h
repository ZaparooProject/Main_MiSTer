#pragma once

#include <stddef.h>
#include <string>

// The few JSON and TOML reads needed to talk to Zaparoo Core. No MiSTer
// dependencies, so tests/core_json_test.cpp builds on a PC.
namespace zaparoo_core_json {

// Raw value of a direct member of a JSON object. Nested objects are skipped,
// never searched. A string value keeps its quotes and escapes, so it can be
// placed unchanged in another JSON document. False when the key is missing or
// the object is malformed before it is found.
bool member(const std::string &object, const char *key, std::string *value);

// True for a string value with at least one character in it.
bool is_text(const std::string &value);

// A raw string value as printable ASCII for the OSD. Characters its font does
// not have become '?'.
std::string display(const std::string &value);

// Body of a complete HTTP response with status 200, or false.
bool http_body(const std::string &response, std::string *body);

// api_port from the [service] section of Core's config.toml, or its default.
int api_port(const std::string &toml);

}
