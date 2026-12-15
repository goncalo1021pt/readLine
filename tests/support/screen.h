#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#define SCREEN_MAX_ROWS    64
#define SCREEN_MAX_COLUMNS 128

typedef struct s_cell {
	char text[64]; /* a character and its accents. Empty if nothing was drawn there */
	bool covered;  /* second half of a wide character */
	bool gap;      /* left empty because a wide character didn't fit */
} t_cell;

/* A small terminal emulator: draws what it's sent on a grid, so that tests can check what would
 * be seen. Like most terminals, it wraps long lines again when it's resized. */
typedef struct s_screen {
	size_t rows;
	size_t columns;
	size_t row;
	size_t column;
	bool waiting; /* at the last column, with the next character going to the next row */
	bool cursor_shown;
	const char *error;             /* something was sent that it doesn't know */
	bool wrapped[SCREEN_MAX_ROWS]; /* the row continues in the next one */
	t_cell cells[SCREEN_MAX_ROWS][SCREEN_MAX_COLUMNS];
} t_screen;

void screen_init(t_screen *screen, size_t rows, size_t columns);
void screen_feed(t_screen *screen, const char *bytes, size_t len);
void screen_resize(t_screen *screen, size_t rows, size_t columns);
/* text of a row, without the spaces at the end. Valid until the next call */
const char *screen_row(const t_screen *screen, size_t row);

#endif
