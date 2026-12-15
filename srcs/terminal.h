#ifndef TERMINAL_H
#define TERMINAL_H

#include "libft.h"
#include <termios.h>

typedef struct s_size {
	size_t rows;
	size_t columns;
} t_size;

typedef struct s_terminal {
	int in;
	int out;
	bool raw;
	struct termios saved;
} t_terminal;

/* Raw mode: keys arrive one by one, without being shown, and Ctrl-C and the like arrive as normal
 * bytes. False, with nothing changed, if `in` isn't a terminal. */
bool ftrl_terminal_start(t_terminal *terminal, int in, int out);
/* Puts the terminal back as it was. Safe to call twice. */
void ftrl_terminal_stop(t_terminal *terminal);
/* Size of the window, or 24 x 80 if it isn't known. Never 0. */
t_size ftrl_terminal_size(const t_terminal *terminal);

#endif
