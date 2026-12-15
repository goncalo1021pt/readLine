#include "render.h"

#define ESC          '\x1b'
#define REPLACEMENT  "\xef\xbf\xbd"
#define ERASE_ROW    "\x1b[K"
#define ERASE_BELOW  "\x1b[J"
#define ERASE_WINDOW "\x1b[H\x1b[2J"

/* Walks over the prompt and the text, keeping track of the row and column where each character
 * goes, and adds to `out` what has to be sent to draw the rows from `top` up to `bottom`.
 *
 * A full row moves on to the next one right away. Terminals don't: they wait at the last column
 * until there's another character. `waiting` says that the terminal is doing that.
 * Long lines are left for the terminal to wrap, instead of sending newlines, so that it knows
 * that they're a single line when it's resized or when text is copied from it. */
typedef struct s_walk {
	t_str *out;
	size_t columns;
	size_t top;
	size_t bottom;
	size_t row;
	size_t column;
	size_t cursor_row;
	size_t cursor_column;
	bool waiting;
	bool full;      /* the last character filled its row */
	bool rewrapped; /* follow what a resized terminal does with the text, instead of our rules */
	bool failed;
} t_walk;

static void send(t_walk *walk, const char *bytes, size_t size) {
	if (walk->out && !ft_str_append_n(walk->out, bytes, size))
		walk->failed = true;
}

static void send_text(t_walk *walk, const char *text) {
	send(walk, text, ft_strlen(text));
}

static void send_move(t_walk *walk, size_t distance, char direction) {
	if (distance > 0 && !ft_str_appendf(walk->out, "\x1b[%zu%c", distance, direction))
		walk->failed = true;
}

static bool is_visible(const t_walk *walk, size_t row) {
	return row >= walk->top && row < walk->bottom;
}

/* makes the terminal move on to the row where we already are. The space gets erased later */
static void stop_waiting(t_walk *walk) {
	if (walk->waiting && is_visible(walk, walk->row))
		send_text(walk, " \r");
	walk->waiting = false;
}

static void put_newline(t_walk *walk) {
	/* a newline after a full row leaves an empty one when we draw, but not when the terminal
	 * wraps the text again */
	if (walk->rewrapped && walk->full) {
		walk->full = false;
		return;
	}
	stop_waiting(walk);
	walk->full = false;
	if (is_visible(walk, walk->row)) {
		send_text(walk, ERASE_ROW);
		if (is_visible(walk, walk->row + 1))
			send_text(walk, "\r\n");
	}
	walk->row++;
	walk->column = 0;
}

static bool fits(const t_walk *walk, size_t width) {
	return walk->column + width <= walk->columns;
}

static void put_char(t_walk *walk, const char *bytes, size_t size, size_t width) {
	if (width == 0) {
		/* joins the character before, if there's one and it was drawn */
		if (walk->waiting || (walk->column > 0 && is_visible(walk, walk->row)))
			send(walk, bytes, size);
		return;
	}
	if (width > walk->columns) {
		put_char(walk, REPLACEMENT, ft_strlen(REPLACEMENT), 1);
		return;
	}
	/* a wide character with only one column left goes to the next row */
	if (!fits(walk, width)) {
		if (is_visible(walk, walk->row))
			send_text(walk, ERASE_ROW);
		walk->row++;
		walk->column = 0;
	}
	if (is_visible(walk, walk->row))
		send(walk, bytes, size);
	walk->waiting = false;
	walk->column += width;
	walk->full = walk->column == walk->columns;
	if (walk->full) {
		walk->waiting = is_visible(walk, walk->row);
		walk->row++;
		walk->column = 0;
	}
}

/* Puts the character at the start of `s`, and returns its size */
static size_t put_next(t_walk *walk, const char *s, size_t len) {
	uint32_t code;
	int size = ft_utf8_decode(s, len, &code);

	if (size == 1 && code == '\n') {
		put_newline(walk);
	} else if (size == 1 && (code < 0x20 || code == 0x7f)) {
		const char letter = (char)(code ^ 0x40);

		put_char(walk, "^", 1, 1);
		put_char(walk, &letter, 1, 1);
	} else if (size < 0 || ft_utf8_width(code) < 0) {
		put_char(walk, REPLACEMENT, ft_strlen(REPLACEMENT), 1);
	} else {
		put_char(walk, s, (size_t)size, (size_t)ft_utf8_width(code));
	}
	return size > 0 ? (size_t)size : 1;
}

/* Size of the escape sequence at the start of `s` */
static size_t escape_size(const char *s, size_t len) {
	size_t i = 2;

	if (len < 2)
		return len;
	if (s[1] == '[') {
		while (i < len && (s[i] < 0x40 || s[i] > 0x7e))
			i++;
	} else if (s[1] == ']') {
		/* sets the title of the window and the like. Ends with BEL or ESC \ */
		while (i < len && s[i] != '\a' && !(s[i - 1] == ESC && s[i] == '\\'))
			i++;
	} else {
		return 2;
	}
	return i < len ? i + 1 : len;
}

static void walk_prompt(t_walk *walk, const char *prompt) {
	const size_t len = ft_strlen(prompt);
	bool hidden = false;

	for (size_t i = 0; i < len;) {
		size_t size = 1;

		if (prompt[i] == '\001' || prompt[i] == '\002') {
			hidden = prompt[i] == '\001';
		} else if (hidden) {
			send(walk, prompt + i, 1);
		} else if (prompt[i] == ESC) {
			size = escape_size(prompt + i, len - i);
			send(walk, prompt + i, size);
		} else {
			size = put_next(walk, prompt + i, len - i);
		}
		i += size;
	}
}

