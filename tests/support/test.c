#include "test.h"
#include <stdio.h>
#include <string.h>

static int g_checks;
static int g_failed;
static const char *g_current = "";

void test_run(void (*test)(void), const char *name) {
	g_current = name;
	test();
	malloc_fail_off();
}

int test_report(const char *suite) {
	printf("%-8s %d checks, %d failed\n", suite, g_checks, g_failed);
	return g_failed != 0;
}

bool test_check(bool ok, const char *file, int line, const char *expr) {
	g_checks++;
	if (!ok) {
		g_failed++;
		printf("FAIL %s:%d (%s): %s\n", file, line, g_current, expr);
	}
	return ok;
}

bool test_check_int(long long actual, long long expected, const char *file, int line,
                    const char *expr) {
	bool ok = test_check(actual == expected, file, line, expr);

	if (!ok)
		printf("     got %lld, expected %lld\n", actual, expected);
	return ok;
}

bool test_check_str(const char *actual, const char *expected, const char *file, int line,
                    const char *expr) {
	bool equal = actual == expected || (actual && expected && strcmp(actual, expected) == 0);
	bool ok = test_check(equal, file, line, expr);

	if (!ok)
		printf("     got \"%s\", expected \"%s\"\n", actual ? actual : "(null)",
		       expected ? expected : "(null)");
	return ok;
}

bool test_check_mem(const void *actual, const void *expected, size_t n, const char *file, int line,
                    const char *expr) {
	return test_check(memcmp(actual, expected, n) == 0, file, line, expr);
}
