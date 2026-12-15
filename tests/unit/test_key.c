#include "key.h"
#include "test.h"
#include <string.h>

typedef struct s_case {
	const char *bytes;
	t_key key;
} t_case;

static const t_case g_cases[] = {
    /* text */
    {"a", {KEY_CHAR, 0, 'a'}},
    {"~", {KEY_CHAR, 0, '~'}},
    {" ", {KEY_CHAR, 0, ' '}},
    {"\xc3\xa3", {KEY_CHAR, 0, 0xe3}},
    {"\xe4\xb8\xad", {KEY_CHAR, 0, 0x4e2d}},
    {"\xf0\x9f\x98\x80", {KEY_CHAR, 0, 0x1f600}},
    /* control */
    {"\r", {KEY_ENTER, 0, 0}},
    {"\n", {KEY_ENTER, 0, 0}},
    {"\t", {KEY_TAB, 0, 0}},
    {"\x7f", {KEY_BACKSPACE, 0, 0}},
    {"\b", {KEY_BACKSPACE, 0, 0}},
    {"\x01", {KEY_CHAR, KEY_CTRL, 'a'}},
    {"\x1a", {KEY_CHAR, KEY_CTRL, 'z'}},
    {"\x1c", {KEY_CHAR, KEY_CTRL, '\\'}},
    {"\x1f", {KEY_CHAR, KEY_CTRL, '_'}},
    /* arrows and the like, as sent by different terminals */
    {"\x1b[A", {KEY_UP, 0, 0}},
    {"\x1b[B", {KEY_DOWN, 0, 0}},
    {"\x1b[C", {KEY_RIGHT, 0, 0}},
    {"\x1b[D", {KEY_LEFT, 0, 0}},
    {"\x1bOA", {KEY_UP, 0, 0}},
    {"\x1b[H", {KEY_HOME, 0, 0}},
    {"\x1b[F", {KEY_END, 0, 0}},
    {"\x1bOH", {KEY_HOME, 0, 0}},
    {"\x1bOF", {KEY_END, 0, 0}},
    {"\x1b[1~", {KEY_HOME, 0, 0}},
    {"\x1b[4~", {KEY_END, 0, 0}},
    {"\x1b[7~", {KEY_HOME, 0, 0}},
    {"\x1b[8~", {KEY_END, 0, 0}},
    {"\x1b[2~", {KEY_INSERT, 0, 0}},
    {"\x1b[3~", {KEY_DELETE, 0, 0}},
    {"\x1b[5~", {KEY_PAGE_UP, 0, 0}},
    {"\x1b[6~", {KEY_PAGE_DOWN, 0, 0}},
    {"\x1b[200~", {KEY_PASTE_START, 0, 0}},
    {"\x1bOM", {KEY_ENTER, 0, 0}},
    /* with modifiers */
    {"\x1b[1;5C", {KEY_RIGHT, KEY_CTRL, 0}},
    {"\x1b[1;3D", {KEY_LEFT, KEY_ALT, 0}},
    {"\x1b[1;2A", {KEY_UP, KEY_SHIFT, 0}},
    {"\x1b[1;8B", {KEY_DOWN, KEY_SHIFT | KEY_ALT | KEY_CTRL, 0}},
    {"\x1b[3;5~", {KEY_DELETE, KEY_CTRL, 0}},
    {"\x1b[Z", {KEY_TAB, KEY_SHIFT, 0}},
    {"\x1bOc", {KEY_RIGHT, KEY_CTRL, 0}},
    {"\x1b\x62", {KEY_CHAR, KEY_ALT, 'b'}},
    {"\x1b\xc3\xa3", {KEY_CHAR, KEY_ALT, 0xe3}},
    {"\x1b\x7f", {KEY_BACKSPACE, KEY_ALT, 0}},
    {"\x1b\r", {KEY_ENTER, KEY_ALT, 0}},
    {"\x1b\x08", {KEY_BACKSPACE, KEY_ALT, 0}},
    {"\x1b\x01", {KEY_CHAR, KEY_ALT | KEY_CTRL, 'a'}},
    {"\x1b\x1b[C", {KEY_RIGHT, KEY_ALT, 0}},
    /* swallowed whole, so that no piece ends up in the text */
    {"\x1b[15~", {KEY_UNKNOWN, 0, 0}},
    {"\x1bOP", {KEY_UNKNOWN, 0, 0}},
    {"\x1b[[A", {KEY_UNKNOWN, 0, 0}},
    {"\x1b[?1;2c", {KEY_UNKNOWN, 0, 0}},
    {"\x1b[1;2;3;4A", {KEY_UNKNOWN, 0, 0}},
    {"\x1b[99999999999999999999~", {KEY_UNKNOWN, 0, 0}},
    /* 2^32 + 3: must not wrap around to 3, which is Delete */
    {"\x1b[4294967299~", {KEY_UNKNOWN, 0, 0}},
    {"\x1b[12;40R", {KEY_UNKNOWN, 0, 0}},
    {"\xc2\x85", {KEY_UNKNOWN, 0, 0}},
};

