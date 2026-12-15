#include "test.h"

/* The tests are linked with --wrap=malloc: every malloc call in the library and in the tests
 * comes here. */

void *__real_malloc(size_t size);
void *__wrap_malloc(size_t size);

static bool g_limited;
static int g_left;

void malloc_fail_after(int successes) {
	g_limited = true;
	g_left = successes;
}

void malloc_fail_off(void) {
	g_limited = false;
}

void *__wrap_malloc(size_t size) {
	if (g_limited && g_left-- <= 0)
		return NULL;
	return __real_malloc(size);
}
