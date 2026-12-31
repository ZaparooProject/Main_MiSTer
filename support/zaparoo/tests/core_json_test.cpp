// g++ -std=c++17 core_json_test.cpp ../core_json.cpp -o /tmp/core_json_test && /tmp/core_json_test
#include "../core_json.h"
#include <assert.h>
#include <stdio.h>

using namespace zaparoo_core_json;

static std::string get(const std::string &object, const char *key)
{
	std::string value;
	return member(object, key, &value) ? value : "<none>";
}

int main()
{
	// media.active with a game. The nested track must not supply a match.
	const std::string active = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"track\":{\"zapScript\":\"wrong\"},"
		"\"launcherControls\":[\"a}\",\"b\"],\"mediaId\":42,\"mediaName\":\"Tom \\u0026 \\\"Jerry\\\"\","
		"\"zapScript\":\"@SNES/Tom \\u0026 \\\"Jerry\\\"\"}}\n";
	std::string result = get(active, "result");
	assert(get(result, "zapScript") == "\"@SNES/Tom \\u0026 \\\"Jerry\\\"\"");
	assert(get(result, "mediaId") == "42");
	assert(display(get(result, "mediaName")) == "Tom & \"Jerry\"");
	assert(get(active, "zapScript") == "<none>");
	assert(get(active, "error") == "<none>");

	// No game, and a void success.
	assert(get("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":null}", "result") == "null");
	assert(get(" { \"result\" : null } ", "result") == "null");

	// Errors.
	const std::string error = get("{\"error\":{\"data\":{\"category\":\"not_found\"},"
		"\"message\":\"m\",\"code\":-32000},\"id\":2}", "error");
	assert(get(get(error, "data"), "category") == "\"not_found\"");

	// Malformed or cut short.
	for (size_t i = 0; i < active.find("}}\n"); i++) assert(get(active.substr(0, i), "result") == "<none>");
	assert(get("", "a") == "<none>");
	assert(get("{}", "a") == "<none>");
	assert(get("null", "a") == "<none>");
	assert(get("{\"a\":}", "a") == "<none>");
	assert(get("{\"a\":\"\\", "a") == "<none>");

	assert(is_text("\"a\"") && !is_text("\"\"") && !is_text("null") && !is_text("\""));
	assert(display("\"Pok\xC3\xA9mon\"") == "Pok?mon");
	assert(display("\"\\u00e9\\ud83d\\ude00\\n\\/\"") == "?? /");
	assert(display("\"\\u00\"") == "?");
	assert(display("null").empty());

	std::string body;
	assert(http_body("HTTP/1.0 200 OK\r\nA: b\r\n\r\n{}", &body) && body == "{}");
	assert(http_body("HTTP/1.1 200 OK\r\n\r\n", &body) && body.empty());
	assert(!http_body("HTTP/1.0 401 Unauthorized\r\n\r\n{}", &body));
	assert(!http_body("HTTP/1.0 200 OK\r\nA: b\r\n", &body));
	assert(!http_body("", &body));
	assert(!http_body("HTTP/1.", &body));

	assert(api_port("") == 7497);
	assert(api_port("[service]\napi_port = 8080\n") == 8080);
	assert(api_port("[service]\r\n  api_port=8080 # mine\r\n") == 8080);
	assert(api_port("[service]\napi_port = 0") == 7497);
	assert(api_port("[service]\napi_port = 99999") == 7497);
	assert(api_port("[service]\n# api_port = 1\napi_port_x = 2\n") == 7497);
	assert(api_port("[other]\napi_port = 1\n[service.x]\napi_port = 2\n[service]\napi_port = 3\n") == 3);

	puts("core_json: ok");
}
