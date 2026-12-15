#ifndef INPUT_H
#define INPUT_H

#include "key.h"

typedef enum e_input_result {
	INPUT_KEY,
	INPUT_EOF,
	INPUT_INTERRUPTED, /* a signal arrived: call again to continue where it was */
	INPUT_ERROR,
} t_input_result;

/* Reads keys one byte at a time. Reading ahead would take input meant for the program that a
 * shell starts with this line, when several lines are pasted at once. */
typedef struct s_input {
	int fd;
	char bytes[64]; /* a key that hasn't fully arrived */
	size_t len;
	bool pasting;
	t_str paste; /* the text of the last KEY_PASTE, until the next key */
} t_input;

t_input ftrl_input_new(int fd);
t_input_result ftrl_input_next(t_input *input, t_key *key);
void ftrl_input_free(t_input *input);

#endif
