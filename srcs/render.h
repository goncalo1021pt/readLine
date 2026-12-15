#ifndef RENDER_H
#define RENDER_H

#include "terminal.h"

/* What should be on the screen. `cursor` is a position in bytes inside `text`.
 *
 * The prompt can have colours and other escape sequences, and whatever is between \001 and \002
 * is sent as it is, as in GNU readline. In the text, newlines start a new row, and other control
 * characters are shown like ^I. */
typedef struct s_view {
	const char *prompt;
	const char *text;
	size_t len;
	size_t cursor;
} t_view;

/* What it needs to remember between one draw and the next */
typedef struct s_render {
	int out;
	t_str buf;
	t_size size;       /* of the window, in the last draw. 0 if there was none */
	size_t cursor_row; /* counting from the first row drawn */
	size_t top;        /* first row shown, when they don't all fit in the window */
	bool cut;          /* they didn't all fit */
} t_render;

t_render ftrl_render_new(int out);
/* Goes to the start of a row, without hiding output that didn't end in a newline */
bool ftrl_render_start(t_render *render, t_size size);
/* Replaces what the last draw left. These return false if memory runs out or writing fails */
bool ftrl_render_draw(t_render *render, const t_view *view, t_size size);
/* Draws for the last time, and leaves the cursor on the row after it */
bool ftrl_render_finish(t_render *render, const t_view *view, t_size size);
/* Empties the window. The next draw starts at the top */
bool ftrl_render_clear(t_render *render);
void ftrl_render_free(t_render *render);

#endif
