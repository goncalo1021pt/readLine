#include "render.h"
#include "screen.h"
#include "test.h"
#include <fcntl.h>
#include <string.h>

/* A renderer connected to an emulated screen */
typedef struct s_session {
	t_render render;
	t_screen screen;
	int from_render;
	t_size size;
} t_session;

static void update_screen(t_session *s) {
	char buf[4096];
	ssize_t count;

	while ((count = read(s->from_render, buf, sizeof(buf))) > 0)
		screen_feed(&s->screen, buf, (size_t)count);
	CHECK(s->screen.error == NULL);
	CHECK(s->screen.cursor_shown);
}

static void open_session(t_session *s, size_t rows, size_t columns) {
	int ends[2];

	CHECK_INT(pipe(ends), 0);
	fcntl(ends[0], F_SETFL, O_NONBLOCK);
	s->from_render = ends[0];
	s->render = ftrl_render_new(ends[1]);
	s->size = (t_size){rows, columns};
	screen_init(&s->screen, rows, columns);
}

static void close_session(t_session *s) {
	close(s->from_render);
	close(s->render.out);
	ftrl_render_free(&s->render);
}

static void draw(t_session *s, const char *prompt, const char *text, size_t cursor) {
	const t_view view = {prompt, text, strlen(text), cursor};

	CHECK(ftrl_render_draw(&s->render, &view, s->size));
	update_screen(s);
}

static void check_cursor(const t_session *s, size_t row, size_t column) {
	CHECK_INT(s->screen.row, row);
	CHECK_INT(s->screen.column, column);
}

static void test_simple(void) {
	t_session s;

	open_session(&s, 5, 20);
	draw(&s, "$ ", "", 0);
	CHECK_STR(screen_row(&s.screen, 0), "$");
	check_cursor(&s, 0, 2);
	draw(&s, "$ ", "hello", 5);
	CHECK_STR(screen_row(&s.screen, 0), "$ hello");
	check_cursor(&s, 0, 7);
	/* the old version left the cursor at the end */
	draw(&s, "$ ", "heXllo", 3);
	CHECK_STR(screen_row(&s.screen, 0), "$ heXllo");
	check_cursor(&s, 0, 5);
	draw(&s, "$ ", "h", 1);
	CHECK_STR(screen_row(&s.screen, 0), "$ h");
	check_cursor(&s, 0, 3);
	close_session(&s);
}

static void test_wrapping(void) {
	t_session s;

	open_session(&s, 5, 5);
	draw(&s, "$ ", "abc", 3);
	/* exactly full: the cursor already goes to the next row */
	CHECK_STR(screen_row(&s.screen, 0), "$ abc");
	check_cursor(&s, 1, 0);
	draw(&s, "$ ", "abcdefgh", 8);
	CHECK_STR(screen_row(&s.screen, 1), "defgh");
	check_cursor(&s, 2, 0);
	draw(&s, "$ ", "abcdefgh", 0);
	check_cursor(&s, 0, 2);
	/* the terminal knows that it's a single line */
	CHECK(s.screen.wrapped[0] && s.screen.wrapped[1]);
	draw(&s, "$ ", "a", 1);
	CHECK_STR(screen_row(&s.screen, 0), "$ a");
	CHECK_STR(screen_row(&s.screen, 1), "");
	close_session(&s);
}

static void test_special_characters(void) {
	t_session s;

	open_session(&s, 5, 5);
	/* a wide character doesn't fit in the last column */
	draw(&s, "", "abcd\xe4\xb8\xad", 4);
	CHECK_STR(screen_row(&s.screen, 0), "abcd");
	CHECK_STR(screen_row(&s.screen, 1), "\xe4\xb8\xad");
	check_cursor(&s, 1, 0);
	draw(&s, "", "e\xcc\x81x", 3);
	CHECK_STR(screen_row(&s.screen, 0), "e\xcc\x81x");
	check_cursor(&s, 0, 1);
	draw(&s, "", "a\tb\x7f", 2);
	CHECK_STR(screen_row(&s.screen, 0), "a^Ib^");
	CHECK_STR(screen_row(&s.screen, 1), "?");
	check_cursor(&s, 0, 3);
	draw(&s, "", "a\nb\xff", 2);
	CHECK_STR(screen_row(&s.screen, 0), "a");
	CHECK_STR(screen_row(&s.screen, 1), "b\xef\xbf\xbd");
	check_cursor(&s, 1, 0);
	close_session(&s);
}

