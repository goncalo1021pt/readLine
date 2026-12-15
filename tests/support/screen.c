#include "screen.h"
#include "libft.h"
#include <string.h>

void screen_init(t_screen *screen, size_t rows, size_t columns) {
	memset(screen, 0, sizeof(*screen));
	screen->rows = rows;
	screen->columns = columns;
	screen->cursor_shown = true;
}

static void clear_cells(t_screen *screen, size_t row, size_t from) {
	memset(&screen->cells[row][from], 0, (SCREEN_MAX_COLUMNS - from) * sizeof(t_cell));
	screen->wrapped[row] = false;
}

static void line_feed(t_screen *screen) {
	if (screen->row + 1 < screen->rows) {
		screen->row++;
		return;
	}
	memmove(screen->cells[0], screen->cells[1], (screen->rows - 1) * sizeof(screen->cells[0]));
	memmove(screen->wrapped, screen->wrapped + 1, (screen->rows - 1) * sizeof(bool));
	clear_cells(screen, screen->rows - 1, 0);
}

static void wrap(t_screen *screen) {
	screen->wrapped[screen->row] = true;
	line_feed(screen);
	screen->column = 0;
	screen->waiting = false;
}

/* overwriting half of a wide character erases the other half */
static void erase_cell(t_screen *screen, size_t column) {
	t_cell *cells = screen->cells[screen->row];

	if (cells[column].covered && column > 0)
		cells[column - 1] = (t_cell){0};
	if (column + 1 < screen->columns && cells[column + 1].covered)
		cells[column + 1] = (t_cell){0};
	cells[column] = (t_cell){0};
}

/* a wide character with only one column left goes to the next row */
static void make_room(t_screen *screen, size_t width) {
	if (screen->column + width <= screen->columns)
		return;
	erase_cell(screen, screen->column);
	screen->cells[screen->row][screen->column].gap = true;
	wrap(screen);
}

static void print(t_screen *screen, const char *bytes, size_t size, size_t width) {
	t_cell *cell;

	if (width == 0) {
		size_t column = screen->waiting ? screen->column : screen->column - 1;

		if (!screen->waiting && screen->column == 0)
			return;
		if (column > 0 && screen->cells[screen->row][column].covered)
			column--;
		cell = &screen->cells[screen->row][column];
		if (strlen(cell->text) + size < sizeof(cell->text))
			strncat(cell->text, bytes, size);
		return;
	}
	if (screen->waiting)
		wrap(screen);
	make_room(screen, width);
	for (size_t i = 0; i < width; i++)
		erase_cell(screen, screen->column + i);
	cell = &screen->cells[screen->row][screen->column];
	memcpy(cell->text, bytes, size);
	if (width == 2)
		cell[1].covered = true;
	screen->column += width;
	if (screen->column == screen->columns) {
		screen->column--;
		screen->waiting = true;
	}
}

static void erase_below(t_screen *screen) {
	clear_cells(screen, screen->row, screen->column);
	for (size_t row = screen->row + 1; row < screen->rows; row++)
		clear_cells(screen, row, 0);
}

static void control(t_screen *screen, const char *params, char letter) {
	const size_t number = (size_t)ft_atoi(params);
	const size_t distance = number > 0 ? number : 1;

	if (letter == 'm')
		return;
	if (strcmp(params, "?25") == 0 && (letter == 'h' || letter == 'l')) {
		screen->cursor_shown = letter == 'h';
		return;
	}
	screen->waiting = false;
	if (letter == 'A')
		screen->row -= distance < screen->row ? distance : screen->row;
	else if (letter == 'C')
		screen->column = screen->column + distance < screen->columns ? screen->column + distance
		                                                             : screen->columns - 1;
	else if (letter == 'H' && !*params)
		screen->row = screen->column = 0;
	else if (letter == 'K' && !*params)
		clear_cells(screen, screen->row, screen->column);
	else if (letter == 'J' && !*params)
		erase_below(screen);
	else if (letter == 'J' && number == 2)
		for (size_t row = 0; row < screen->rows; row++)
			clear_cells(screen, row, 0);
	else
		screen->error = "unknown control sequence";
}

/* returns the size of the escape sequence */
static size_t escape(t_screen *screen, const char *bytes, size_t len) {
	char params[32] = "";
	size_t i = 2;

	if (len >= 2 && bytes[1] == ']') {
		while (i < len && bytes[i] != '\a')
			i++;
		return i + 1;
	}
	if (len < 3 || bytes[1] != '[') {
		screen->error = "unknown escape sequence";
		return len;
	}
	while (i < len && (bytes[i] < 0x40 || bytes[i] > 0x7e) && i - 2 < sizeof(params) - 1) {
		params[i - 2] = bytes[i];
		i++;
	}
	if (i == len) {
		screen->error = "unfinished escape sequence";
		return len;
	}
	control(screen, params, bytes[i]);
	return i + 1;
}

