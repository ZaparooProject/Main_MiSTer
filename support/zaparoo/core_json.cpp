#include "core_json.h"

#include <stdlib.h>
#include <string.h>

namespace zaparoo_core_json {

static const int s_default_port = 7497;

static size_t skip_space(const std::string &s, size_t i)
{
	while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
	return i;
}

// Index just past the string starting at i, or npos when it never closes.
static size_t skip_string(const std::string &s, size_t i)
{
	for (i++; i < s.size(); i++)
	{
		if (s[i] == '\\') i++;
		else if (s[i] == '"') return i + 1;
	}
	return std::string::npos;
}

static size_t skip_value(const std::string &s, size_t i)
{
	if (i >= s.size()) return std::string::npos;
	if (s[i] == '"') return skip_string(s, i);
	if (s[i] == '{' || s[i] == '[')
	{
		int depth = 0;
		while (i < s.size())
		{
			if (s[i] == '"')
			{
				i = skip_string(s, i);
				if (i == std::string::npos) return i;
				continue;
			}
			if (s[i] == '{' || s[i] == '[') depth++;
			else if ((s[i] == '}' || s[i] == ']') && !--depth) return i + 1;
			i++;
		}
		return std::string::npos;
	}
	size_t end = s.find_first_of(",}] \t\r\n", i);
	return (end == i) ? std::string::npos : end;
}

bool member(const std::string &object, const char *key, std::string *value)
{
	size_t i = skip_space(object, 0);
	if (i >= object.size() || object[i] != '{') return false;
	i++;

	for (;;)
	{
		i = skip_space(object, i);
		if (i >= object.size() || object[i] != '"') return false;
		size_t end = skip_string(object, i);
		if (end == std::string::npos) return false;
		bool found = !object.compare(i + 1, end - i - 2, key);

		i = skip_space(object, end);
		if (i >= object.size() || object[i] != ':') return false;
		i = skip_space(object, i + 1);
		end = skip_value(object, i);
		if (end == std::string::npos) return false;
		if (found)
		{
			*value = object.substr(i, end - i);
			return true;
		}

		i = skip_space(object, end);
		if (i >= object.size() || object[i] != ',') return false;
		i++;
	}
}

bool is_text(const std::string &value)
{
	return value.size() > 2 && value[0] == '"' && value[value.size() - 1] == '"';
}

std::string display(const std::string &value)
{
	std::string out;
	if (!is_text(value)) return out;

	size_t end = value.size() - 1;
	for (size_t i = 1; i < end; i++)
	{
		unsigned char c = value[i];
		if (c == '\\' && i + 1 < end)
		{
			c = value[++i];
			if (c == 'u')
			{
				unsigned long code = strtoul(value.substr(i + 1, 4).c_str(), NULL, 16);
				i += 4;
				// The second half of a surrogate pair is the same character.
				if (code >= 0xDC00 && code <= 0xDFFF) continue;
				out += (code >= 32 && code < 127) ? (char)code : '?';
			}
			else if (c == '"' || c == '\\' || c == '/') out += (char)c;
			else out += ' ';
			continue;
		}
		// UTF-8 continuation bytes belong to the character already written.
		if ((c & 0xC0) == 0x80) continue;
		out += (c >= 32 && c < 127) ? (char)c : '?';
	}
	return out;
}

bool http_body(const std::string &response, std::string *body)
{
	if (response.size() < 13 || response.compare(0, 7, "HTTP/1.") || response.compare(8, 5, " 200 ")) return false;
	size_t end = response.find("\r\n\r\n");
	if (end == std::string::npos) return false;
	*body = response.substr(end + 4);
	return true;
}

int api_port(const std::string &toml)
{
	bool service = false;
	size_t i = 0;
	while (i < toml.size())
	{
		size_t eol = toml.find('\n', i);
		if (eol == std::string::npos) eol = toml.size();
		std::string line = toml.substr(i, eol - i);
		i = eol + 1;

		size_t start = line.find_first_not_of(" \t");
		if (start == std::string::npos) continue;
		line.erase(0, start);
		if (line[0] == '[')
		{
			service = !line.compare(0, 9, "[service]");
			continue;
		}
		if (!service || line.compare(0, 8, "api_port")) continue;

		size_t eq = line.find_first_not_of(" \t", 8);
		if (eq == std::string::npos || line[eq] != '=') continue;
		long port = strtol(line.c_str() + eq + 1, NULL, 10);
		return (port > 0 && port <= 65535) ? (int)port : s_default_port;
	}
	return s_default_port;
}

}