static void test_prompt_colours(void) {
	t_session s;

	open_session(&s, 5, 20);
	draw(&s, "\x1b[1;32muser\x1b[m$ ", "ls", 2);
	CHECK_STR(screen_row(&s.screen, 0), "user$ ls");
	check_cursor(&s, 0, 8);
	draw(&s, "\001\x1b[1;32m\002user\001\x1b[m\002$ ", "ls", 2);
	CHECK_STR(screen_row(&s.screen, 0), "user$ ls");
	check_cursor(&s, 0, 8);
	draw(&s, "\x1b]0;title\a$ ", "ls", 2);
	CHECK_STR(screen_row(&s.screen, 0), "$ ls");
	close_session(&s);
}

static void test_start_keeps_output(void) {
	t_session s;

	open_session(&s, 5, 10);
	screen_feed(&s.screen, "no newline", 4);
	CHECK(ftrl_render_start(&s.render, s.size));
	draw(&s, "$ ", "", 0);
	CHECK_STR(screen_row(&s.screen, 0), "no n%");
	CHECK_STR(screen_row(&s.screen, 1), "$");
	close_session(&s);

	open_session(&s, 5, 10);
	screen_feed(&s.screen, "line\r\n", 6);
	CHECK(ftrl_render_start(&s.render, s.size));
	draw(&s, "$ ", "", 0);
	CHECK_STR(screen_row(&s.screen, 0), "line");
	CHECK_STR(screen_row(&s.screen, 1), "$");
	check_cursor(&s, 1, 2);
	close_session(&s);
}

static void finish(t_session *s, const char *text, size_t cursor) {
	const t_view view = {"$ ", text, strlen(text), cursor};

	CHECK(ftrl_render_finish(&s->render, &view, s->size));
	update_screen(s);
}

static void test_finish(void) {
	t_session s;

	open_session(&s, 5, 5);
	finish(&s, "abcdef", 0);
	CHECK_STR(screen_row(&s.screen, 1), "def");
	check_cursor(&s, 2, 0);
	close_session(&s);

	/* a full row doesn't leave an empty one after it */
	open_session(&s, 5, 5);
	finish(&s, "abc", 1);
	check_cursor(&s, 1, 0);
	close_session(&s);
}

static void test_clear(void) {
	t_session s;

	open_session(&s, 4, 10);
	screen_feed(&s.screen, "one\r\ntwo\r\n", 10);
	draw(&s, "$ ", "text", 2);
	CHECK(ftrl_render_clear(&s.render));
	draw(&s, "$ ", "text", 2);
	CHECK_STR(screen_row(&s.screen, 0), "$ text");
	CHECK_STR(screen_row(&s.screen, 1), "");
	CHECK_STR(screen_row(&s.screen, 2), "");
	check_cursor(&s, 0, 4);
	close_session(&s);
}

static void test_taller_than_the_window(void) {
	t_session s;

	open_session(&s, 3, 4);
	draw(&s, "", "aaaabbbbccccddddee", 18);
	CHECK_STR(screen_row(&s.screen, 0), "cccc");
	CHECK_STR(screen_row(&s.screen, 2), "ee");
	check_cursor(&s, 2, 2);
	/* only scrolls when the cursor would go out */
	draw(&s, "", "aaaabbbbccccddddee", 9);
	CHECK_STR(screen_row(&s.screen, 0), "cccc");
	check_cursor(&s, 0, 1);
	draw(&s, "", "aaaabbbbccccddddee", 0);
	CHECK_STR(screen_row(&s.screen, 0), "aaaa");
	CHECK_STR(screen_row(&s.screen, 2), "cccc");
	check_cursor(&s, 0, 0);
	/* going down, the row of the cursor becomes the last one */
	draw(&s, "", "aaaabbbbccccddddee", 13);
	CHECK_STR(screen_row(&s.screen, 0), "bbbb");
	CHECK_STR(screen_row(&s.screen, 2), "dddd");
	check_cursor(&s, 2, 1);
	close_session(&s);
}

static void test_failures(void) {
	const t_view view = {"$ ", "text", 4, 4};
	const int full = open("/dev/full", O_WRONLY);
	t_render render = ftrl_render_new(full);
	t_size size = {24, 80};

	CHECK(!ftrl_render_start(&render, size));
	CHECK(!ftrl_render_draw(&render, &view, size));
	CHECK(!ftrl_render_finish(&render, &view, size));
	CHECK(!ftrl_render_clear(&render));
	ftrl_render_free(&render);
	malloc_fail_after(0);
	CHECK(!ftrl_render_draw(&render, &view, size));
	malloc_fail_off();
	ftrl_render_free(&render);
	close(full);
}

