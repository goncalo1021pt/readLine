#include "fake_terminal.h"
#include "input.h"
#include "terminal.h"
#include "test.h"
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/time.h>

typedef struct s_pipe {
	int out;
	t_input input;
} t_pipe;

static t_pipe open_pipe(void) {
	int ends[2];

	CHECK_INT(pipe(ends), 0);
	return (t_pipe){.out = ends[1], .input = ftrl_input_new(ends[0])};
}

static void close_pipe(t_pipe *p) {
	if (p->out >= 0)
		close(p->out);
	close(p->input.fd);
	ftrl_input_free(&p->input);
}

static void type(const t_pipe *p, const char *bytes) {
	CHECK(ft_write_all(p->out, bytes, strlen(bytes)) >= 0);
}

static void expect_key(t_pipe *p, t_key_type key_type, unsigned int modifiers, uint32_t code) {
	t_key key = {0};

	if (!CHECK_INT(ftrl_input_next(&p->input, &key), INPUT_KEY))
		return;
	CHECK_INT(key.type, key_type);
	CHECK_INT(key.modifiers, modifiers);
	CHECK_INT(key.code, code);
}

static void expect_paste(t_pipe *p, const char *text) {
	expect_key(p, KEY_PASTE, 0, 0);
	CHECK_STR(ft_str_cstr(&p->input.paste), text);
}

/* many keys in a single write, which the old version took as one */
static void test_keys_together(void) {
	t_pipe p = open_pipe();

	type(&p, "hello world\x1b[Da\xc3\xa3\x1b[3~\x01\r");
	for (const char *c = "hello world"; *c; c++)
		expect_key(&p, KEY_CHAR, 0, (uint32_t)*c);
	expect_key(&p, KEY_LEFT, 0, 0);
	expect_key(&p, KEY_CHAR, 0, 'a');
	expect_key(&p, KEY_CHAR, 0, 0xe3);
	expect_key(&p, KEY_DELETE, 0, 0);
	expect_key(&p, KEY_CHAR, KEY_CTRL, 'a');
	expect_key(&p, KEY_ENTER, 0, 0);
	close_pipe(&p);
}

/* what comes after a key is left for whoever reads next */
static void test_does_not_read_ahead(void) {
	t_pipe p = open_pipe();
	char rest[16] = "";

	type(&p, "\x1b[A\rfor cat");
	expect_key(&p, KEY_UP, 0, 0);
	expect_key(&p, KEY_ENTER, 0, 0);
	CHECK_INT(read(p.input.fd, rest, sizeof(rest) - 1), 7);
	CHECK_STR(rest, "for cat");
	close_pipe(&p);
}

static void test_escape_alone(void) {
	t_pipe p = open_pipe();

	type(&p, "\x1b");
	expect_key(&p, KEY_ESCAPE, 0, 0);
	type(&p, "[");
	expect_key(&p, KEY_CHAR, 0, '[');
	type(&p, "\xc3");
	expect_key(&p, KEY_UNKNOWN, 0, 0);
	type(&p, "\x1b[1;");
	expect_key(&p, KEY_UNKNOWN, 0, 0);
	type(&p, "a");
	expect_key(&p, KEY_CHAR, 0, 'a');
	close_pipe(&p);
}

static void test_paste(void) {
	t_pipe p = open_pipe();

	/* newlines, arrows and accents are all text */
	type(&p, "\x1b[200~ls\r\n\x1b[A\t\xc3\xa3\x1b[201~x");
	expect_paste(&p, "ls\r\n\x1b[A\t\xc3\xa3");
	expect_key(&p, KEY_CHAR, 0, 'x');
	type(&p, "\x1b[200~\x1b[201~\x1b[200~\x1b[201\x1b[201~");
	expect_paste(&p, "");
	expect_paste(&p, "\x1b[201");
	close_pipe(&p);
}

