#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static FILE *g_file;
static int g_fd;
static int g_saved;

static void die(const char *what) {
	perror(what);
	exit(1);
}

void capture_start(int fd) {
	fflush(NULL);
	g_fd = fd;
	g_file = tmpfile();
	if (!g_file)
		die("tmpfile");
	g_saved = dup(fd);
	if (g_saved < 0 || dup2(fileno(g_file), fd) < 0)
		die("dup");
}

const char *capture_end(void) {
	static char output[4096];
	size_t len;

	if (dup2(g_saved, g_fd) < 0)
		die("dup2");
	close(g_saved);
	rewind(g_file);
	len = fread(output, 1, sizeof(output) - 1, g_file);
	output[len] = '\0';
	fclose(g_file);
	return output;
}
