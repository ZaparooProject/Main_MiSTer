#include "token_write.h"
#include "core_json.h"
#include "osd.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

using namespace zaparoo_core_json;

// Core's data directory is fixed to the SD card, whatever the storage root is.
static const char s_core_script[] = "/media/fat/Scripts/zaparoo.sh";
static const char s_core_config[] = "/media/fat/zaparoo/config.toml";

// Core waits 30 seconds for a token and ends the request after 45.
static const uint64_t s_write_timeout = 50000;
static const uint64_t s_request_timeout = 10000;
static const uint64_t s_cancel_repeat = 200;
static const uint64_t s_page_timeout = 2000;
static const uint64_t s_abort_timeout = 2000;
static const size_t s_response_max = 256 * 1024;

enum write_state
{
	WRITE_BUSY,
	WRITE_WAITING,
	WRITE_DONE,
	WRITE_NO_GAME,
	WRITE_NO_READER,
	WRITE_NO_CORE,
	WRITE_FAILED,
};

// All below is shared with the thread and guarded by the mutex, except
// s_drawn and s_open, which only the OSD uses. s_run numbers the page visits: a thread
// working for an older one has been cancelled and may not publish.
static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool s_thread = false;
static bool s_wanted = false;
static uint32_t s_run = 0;
static uint64_t s_ticked = 0;
static write_state s_state = WRITE_BUSY;
static std::string s_name;
static uint32_t s_changes = 0;
static uint32_t s_drawn = 0;
static bool s_open = false;

static uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static bool cancelled(uint32_t run)
{
	pthread_mutex_lock(&s_mutex);
	bool res = s_run != run || now_ms() - s_ticked > s_page_timeout;
	pthread_mutex_unlock(&s_mutex);
	return res;
}

static void publish(uint32_t run, write_state state, const std::string &name)
{
	pthread_mutex_lock(&s_mutex);
	if (s_run == run)
	{
		s_state = state;
		s_name = name;
		s_changes++;
	}
	pthread_mutex_unlock(&s_mutex);
}

static int core_port(void)
{
	std::string toml;
	FILE *f = fopen(s_core_config, "re");
	if (f)
	{
		char buf[1024];
		size_t len;
		while (toml.size() < s_response_max && (len = fread(buf, 1, sizeof(buf), f)) > 0) toml.append(buf, len);
		fclose(f);
	}
	return api_port(toml);
}

// HTTP/1.0 so that Core answers with a plain body and closes the connection;
// it would use a chunked one for 1.1.
static int http_send(int port, const std::string &body)
{
	int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0) return -1;

	struct timeval timeout = { 2, 0 };
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

	struct sockaddr_in addr = {};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(port);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

	char header[160];
	snprintf(header, sizeof(header), "POST /api/v0.1 HTTP/1.0\r\nHost: 127.0.0.1:%d\r\n"
		"Content-Type: application/json\r\nContent-Length: %u\r\n\r\n", port, (unsigned)body.size());
	std::string request = header + body;

	bool ok = !connect(fd, (struct sockaddr *)&addr, sizeof(addr));
	for (size_t sent = 0; ok && sent < request.size();)
	{
		ssize_t len = send(fd, request.data() + sent, request.size() - sent, MSG_NOSIGNAL);
		if (len <= 0) ok = false;
		else sent += len;
	}
	if (ok) return fd;

	close(fd);
	return -1;
}

static std::string rpc(const char *method, const std::string &params)
{
	std::string body = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"";
	body += method;
	body += "\"";
	if (!params.empty()) body += ",\"params\":" + params;
	return body + "}";
}

static void send_cancel(int port)
{
	int fd = http_send(port, rpc("readers.write.cancel", ""));
	if (fd < 0) return;

	// Wait for the answer: Core drops a request whose client hangs up.
	struct pollfd pfd = { fd, POLLIN, 0 };
	poll(&pfd, 1, 1000);
	close(fd);
}

// Sends a request and reads the whole answer. A write goes on in Core when its
// connection closes, so a cancelled one is told to stop and then waited for.
// The cancel is repeated because Core ignores it until the reader has started
// waiting for a token. An answer that has already arrived is read first: that
// write is over, and Core's cancel would hit whichever one came next.
static bool call(uint32_t run, int port, const std::string &body, bool is_write, std::string *answer)
{
	int fd = http_send(port, body);
	if (fd < 0) return false;

	std::string response;
	uint64_t start = now_ms(), last_cancel = 0;
	bool complete = false;

	while (now_ms() - start < (is_write ? s_write_timeout : s_request_timeout))
	{
		bool stop = cancelled(run) && now_ms() - last_cancel >= s_cancel_repeat;
		struct pollfd pfd = { fd, POLLIN, 0 };
		if (poll(&pfd, 1, stop ? 0 : 50) <= 0)
		{
			if (!stop) continue;
			if (!is_write) break;
			send_cancel(port);
			last_cancel = now_ms();
			continue;
		}

		char buf[2048];
		ssize_t len = recv(fd, buf, sizeof(buf), 0);
		if (len <= 0)
		{
			complete = !len;
			break;
		}
		response.append(buf, len);
		if (response.size() > s_response_max) break;
	}

	close(fd);
	return complete && http_body(response, answer);
}