static void test_huge_unknown_sequence(void) {
	t_pipe p = open_pipe();
	char long_one[101];

	memset(long_one, '1', 100);
	memcpy(long_one, "\x1b[", 2);
	long_one[100] = '\0';
	type(&p, long_one);
	expect_key(&p, KEY_UNKNOWN, 0, 0);
	close_pipe(&p);
}

static void test_end_and_error(void) {
	t_pipe p = open_pipe();
	t_input bad = ftrl_input_new(-1);
	t_key key;

	type(&p, "a\x1b");
	close(p.out);
	p.out = -1;
	expect_key(&p, KEY_CHAR, 0, 'a');
	expect_key(&p, KEY_ESCAPE, 0, 0);
	CHECK_INT(ftrl_input_next(&p.input, &key), INPUT_EOF);
	CHECK_INT(ftrl_input_next(&p.input, &key), INPUT_EOF);
	close_pipe(&p);
	CHECK_INT(ftrl_input_next(&bad, &key), INPUT_ERROR);

	p = open_pipe();
	type(&p, "\x1b[200~text");
	malloc_fail_after(0);
	CHECK_INT(ftrl_input_next(&p.input, &key), INPUT_ERROR);
	malloc_fail_off();
	close_pipe(&p);
}

static void on_alarm(int signal) {
	(void)signal;
}

/* Waits for a key until a signal interrupts it. The signal repeats, in case the first one comes
 * before the wait has started. */
static void expect_interrupted(t_pipe *p) {
	const struct sigaction action = {.sa_handler = on_alarm};
	const struct itimerval often = {{.tv_usec = 20000}, {.tv_usec = 20000}};
	const struct itimerval never = {0};
	t_key key;

	sigaction(SIGALRM, &action, NULL);
	setitimer(ITIMER_REAL, &often, NULL);
	CHECK_INT(ftrl_input_next(&p->input, &key), INPUT_INTERRUPTED);
	setitimer(ITIMER_REAL, &never, NULL);
}

/* a signal in the middle of a paste or a key: it continues without losing anything */
static void test_signals(void) {
	t_pipe p = open_pipe();

	expect_interrupted(&p);
	type(&p, "\x1b[200~first ");
	expect_interrupted(&p);
	type(&p, "second\x1b[201~");
	expect_paste(&p, "first second");
	type(&p, "\x1b");
	expect_interrupted(&p);
	type(&p, "[A");
	expect_key(&p, KEY_UP, 0, 0);
	close_pipe(&p);
}

/* waits for input instead of failing */
static void test_non_blocking(void) {
	t_pipe p = open_pipe();

	fcntl(p.input.fd, F_SETFL, O_NONBLOCK);
	expect_interrupted(&p);
	type(&p, "a");
	expect_key(&p, KEY_CHAR, 0, 'a');
	close_pipe(&p);
}

static void test_real_terminal(void) {
	t_pty pty = pty_open(24, 80);
	t_terminal terminal;
	t_input input = ftrl_input_new(pty.terminal);
	t_key key;

	CHECK(ftrl_terminal_start(&terminal, pty.terminal, pty.terminal));
	pty_type(&pty, "\x03\r");
	CHECK_INT(ftrl_input_next(&input, &key), INPUT_KEY);
	CHECK_INT(key.code, 'c');
	CHECK_INT(key.modifiers, KEY_CTRL);
	CHECK_INT(ftrl_input_next(&input, &key), INPUT_KEY);
	CHECK_INT(key.type, KEY_ENTER);
	ftrl_terminal_stop(&terminal);
	ftrl_input_free(&input);
	pty_close(&pty);
}

int main(void) {
	RUN(test_keys_together);
	RUN(test_does_not_read_ahead);
	RUN(test_escape_alone);
	RUN(test_paste);
	RUN(test_huge_unknown_sequence);
	RUN(test_end_and_error);
	RUN(test_signals);
	RUN(test_non_blocking);
	RUN(test_real_terminal);
	return test_report("input");
}
