#ifndef FAKE_TERMINAL_H
#define FAKE_TERMINAL_H

#include <stddef.h>

/* A fake terminal. What's written to `master` arrives as if typed on `terminal`, and what's
 * printed on `terminal` can be read from `master`. */
typedef struct s_pty {
	int master;
	int terminal;
} t_pty;

t_pty pty_open(unsigned short rows, unsigned short columns);
void pty_resize(const t_pty *pty, unsigned short rows, unsigned short columns);
void pty_type(const t_pty *pty, const char *text);
/* Everything printed until `quiet_ms` pass with nothing new. Valid until the next call. */
const char *pty_output(const t_pty *pty, int quiet_ms);
void pty_close(t_pty *pty);

#endif