static void write_game(uint32_t run)
{
	int port = core_port();
	std::string answer, value, script, name, category;

	if (!call(run, port, rpc("media.active", ""), false, &answer))
	{
		publish(run, WRITE_NO_CORE, "");
		return;
	}
	if (!member(answer, "result", &value))
	{
		printf("token_write: media.active: %s\n", answer.c_str());
		publish(run, WRITE_FAILED, "");
		return;
	}
	if (value == "null")
	{
		publish(run, WRITE_NO_GAME, "");
		return;
	}

	if (member(value, "mediaName", &name)) name = display(name);
	if (!member(value, "zapScript", &script) || !is_text(script))
	{
		printf("token_write: no ZapScript for the running game\n");
		publish(run, WRITE_FAILED, name);
		return;
	}
	if (cancelled(run)) return;
	publish(run, WRITE_WAITING, name);

	if (!call(run, port, rpc("readers.write", "{\"text\":" + script + "}"), true, &answer))
	{
		publish(run, WRITE_NO_CORE, name);
		return;
	}
	if (!member(answer, "error", &value))
	{
		publish(run, WRITE_DONE, name);
		return;
	}

	printf("token_write: readers.write: %s\n", value.c_str());
	bool no_reader = member(value, "data", &value) && member(value, "category", &category) &&
		category == "\"not_found\"";
	publish(run, no_reader ? WRITE_NO_READER : WRITE_FAILED, name);
}

static void *write_thread(void *)
{
	pthread_mutex_lock(&s_mutex);
	while (s_wanted)
	{
		s_wanted = false;
		uint32_t run = s_run;
		pthread_mutex_unlock(&s_mutex);
		write_game(run);
		pthread_mutex_lock(&s_mutex);
	}
	s_thread = false;
	pthread_mutex_unlock(&s_mutex);
	return NULL;
}

bool zaparoo_core_installed(void)
{
	return !access(s_core_script, X_OK);
}

void token_write_page_enter(void)
{
	pthread_mutex_lock(&s_mutex);
	s_run++;
	s_wanted = true;
	s_open = true;
	s_ticked = now_ms();
	s_state = WRITE_BUSY;
	s_name.clear();
	s_changes++;

	// A thread still ending an earlier write picks this one up afterwards.
	if (!s_thread)
	{
		pthread_t thread;
		s_thread = !pthread_create(&thread, NULL, write_thread, NULL);
		if (s_thread) pthread_detach(thread);
		else
		{
			s_wanted = false;
			s_state = WRITE_FAILED;
		}
	}
	pthread_mutex_unlock(&s_mutex);
}

void token_write_page_watch(bool open)
{
	if (!s_open) return;
	s_open = open;

	pthread_mutex_lock(&s_mutex);
	if (open) s_ticked = now_ms();
	else
	{
		s_run++;
		s_wanted = false;
	}
	pthread_mutex_unlock(&s_mutex);
}

void token_write_abort(void)
{
	token_write_page_watch(false);
	for (uint64_t start = now_ms(); now_ms() - start < s_abort_timeout;)
	{
		pthread_mutex_lock(&s_mutex);
		bool busy = s_thread;
		pthread_mutex_unlock(&s_mutex);
		if (!busy) return;
		usleep(10000);
	}
}

bool token_write_page_changed(void)
{
	pthread_mutex_lock(&s_mutex);
	bool changed = s_changes != s_drawn;
	pthread_mutex_unlock(&s_mutex);
	return changed;
}

// Writes text over at most two rows, breaking at a space where there is one.
static int write_wrapped(int m, const std::string &text)
{
	const size_t width = 26;
	size_t start = 0;
	for (int row = 0; row < 2 && start < text.size(); row++)
	{
		size_t len = text.size() - start, next = text.size();
		if (len > width)
		{
			size_t space = text.rfind(' ', start + width);
			bool at_space = !row && space != std::string::npos && space > start;
			len = at_space ? space - start : width;
			next = at_space ? space + 1 : start + width;
		}
		OsdWrite(m++, (" " + text.substr(start, len)).c_str());
		start = next;
	}
	return m;
}

void token_write_page_render(int menusub, uint64_t *menumask)
{
	pthread_mutex_lock(&s_mutex);
	write_state state = s_state;
	std::string name = s_name;
	s_drawn = s_changes;
	pthread_mutex_unlock(&s_mutex);

	OsdSetSize(16);
	OsdSetTitle("Write token", 0);
	*menumask = 1;

	int m = 0;
	OsdWrite(m++, "");
	if (!name.empty())
	{
		m = write_wrapped(m, name);
		OsdWrite(m++, "");
	}

	switch (state)
	{
	case WRITE_BUSY:
		OsdWrite(m++, " Please wait...");
		break;
	case WRITE_WAITING:
		OsdWrite(m++, " Hold a token on the reader");
		break;
	case WRITE_DONE:
		OsdWrite(m++, " Token written");
		break;
	case WRITE_NO_GAME:
		OsdWrite(m++, " No game is running");
		break;
	case WRITE_NO_READER:
		OsdWrite(m++, " No reader connected");
		break;
	case WRITE_NO_CORE:
		OsdWrite(m++, " Zaparoo isn't responding");
		break;
	case WRITE_FAILED:
		OsdWrite(m++, " Token write failed");
		OsdWrite(m++, "");
		m = write_wrapped(m, "Check the token isn't locked.");
		break;
	}

	while (m < OsdGetSize() - 1) OsdWrite(m++, "");
	bool open = state == WRITE_BUSY || state == WRITE_WAITING;
	OsdWrite(15, open ? "           cancel" : "            back", menusub == 0);
}