void screen_feed(t_screen *screen, const char *bytes, size_t len) {
	for (size_t i = 0; i < len;) {
		uint32_t code = 0;
		int size = ft_utf8_decode(bytes + i, len - i, &code);

		if (bytes[i] == '\x1b') {
			i += escape(screen, bytes + i, len - i);
			continue;
		}
		if (code == '\r') {
			screen->column = 0;
			screen->waiting = false;
		} else if (code == '\n') {
			line_feed(screen);
			screen->waiting = false;
		} else if (size < 1 || ft_utf8_width(code) < 0) {
			screen->error = "unexpected byte";
			size = 1;
		} else {
			print(screen, bytes + i, (size_t)size, (size_t)ft_utf8_width(code));
		}
		i += (size_t)size;
	}
}

static size_t used_columns(const t_screen *screen, size_t row) {
	size_t used = screen->columns;

	while (used > 0 && !screen->cells[row][used - 1].text[0] &&
	       !screen->cells[row][used - 1].covered)
		used--;
	return used;
}

/* Prints everything up to the row `last` again with another width. The cursor stays on the
 * character where it was. */
static void rewrap(t_screen *screen, size_t last, size_t columns) {
	static t_screen old;
	size_t cursor_row = 0, cursor_column = 0;

	old = *screen;
	screen_init(screen, SCREEN_MAX_ROWS, columns);
	for (size_t row = 0; row <= last; row++) {
		const size_t used = old.wrapped[row] ? old.columns : used_columns(&old, row);

		for (size_t column = 0; column < old.columns; column++) {
			const t_cell *cell = &old.cells[row][column];
			const bool is_cursor = row == old.row && column == old.column;
			const size_t width = column + 1 < old.columns && cell[1].covered ? 2 : 1;

			if (column >= used && !(row == old.row && column <= old.column))
				break;
			if (is_cursor) {
				if (screen->waiting)
					wrap(screen);
				make_room(screen, width);
				cursor_row = screen->row;
				cursor_column = screen->column;
			}
			if (cell->covered || cell->gap || (is_cursor && column >= used))
				continue;
			print(screen, cell->text[0] ? cell->text : " ", cell->text[0] ? strlen(cell->text) : 1,
			      width);
		}
		if (!old.wrapped[row] && row < last) {
			line_feed(screen);
			screen->column = 0;
			screen->waiting = false;
		}
	}
	screen->row = cursor_row;
	screen->column = cursor_column;
	screen->waiting = false;
	screen->cursor_shown = old.cursor_shown;
	screen->error = old.error;
}

static size_t last_used_row(const t_screen *screen, size_t rows) {
	size_t last = screen->row;

	for (size_t row = last + 1; row < rows; row++)
		if (used_columns(screen, row) > 0)
			last = row;
	return last;
}

void screen_resize(t_screen *screen, size_t rows, size_t columns) {
	size_t last = last_used_row(screen, screen->rows);
	size_t scrolled;

	if (columns != screen->columns) {
		rewrap(screen, last, columns);
		last = last_used_row(screen, SCREEN_MAX_ROWS);
	}
	/* what doesn't fit goes out at the top */
	scrolled = last + 1 > rows ? last + 1 - rows : 0;
	memmove(screen->cells[0], screen->cells[scrolled],
	        (SCREEN_MAX_ROWS - scrolled) * sizeof(screen->cells[0]));
	memmove(screen->wrapped, screen->wrapped + scrolled,
	        (SCREEN_MAX_ROWS - scrolled) * sizeof(bool));
	for (size_t row = rows; row < SCREEN_MAX_ROWS; row++)
		clear_cells(screen, row, 0);
	screen->rows = rows;
	screen->row = screen->row > scrolled ? screen->row - scrolled : 0;
}

const char *screen_row(const t_screen *screen, size_t row) {
	static char text[SCREEN_MAX_COLUMNS * 64 + 1];
	size_t len = 0;

	for (size_t column = 0; column < screen->columns; column++) {
		const t_cell *cell = &screen->cells[row][column];

		if (cell->covered)
			continue;
		strcpy(text + len, cell->text[0] ? cell->text : " ");
		len += strlen(text + len);
	}
	while (len > 0 && text[len - 1] == ' ')
		len--;
	text[len] = '\0';
	return text;
}
