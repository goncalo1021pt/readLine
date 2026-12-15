#include "key.h"

#define ESC        '\x1b'
#define MAX_PARAMS 2

static t_key plain(t_key_type type) {
	return (t_key){.type = type};
}

static t_key decode_control(unsigned char byte) {
	if (byte == '\r' || byte == '\n')
		return plain(KEY_ENTER);
	if (byte == '\t')
		return plain(KEY_TAB);
	if (byte == 0x7f || byte == '\b')
		return plain(KEY_BACKSPACE);
	/* Ctrl clears the high bits of the key: A is 0x41 and Ctrl-A is 0x01 */
	if (byte == 0)
		return (t_key){KEY_CHAR, KEY_CTRL, ' '};
	return (t_key){KEY_CHAR, KEY_CTRL, (uint32_t)ft_tolower(byte + 0x40)};
}

static size_t decode_char(const char *bytes, size_t len, bool complete, t_key *key) {
	const unsigned char first = (unsigned char)bytes[0];
	uint32_t code;
	int size;

	if (first < 0x20 || first == 0x7f) {
		*key = decode_control(first);
		return 1;
	}
	size = ft_utf8_decode(bytes, len, &code);
	if (size == FT_UTF8_INCOMPLETE && !complete)
		return 0;
	if (size < 0) {
		*key = plain(KEY_UNKNOWN);
		return 1;
	}
	if (ft_utf8_width(code) < 0)
		*key = plain(KEY_UNKNOWN);
	else
		*key = (t_key){KEY_CHAR, 0, code};
	return (size_t)size;
}

static t_key_type letter_key(char letter) {
	switch (letter) {
		case 'A':
			return KEY_UP;
		case 'B':
			return KEY_DOWN;
		case 'C':
			return KEY_RIGHT;
		case 'D':
			return KEY_LEFT;
		case 'H':
			return KEY_HOME;
		case 'F':
			return KEY_END;
		default:
			return KEY_UNKNOWN;
	}
}

/* sequences like ESC [ 3 ~ */
static t_key_type number_key(unsigned int number) {
	switch (number) {
		case 1:
		case 7:
			return KEY_HOME;
		case 2:
			return KEY_INSERT;
		case 3:
			return KEY_DELETE;
		case 4:
		case 8:
			return KEY_END;
		case 5:
			return KEY_PAGE_UP;
		case 6:
			return KEY_PAGE_DOWN;
		case 200:
			return KEY_PASTE_START;
		default:
			return KEY_UNKNOWN;
	}
}

/* reads "1;5" into numbers. False if there's anything else */
static bool parse_params(const char *s, size_t len, unsigned int params[MAX_PARAMS]) {
	size_t count = 0;

	for (size_t i = 0; i < len; i++) {
		if (s[i] == ';') {
			if (++count == MAX_PARAMS)
				return false;
		} else if (ft_isdigit(s[i]) && params[count] < 1000) {
			params[count] = params[count] * 10 + (unsigned int)(s[i] - '0');
		} else {
			return false;
		}
	}
	return true;
}

/* ESC [ parameters letter, where the second parameter is 1 + the modifiers */
static t_key interpret_csi(const char *params, size_t len, char last) {
	unsigned int numbers[MAX_PARAMS] = {0};
	t_key key = plain(KEY_UNKNOWN);

	if (!parse_params(params, len, numbers))
		return key;
	if (last == 'Z')
		return (t_key){.type = KEY_TAB, .modifiers = KEY_SHIFT};
	key.type = last == '~' ? number_key(numbers[0]) : letter_key(last);
	if (key.type != KEY_UNKNOWN && numbers[1] > 0)
		key.modifiers = (numbers[1] - 1) & (KEY_SHIFT | KEY_ALT | KEY_CTRL);
	return key;
}

static size_t decode_csi(const char *bytes, size_t len, bool complete, t_key *key) {
	size_t end = 2;

	/* the Linux console sends ESC [ [ A for F1: the letter isn't text */
	if (len > 2 && bytes[2] == '[')
		end = 3;
	while (end < len && bytes[end] >= 0x20 && bytes[end] <= 0x3f)
		end++;
	*key = plain(KEY_UNKNOWN);
	if (end == len)
		return complete ? len : 0;
	/* cut short by something that can't be part of it, which is a key of its own */
	if (bytes[end] < 0x40 || bytes[end] > 0x7e)
		return end;
	if (bytes[2] != '[')
		*key = interpret_csi(bytes + 2, end - 2, bytes[end]);
	return end + 1;
}

/* ESC O letter: some terminals send these for the same keys as ESC [ letter */
static size_t decode_ss3(const char *bytes, size_t len, bool complete, t_key *key) {
	*key = plain(KEY_UNKNOWN);
	if (len == 2)
		return complete ? 2 : 0;
	if (bytes[2] < 0x20 || bytes[2] > 0x7e)
		return 2;
	if (bytes[2] >= 'a' && bytes[2] <= 'd')
		*key = (t_key){letter_key((char)ft_toupper(bytes[2])), KEY_CTRL, 0};
	else if (bytes[2] == 'M')
		*key = plain(KEY_ENTER);
	else
		*key = plain(letter_key(bytes[2]));
	return 3;
}

static size_t decode_sequence(const char *bytes, size_t len, bool complete, t_key *key) {
	if (bytes[1] == '[')
		return decode_csi(bytes, len, complete, key);
	return decode_ss3(bytes, len, complete, key);
}

static bool starts_sequence(const char *bytes, size_t len) {
	return len >= 2 && bytes[0] == ESC && (bytes[1] == '[' || bytes[1] == 'O');
}

size_t ftrl_key_decode(const char *bytes, size_t len, bool complete, t_key *key) {
	size_t size;

	if (len == 0)
		return 0;
	if (bytes[0] != ESC)
		return decode_char(bytes, len, complete, key);
	if (len == 1) {
		*key = plain(KEY_ESCAPE);
		return complete ? 1 : 0;
	}
	/* on their own these are Alt-[ and Alt-O, but only if nothing follows */
	if (starts_sequence(bytes, len) && !(len == 2 && complete))
		return decode_sequence(bytes, len, complete, key);
	/* Alt with any other key sends ESC first, even if the key is a sequence too */
	if (bytes[1] == ESC) {
		if (len == 2 && !complete)
			return 0;
		if (!starts_sequence(bytes + 1, len - 1)) {
			*key = plain(KEY_ESCAPE);
			return 1;
		}
		size = decode_sequence(bytes + 1, len - 1, complete, key);
	} else {
		size = decode_char(bytes + 1, len - 1, complete, key);
	}
	if (size == 0)
		return 0;
	if (key->type != KEY_UNKNOWN)
		key->modifiers |= KEY_ALT;
	return size + 1;
}
