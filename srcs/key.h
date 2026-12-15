#ifndef KEY_H
#define KEY_H

#include "libft.h"

typedef enum e_key_type {
	KEY_UNKNOWN, /* valid, but nothing we know: to be ignored */
	KEY_CHAR,    /* `code` has the character. With KEY_CTRL, a lowercase letter or a symbol */
	KEY_PASTE,   /* only from ftrl_input_next */
	KEY_ENTER,
	KEY_TAB,
	KEY_BACKSPACE,
	KEY_DELETE,
	KEY_INSERT,
	KEY_ESCAPE,
	KEY_UP,
	KEY_DOWN,
	KEY_LEFT,
	KEY_RIGHT,
	KEY_HOME,
	KEY_END,
	KEY_PAGE_UP,
	KEY_PAGE_DOWN,
	KEY_PASTE_START, /* only from ftrl_key_decode */
} t_key_type;

/* in the order terminals use to send them */
typedef enum e_modifier {
	KEY_SHIFT = 1,
	KEY_ALT = 2,
	KEY_CTRL = 4,
} t_modifier;

typedef struct s_key {
	t_key_type type;
	unsigned int modifiers;
	uint32_t code;
} t_key;

/* Turns the first bytes into a key and returns how many it used. Returns 0 if they could be the
 * beginning of a longer key, unless `complete` says that nothing else is coming. */
size_t ftrl_key_decode(const char *bytes, size_t len, bool complete, t_key *key);

#endif
