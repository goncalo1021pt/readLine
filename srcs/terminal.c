#include "terminal.h"
#include <errno.h>
#include <sys/ioctl.h>

#define DEFAULT_COLUMNS 80

/* TCSADRAIN, and not TCSAFLUSH, keeps what was typed before we got here */
static bool apply(int fd, const struct termios *settings) {
	int result;

	do
		result = tcsetattr(fd, TCSADRAIN, settings);
	while (result < 0 && errno == EINTR);
	return result == 0;
}

bool ftrl_terminal_start(t_terminal *terminal, int in, int out) {
	struct termios raw;

	*terminal = (t_terminal){.in = in, .out = out};
	if (tcgetattr(in, &terminal->saved) < 0)
		return false;
	raw = terminal->saved;
	/* no line editing, echo, signals from keys, or Ctrl-V */
	raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG | IEXTEN);
	/* Enter arrives as \r, which tells it apart from Ctrl-J. Ctrl-S and Ctrl-Q arrive too */
	raw.c_iflag &= ~(tcflag_t)(ICRNL | INLCR | IGNCR | IXON);
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;
	terminal->raw = apply(in, &raw);
	return terminal->raw;
}

void ftrl_terminal_stop(t_terminal *terminal) {
	if (terminal->raw)
		apply(terminal->in, &terminal->saved);
	terminal->raw = false;
}

size_t ftrl_terminal_columns(const t_terminal *terminal) {
	struct winsize size;

	/* some terminals, like serial consoles, answer 0 */
	if (ioctl(terminal->out, TIOCGWINSZ, &size) < 0 || size.ws_col == 0)
		return DEFAULT_COLUMNS;
	return size.ws_col;
}
