#include "fake_terminal.h"
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

t_pty pty_open(unsigned short rows, unsigned short columns) {
	t_pty pty;
	const struct winsize size = {.ws_row = rows, .ws_col = columns};

	if (openpty(&pty.master, &pty.terminal, NULL, NULL, &size) < 0) {
		perror("openpty");
		exit(1);
	}
	return pty;
}

void pty_resize(const t_pty *pty, unsigned short rows, unsigned short columns) {
	const struct winsize size = {.ws_row = rows, .ws_col = columns};

	if (ioctl(pty->master, TIOCSWINSZ, &size) < 0) {
		perror("TIOCSWINSZ");
		exit(1);
	}
}

void pty_type(const t_pty *pty, const char *text) {
	const size_t len = strlen(text);

	if (write(pty->master, text, len) != (ssize_t)len) {
		perror("pty_type");
		exit(1);
	}
}

const char *pty_output(const t_pty *pty, int quiet_ms) {
	static char output[65536];
	struct pollfd poller = {.fd = pty->master, .events = POLLIN};
	size_t len = 0;

	while (len < sizeof(output) - 1 && poll(&poller, 1, quiet_ms) > 0) {
		const ssize_t count = read(pty->master, output + len, sizeof(output) - 1 - len);

		if (count <= 0)
			break;
		len += (size_t)count;
	}
	output[len] = '\0';
	return output;
}

void pty_close(t_pty *pty) {
	close(pty->master);
	close(pty->terminal);
}