/* ---- What should be seen, worked out in a simpler way: all the rows as plain strings ---- */

#define MAX_LINES 400

typedef struct s_model {
	char lines[MAX_LINES][512];
	size_t row;
	size_t column;
	size_t columns;
	char *last; /* the line with the last character, for accents to join it */
	bool cursor_next;
	size_t cursor_row;
	size_t cursor_column;
} t_model;

static void model_next_row(t_model *m) {
	m->row++;
	m->column = 0;
}

/* the cursor goes where the next character that takes space is put */
static void model_mark_cursor(t_model *m) {
	if (!m->cursor_next)
		return;
	m->cursor_next = false;
	m->cursor_row = m->row;
	m->cursor_column = m->column;
}

static void model_put(t_model *m, const char *text, size_t width) {
	if (width == 0) {
		if (m->last)
			strcat(m->last, text);
		return;
	}
	if (m->column + width > m->columns)
		model_next_row(m);
	model_mark_cursor(m);
	strcat(m->lines[m->row], text);
	m->last = m->lines[m->row];
	m->column += width;
	if (m->column == m->columns)
		model_next_row(m);
}

static void model_text(t_model *m, const char *text, size_t cursor) {
	const size_t len = strlen(text);

	for (size_t i = 0; i < len;) {
		uint32_t code = 0;
		const int size = ft_utf8_decode(text + i, len - i, &code);
		char piece[5] = "";

		if (i == cursor)
			m->cursor_next = true;
		if (code == '\n') {
			model_mark_cursor(m);
			model_next_row(m);
			m->last = NULL;
		} else if (size == 1 && code < 0x20) {
			model_put(m, "^", 1);
			piece[0] = (char)(code + 0x40);
			model_put(m, piece, 1);
		} else if (size < 0 || ft_utf8_width(code) > (int)m->columns) {
			model_put(m, "\xef\xbf\xbd", 1);
		} else {
			memcpy(piece, text + i, (size_t)size);
			model_put(m, piece, (size_t)ft_utf8_width(code));
		}
		i += size > 0 ? (size_t)size : 1;
	}
	if (cursor == len)
		m->cursor_next = true;
	model_mark_cursor(m);
}

static const char *trim(char *line) {
	size_t len = strlen(line);

	while (len > 0 && line[len - 1] == ' ')
		line[--len] = '\0';
	return line;
}

static size_t g_line_rows; /* of the last draw */

/* The rows of the line are right, with nothing left below them, and what was above the line is
 * still there: `markers` lines that say m0, m1... */
static bool matches(const t_session *s, t_model *m, int markers) {
	const t_screen *screen = &s->screen;
	const size_t top = s->render.top;
	const size_t start = screen->row - (m->cursor_row - top);

	if (m->cursor_row < top || m->cursor_row >= top + s->size.rows || start >= s->size.rows)
		return false;
	if (screen->column != m->cursor_column || (top > 0 && start != 0))
		return false;
	for (size_t row = start; row < s->size.rows; row++) {
		const size_t line = top + row - start;

		if (strcmp(screen_row(screen, row), line <= m->row ? trim(m->lines[line]) : "") != 0)
			return false;
	}
	/* all of it is there, unless it doesn't fit */
	if (start > 0 && start + m->row >= s->size.rows)
		return false;
	for (size_t row = start; row > 0 && markers > 0; row--) {
		char marker[16];

		snprintf(marker, sizeof(marker), "m%d", --markers);
		if (strcmp(screen_row(screen, row - 1), marker) != 0)
			return false;
	}
	return true;
}

typedef struct s_prompt {
	const char *sent;
	const char *seen;
} t_prompt;

static const t_prompt g_prompts[] = {
    {"", ""},
    {"$ ", "$ "},
    {"\x1b[32ma long green one\x1b[m> ", "a long green one> "},
    {"\001\x1b[1m\002\xe4\xb8\xad\001\x1b[m\002 ", "\xe4\xb8\xad "},
    {"two\nlines> ", "two\nlines> "},
};