/* The cursor goes where the next character will be, which is the next row if it doesn't fit */
static void mark_cursor(t_walk *walk, const char *next, size_t len) {
	uint32_t code;
	int size = ft_utf8_decode(next, len, &code);
	bool wraps;

	/* accents take no space: what matters is what comes after them */
	while (size > 0 && ft_utf8_width(code) == 0) {
		next += size;
		len -= (size_t)size;
		size = ft_utf8_decode(next, len, &code);
	}
	wraps = size > 0 && ft_utf8_width(code) == 2 && walk->columns >= 2 && !fits(walk, 2);
	walk->cursor_row = wraps ? walk->row + 1 : walk->row;
	walk->cursor_column = wraps ? 0 : walk->column;
}

static void walk_view(t_walk *walk, const t_view *view) {
	bool marked = false;

	walk_prompt(walk, view->prompt);
	for (size_t i = 0; i < view->len;) {
		if (!marked && i >= view->cursor) {
			mark_cursor(walk, view->text + i, view->len - i);
			marked = true;
		}
		i += put_next(walk, view->text + i, view->len - i);
	}
	if (!marked)
		mark_cursor(walk, "", 0);
	stop_waiting(walk);
}

/* where everything goes, without sending anything */
static t_walk measure(const t_view *view, size_t columns, bool rewrapped) {
	t_walk walk = {.columns = columns, .rewrapped = rewrapped};

	walk_view(&walk, view);
	return walk;
}

/* moves the window over the rows only as much as needed to show the cursor */
static size_t choose_top(size_t top, size_t cursor_row, size_t total, size_t rows) {
	if (total <= rows)
		return 0;
	if (cursor_row < top)
		top = cursor_row;
	if (cursor_row >= top + rows)
		top = cursor_row - rows + 1;
	return top + rows > total ? total - rows : top;
}

static bool flush(t_render *render) {
	return ft_write_all(render->out, render->buf.data, render->buf.len) >= 0;
}

/* goes back to the first row of the last draw */
static void send_go_to_start(t_walk *walk, const t_render *render, const t_view *view,
                             bool fits_window, t_size size) {
	const bool resized = render->size.columns != 0 &&
	                     (render->size.columns != size.columns || render->size.rows != size.rows);
	size_t up = render->cursor_row;

	if (resized && (render->cut || !fits_window)) {
		/* there's no way to know where the first row went */
		send_text(walk, ERASE_WINDOW);
		return;
	}
	/* With another width, terminals wrap long lines again, and the cursor moves with the text. This
	 * is where it is now, because nothing else changed since the last draw */
	if (resized && render->size.columns != size.columns)
		up = measure(view, size.columns, true).cursor_row;
	send_move(walk, up, 'A');
	send_text(walk, "\r");
}

t_render ftrl_render_new(int out) {
	return (t_render){.out = out};
}

void ftrl_render_free(t_render *render) {
	ft_str_free(&render->buf);
}

bool ftrl_render_start(t_render *render, t_size size) {
	ft_str_clear(&render->buf);
	render->size = (t_size){0};
	render->cursor_row = 0;
	render->top = 0;
	render->cut = false;
	/* As zsh does: a mark and enough spaces to fill a row. At the start of a row they fill it, and
	 * get erased. Otherwise the spaces go on to the next row, and the mark stays, saying that the
	 * output had no newline. */
	return ft_str_appendf(&render->buf, "\x1b[7m%%\x1b[m%*s\r" ERASE_BELOW, (int)size.columns - 1,
	                      "") &&
	       flush(render);
}

bool ftrl_render_draw(t_render *render, const t_view *view, t_size size) {
	const t_walk now = measure(view, size.columns, false);
	const size_t total = now.row + 1;
	const size_t top = choose_top(render->top, now.cursor_row, total, size.rows);
	t_walk walk = {
	    .out = &render->buf, .columns = size.columns, .top = top, .bottom = top + size.rows};
	size_t last;

	ft_str_clear(&render->buf);
	/* the cursor is hidden meanwhile, so that it isn't seen jumping around */
	send_text(&walk, "\x1b[?25l");
	send_go_to_start(&walk, render, view, total <= size.rows, size);
	walk_view(&walk, view);
	/* if the rest is cut there's nothing below, and it may be waiting at the last column */
	if (is_visible(&walk, walk.row))
		send_text(&walk, ERASE_BELOW);
	last = is_visible(&walk, walk.row) ? walk.row : walk.bottom - 1;
	send_move(&walk, last - now.cursor_row, 'A');
	send_text(&walk, "\r");
	send_move(&walk, now.cursor_column, 'C');
	send_text(&walk, "\x1b[?25h");
	if (walk.failed || !flush(render))
		return false;
	render->size = size;
	render->cursor_row = now.cursor_row - top;
	render->top = top;
	render->cut = total > size.rows;
	return true;
}

bool ftrl_render_finish(t_render *render, const t_view *view, t_size size) {
	t_view end = *view;
	t_walk now;

	end.cursor = view->len;
	if (!ftrl_render_draw(render, &end, size))
		return false;
	now = measure(&end, size.columns, false);
	/* a full row already left the cursor at the start of an empty one */
	if (now.row > 0 && now.column == 0)
		return true;
	return ft_write_all(render->out, "\r\n", 2) >= 0;
}

bool ftrl_render_clear(t_render *render) {
	render->size = (t_size){0};
	render->cursor_row = 0;
	render->top = 0;
	render->cut = false;
	return ft_write_all(render->out, ERASE_WINDOW, ft_strlen(ERASE_WINDOW)) >= 0;
}
