#include "input.h"
#include <errno.h>
#include <poll.h>

/* The Escape key and the beginning of an arrow are the same byte. The rest of an arrow arrives
 * right away, so after this long without it, it was Escape. */
#define SEQUENCE_TIMEOUT_MS 100
#define PASTE_END           "\x1b[201~"

t_input ftrl_input_new(int fd) {
	return (t_input){.fd = fd};
}

void ftrl_input_free(t_input *input) {
	ft_str_free(&input->paste);
	*input = ftrl_input_new(input->fd);
}

/* 1 if there's something to read, 0 if the time ran out, -1 on error. -1 ms waits forever */
static int wait_input(int fd, int timeout_ms) {
	struct pollfd poller = {.fd = fd, .events = POLLIN};

	return poll(&poller, 1, timeout_ms);
}

static t_input_result read_byte(t_input *input, char *byte) {
	ssize_t count = read(input->fd, byte, 1);

	/* someone made the file descriptor non-blocking */
	while (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
		if (wait_input(input->fd, -1) < 0)
			break;
		count = read(input->fd, byte, 1);
	}
	if (count < 0)
		return errno == EINTR ? INPUT_INTERRUPTED : INPUT_ERROR;
	return count == 0 ? INPUT_EOF : INPUT_KEY;
}

/* everything until PASTE_END is text, even if it looks like keys */
static t_input_result read_paste(t_input *input, t_key *key) {
	const size_t end_len = ft_strlen(PASTE_END);
	t_str *paste = &input->paste;
	char byte;

	while (paste->len < end_len ||
	       ft_memcmp(paste->data + paste->len - end_len, PASTE_END, end_len) != 0) {
		t_input_result result = read_byte(input, &byte);

		if (result != INPUT_KEY)
			return result;
		if (!ft_str_append_char(paste, byte))
			return INPUT_ERROR;
	}
	ft_str_remove(paste, paste->len - end_len, end_len);
	input->pasting = false;
	*key = (t_key){.type = KEY_PASTE};
	return INPUT_KEY;
}

/* takes a key out of the bytes that already arrived, if there's a whole one */
static bool take_key(t_input *input, bool complete, t_key *key) {
	const size_t size = ftrl_key_decode(input->bytes, input->len, complete, key);

	if (size == 0)
		return false;
	input->len -= size;
	ft_memmove(input->bytes, input->bytes + size, input->len);
	return true;
}

static t_input_result next_key(t_input *input, t_key *key) {
	while (!take_key(input, input->len == sizeof(input->bytes), key)) {
		t_input_result result;

		if (input->len > 0) {
			const int ready = wait_input(input->fd, SEQUENCE_TIMEOUT_MS);

			if (ready < 0)
				return errno == EINTR ? INPUT_INTERRUPTED : INPUT_ERROR;
			if (ready == 0) {
				take_key(input, true, key);
				return INPUT_KEY;
			}
		}
		result = read_byte(input, &input->bytes[input->len]);
		/* whatever was left is all there is. The next call will find the end again */
		if (result == INPUT_EOF && take_key(input, true, key))
			return INPUT_KEY;
		if (result != INPUT_KEY)
			return result;
		input->len++;
	}
	return INPUT_KEY;
}

t_input_result ftrl_input_next(t_input *input, t_key *key) {
	if (!input->pasting) {
		const t_input_result result = next_key(input, key);

		if (result != INPUT_KEY || key->type != KEY_PASTE_START)
			return result;
		ft_str_clear(&input->paste);
		input->pasting = true;
	}
	return read_paste(input, key);
}