static const char *const g_pieces[] = {
    "a",  "b",  " ",    "word", "\xc3\xa3", "\xcc\x81", "\xe4\xb8\xad", "\xf0\x9f\x98\x80",
    "\n", "\t", "\x1b", "\xff"};

static size_t random_below(size_t limit) {
	return (size_t)rand() % limit;
}

/* a position where the cursor can be */
static size_t random_cursor(const char *text) {
	const size_t len = strlen(text);
	size_t at = 0;

	for (size_t steps = random_below(len + 1); steps > 0; steps--)
		at = ft_utf8_next(text, len, at);
	return random_below(3) ? at : len;
}

static void random_edit(char *text, size_t max) {
	const size_t len = strlen(text);
	const size_t at = random_cursor(text);
	const char *piece = g_pieces[random_below(sizeof(g_pieces) / sizeof(*g_pieces))];

	if (random_below(4) == 0 && at < len) {
		const size_t end = random_below(2) ? len : ft_utf8_next(text, len, at);

		memmove(text + at, text + end, len - end + 1);
	} else if (len + strlen(piece) < max) {
		memmove(text + at + strlen(piece), text + at, len - at + 1);
		memcpy(text + at, piece, strlen(piece));
	}
}

static bool draw_and_compare(t_session *s, const t_prompt *prompt, const char *text, size_t cursor,
                             int markers) {
	static t_model m;

	memset(&m, 0, sizeof(m));
	m.columns = s->size.columns;
	model_text(&m, prompt->seen, SIZE_MAX);
	model_text(&m, text, cursor);
	g_line_rows = m.row + 1;
	draw(s, prompt->sent, text, cursor);
	if (CHECK(matches(s, &m, markers)))
		return true;
	printf("     window %zux%zu, cursor byte %zu, text \"%s\"\n", s->size.rows, s->size.columns,
	       cursor, text);
	printf("     expected cursor %zu,%zu; screen has %zu,%zu and shows:\n", m.cursor_row,
	       m.cursor_column, s->screen.row, s->screen.column);
	for (size_t row = 0; row < s->size.rows; row++)
		printf("     |%s|\n", screen_row(&s->screen, row));
	return false;
}

/* Draws after each of many random edits. With `resizing`, the window also changes */
static void random_session(bool resizing) {
	static t_session s;
	const t_prompt *prompt = &g_prompts[random_below(sizeof(g_prompts) / sizeof(*g_prompts))];
	const size_t smallest = resizing ? 3 : 1;
	int markers = rand() % 10;
	char text[120] = "";
	size_t cursor = 0;
	bool ok = true;

	open_session(&s, 1 + random_below(9), smallest + random_below(20));
	if (s.size.columns < 3)
		markers = 0;
	for (int i = 0; i < markers; i++) {
		char line[16];

		snprintf(line, sizeof(line), "m%d\r\n", i);
		screen_feed(&s.screen, line, strlen(line));
	}
	CHECK(ftrl_render_start(&s.render, s.size));
	for (int i = 0; ok && i < 40; i++) {
		if (resizing && i > 0 && random_below(3) == 0) {
			const bool was_cut = g_line_rows > s.size.rows;

			s.size = (t_size){1 + random_below(9), smallest + random_below(20)};
			screen_resize(&s.screen, s.size.rows, s.size.columns);
			ok = draw_and_compare(&s, prompt, text, cursor, 0);
			/* when it doesn't fit, it starts at the top of the window */
			if (was_cut || g_line_rows > s.size.rows) {
				markers = 0;
				ok = ok && CHECK_INT(s.screen.row, s.render.cursor_row);
			}
		}
		random_edit(text, sizeof(text));
		cursor = random_cursor(text);
		ok = ok && draw_and_compare(&s, prompt, text, cursor, markers);
	}
	close_session(&s);
}

static void test_random_edits(void) {
	srand(42);
	for (int i = 0; i < 400; i++)
		random_session(false);
}

static void test_random_resizes(void) {
	srand(43);
	for (int i = 0; i < 400; i++)
		random_session(true);
}

int main(void) {
	RUN(test_simple);
	RUN(test_wrapping);
	RUN(test_special_characters);
	RUN(test_prompt_colours);
	RUN(test_start_keeps_output);
	RUN(test_finish);
	RUN(test_clear);
	RUN(test_taller_than_the_window);
	RUN(test_failures);
	RUN(test_random_edits);
	RUN(test_random_resizes);
	return test_report("render");
}
