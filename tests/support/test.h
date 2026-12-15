#ifndef TEST_H
#define TEST_H

#include <stdbool.h>
#include <stddef.h>

/* Each tests/unit/test_*.c is its own program: RUN() every test, then return test_report(). */

#define CHECK(cond) test_check((cond), __FILE__, __LINE__, #cond)
#define CHECK_INT(actual, expected)                                                                \
	test_check_int((actual), (expected), __FILE__, __LINE__, #actual)
#define CHECK_STR(actual, expected)                                                                \
	test_check_str((actual), (expected), __FILE__, __LINE__, #actual)
#define CHECK_MEM(actual, expected, n)                                                             \
	test_check_mem((actual), (expected), (n), __FILE__, __LINE__, #actual)
#define RUN(test) test_run((test), #test)

void test_run(void (*test)(void), const char *name);
int test_report(const char *suite);

bool test_check(bool ok, const char *file, int line, const char *expr);
bool test_check_int(long long actual, long long expected, const char *file, int line,
                    const char *expr);
bool test_check_str(const char *actual, const char *expected, const char *file, int line,
                    const char *expr);
bool test_check_mem(const void *actual, const void *expected, size_t n, const char *file, int line,
                    const char *expr);

/* Makes malloc fail after `successes` more calls that work. Turned off when the test ends. */
void malloc_fail_after(int successes);
void malloc_fail_off(void);

/* Redirects `fd` to a temporary file, so what a function prints can be checked.
 * capture_end() restores it and returns the output, valid until the next capture. */
void capture_start(int fd);
const char *capture_end(void);

#endif