static void check_key(const t_key *key, const t_key *expected) {
	CHECK_INT(key->type, expected->type);
	CHECK_INT(key->modifiers, expected->modifiers);
	CHECK_INT(key->code, expected->code);
}

/* Each key is recognised at its last byte: not before, and whatever comes next */
static void test_known_keys(void) {
	for (size_t i = 0; i < sizeof(g_cases) / sizeof(*g_cases); i++) {
		const size_t len = strlen(g_cases[i].bytes);
		char followed[64];
		t_key key;

		for (size_t part = 0; part < len; part++)
			CHECK_INT(ftrl_key_decode(g_cases[i].bytes, part, false, &key), 0);
		CHECK_INT(ftrl_key_decode(g_cases[i].bytes, len, false, &key), len);
		check_key(&key, &g_cases[i].key);
		snprintf(followed, sizeof(followed), "%sx", g_cases[i].bytes);
		CHECK_INT(ftrl_key_decode(followed, len + 1, false, &key), len);
		check_key(&key, &g_cases[i].key);
	}
}

static void check_complete(const char *bytes, size_t size, t_key expected) {
	t_key key;

	CHECK_INT(ftrl_key_decode(bytes, strlen(bytes), true, &key), size);
	check_key(&key, &expected);
}

/* what could have been longer, but nothing else came */
static void test_nothing_else_comes(void) {
	check_complete("\x1b", 1, (t_key){KEY_ESCAPE, 0, 0});
	check_complete("\x1b\x1b", 1, (t_key){KEY_ESCAPE, 0, 0});
	check_complete("\x1b[", 2, (t_key){KEY_CHAR, KEY_ALT, '['});
	check_complete("\x1bO", 2, (t_key){KEY_CHAR, KEY_ALT, 'O'});
	check_complete("\x1b[1;", 4, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\xc3", 1, (t_key){KEY_UNKNOWN, 0, 0});
}

/* a broken key doesn't take the next one with it */
static void test_broken_sequences(void) {
	check_complete("\xff"
	               "a",
	               1, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\xc3"
	               "a",
	               1, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\x1b[1\r", 3, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\x1b[\x1b[A", 2, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\x1bO\r", 2, (t_key){KEY_UNKNOWN, 0, 0});
	check_complete("\x1b\x1bx", 1, (t_key){KEY_ESCAPE, 0, 0});
}

/* any bytes at all: never reads or uses more than there is, and always moves on at the end */
static void test_random_bytes(void) {
	const char likely[] = "\x1b\x1b[[OO;;0123459~ABab\xc3\xa3\xf0\x9f\x7f\r";
	bool ok = true;

	srand(42);
	for (int round = 0; ok && round < 50000; round++) {
		const size_t len = 1 + (size_t)rand() % 10;
		char *bytes = malloc(len);
		t_key key;
		size_t size;

		for (size_t i = 0; i < len; i++)
			bytes[i] =
			    rand() % 8 ? likely[(size_t)rand() % (sizeof(likely) - 1)] : (char)(rand() % 256);
		size = ftrl_key_decode(bytes, len, true, &key);
		ok = size >= 1 && size <= len;
		size = ftrl_key_decode(bytes, len, false, &key);
		ok = ok && size <= len;
		free(bytes);
	}
	CHECK(ok);
}

int main(void) {
	RUN(test_known_keys);
	RUN(test_nothing_else_comes);
	RUN(test_broken_sequences);
	RUN(test_random_bytes);
	return test_report("key");
}
