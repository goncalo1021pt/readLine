#include "fake_terminal.h"
#include "terminal.h"
#include "test.h"
#include <fcntl.h>
#include <poll.h>
#include <string.h>

#define QUIET_MS 50

static bool has_input(int fd) {
	struct pollfd poller = {.fd = fd, .events = POLLIN};

	return poll(&poller, 1, QUIET_MS) > 0;
}

static void check_reads(int fd, const char *expected) {
	char buf[64] = "";

	if (CHECK(has_input(fd)))
		CHECK(read(fd, buf, sizeof(buf) - 1) > 0);
	CHECK_STR(buf, expected);
}

static bool same_settings(const struct termios *a, const struct termios *b) {
	return a->c_iflag == b->c_iflag && a->c_oflag == b->c_oflag && a->c_cflag == b->c_cflag &&
	       a->c_lflag == b->c_lflag && memcmp(a->c_cc, b->c_cc, sizeof(a->c_cc)) == 0;
}

static void test_keys_arrive_at_once_and_unseen(void) {
	t_pty pty = pty_open(24, 80);
	t_terminal terminal;

	/* normally a line only arrives after Enter, and is shown */
	pty_type(&pty, "a");
	CHECK(!has_input(pty.terminal));
	CHECK_STR(pty_output(&pty, QUIET_MS), "a");

	/* what was typed before raw mode isn't lost */
	CHECK(ftrl_terminal_start(&terminal, pty.terminal, pty.terminal));
	check_reads(pty.terminal, "a");
	pty_type(&pty, "b");
	check_reads(pty.terminal, "b");
	/* Ctrl-C, D, J, Q, S, V, Z, Enter and Backspace are bytes like any other */
	pty_type(&pty, "\x03\x04\n\x11\x13\x16\x1a\r\x7f");
	check_reads(pty.terminal, "\x03\x04\n\x11\x13\x16\x1a\r\x7f");
	CHECK_STR(pty_output(&pty, QUIET_MS), "");
	ftrl_terminal_stop(&terminal);
	pty_close(&pty);
}

static void test_stop_restores_everything(void) {
	t_pty pty = pty_open(24, 80);
	t_terminal terminal;
	struct termios before, during, after;

	CHECK_INT(tcgetattr(pty.terminal, &before), 0);
	CHECK(ftrl_terminal_start(&terminal, pty.terminal, pty.terminal));
	tcgetattr(pty.terminal, &during);
	CHECK(!same_settings(&before, &during));
	ftrl_terminal_stop(&terminal);
	tcgetattr(pty.terminal, &after);
	CHECK(same_settings(&before, &after));

	/* a second stop doesn't undo what someone else changed since */
	after.c_lflag &= ~(tcflag_t)ECHO;
	tcsetattr(pty.terminal, TCSANOW, &after);
	ftrl_terminal_stop(&terminal);
	tcgetattr(pty.terminal, &during);
	CHECK(same_settings(&after, &during));
	pty_close(&pty);
}

static void test_not_a_terminal(void) {
	const int null = open("/dev/null", O_RDWR);
	t_terminal terminal;

	CHECK(!ftrl_terminal_start(&terminal, null, null));
	CHECK_INT(ftrl_terminal_size(&terminal).rows, 24);
	CHECK_INT(ftrl_terminal_size(&terminal).columns, 80);
	ftrl_terminal_stop(&terminal);
	close(null);
}

static void check_size(const t_terminal *terminal, size_t rows, size_t columns) {
	const t_size size = ftrl_terminal_size(terminal);

	CHECK_INT(size.rows, rows);
	CHECK_INT(size.columns, columns);
}

static void test_size(void) {
	t_pty pty = pty_open(30, 43);
	const t_terminal terminal = {.in = pty.terminal, .out = pty.terminal};

	check_size(&terminal, 30, 43);
	pty_resize(&pty, 10, 120);
	check_size(&terminal, 10, 120);
	pty_resize(&pty, 0, 0);
	check_size(&terminal, 24, 80);
	pty_close(&pty);
}

int main(void) {
	RUN(test_keys_arrive_at_once_and_unseen);
	RUN(test_stop_restores_everything);
	RUN(test_not_a_terminal);
	RUN(test_size);
	return test_report("terminal");
}
