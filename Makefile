NAME := libftreadline.a

# one directory per compiler and flavour, so gcc, clang and sanitized objects never mix
ifeq ($(origin CC),default)
CC := cc
endif
BUILD := build/$(CC)

# a submodule, fixed at a released version. Programs have to link with it too
LIBFT := libft/libft.a

CFLAGS ?= -O2 -g
WFLAGS := -std=gnu11 -Wall -Wextra -Werror -Wshadow -Wpedantic -Wstrict-prototypes
CPPFLAGS := -I libft/includes -MMD -MP
SFLAGS := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
VFLAGS := --quiet --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all \
	--error-exitcode=1

SRCS := $(sort $(wildcard srcs/*.c))
TESTS := $(sort $(wildcard tests/unit/test_*.c))
SUPPORT := $(wildcard tests/support/*.c)
SOURCES := $(SRCS) $(TESTS) $(SUPPORT)
FORMAT_FILES := $(SOURCES) $(wildcard srcs/*.h tests/support/*.h)

# tests replace the library's malloc with one that can be told to fail (tests/support)
TEST_CPPFLAGS := $(CPPFLAGS) -I srcs -I tests/support
# compilers know what memcpy & co. do and would optimise the comparisons with libc away
TEST_CFLAGS := -fno-builtin
TEST_LDFLAGS := -Wl,--wrap=malloc

OBJS := $(SRCS:%.c=$(BUILD)/release/%.o)
OBJS_ASAN := $(SRCS:%.c=$(BUILD)/asan/%.o)
TEST_BINS := $(TESTS:tests/unit/%.c=$(BUILD)/release/%)
TEST_BINS_ASAN := $(TESTS:tests/unit/%.c=$(BUILD)/asan/%)
SUPPORT_OBJS := $(SUPPORT:%.c=$(BUILD)/release/%.o)
SUPPORT_OBJS_ASAN := $(SUPPORT:%.c=$(BUILD)/asan/%.o)

# `make install` puts the pinned tools in .venv; fall back to whatever is in PATH
VENV := .venv
tool = $(if $(wildcard $(VENV)/bin/$(1)),$(VENV)/bin/$(1),$(1))

.DEFAULT_GOAL := all

help: ## Show this help
	@grep -E '^[a-zA-Z_-]+:.*?## ' $(MAKEFILE_LIST) | \
		awk 'BEGIN {FS = ":.*?## "}; {printf "  \033[36m%-14s\033[0m %s\n", $$1, $$2}'

all: $(NAME) $(LIBFT) ## Build the project (default)

build: all ## Same as all

install: ## Fetch libft and install the pinned formatter and analyser into .venv
	git submodule update --init
	python3 -m venv $(VENV)
	$(VENV)/bin/pip install --quiet -r requirements-dev.txt

$(NAME): $(BUILD)/$(NAME)
	cp $< $@

$(BUILD)/$(NAME): $(OBJS)
	$(RM) $@
	$(AR) rcs $@ $^

# always asks libft, which only rebuilds what changed
$(LIBFT): FORCE
	@$(MAKE) --no-print-directory -C libft

FORCE:

$(BUILD)/release/srcs/%.o: srcs/%.c
	@mkdir -p $(@D)
	$(CC) $(WFLAGS) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/asan/srcs/%.o: srcs/%.c
	@mkdir -p $(@D)
	$(CC) $(WFLAGS) $(CFLAGS) $(SFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/release/tests/%.o: tests/%.c
	@mkdir -p $(@D)
	$(CC) $(WFLAGS) $(CFLAGS) $(TEST_CFLAGS) $(TEST_CPPFLAGS) -c $< -o $@

$(BUILD)/asan/tests/%.o: tests/%.c
	@mkdir -p $(@D)
	$(CC) $(WFLAGS) $(CFLAGS) $(TEST_CFLAGS) $(SFLAGS) $(TEST_CPPFLAGS) -c $< -o $@

$(BUILD)/release/test_%: $(BUILD)/release/tests/unit/test_%.o $(SUPPORT_OBJS) $(OBJS) $(LIBFT)
	$(CC) $(CFLAGS) $^ $(TEST_LDFLAGS) -o $@

$(BUILD)/asan/test_%: $(BUILD)/asan/tests/unit/test_%.o $(SUPPORT_OBJS_ASAN) $(OBJS_ASAN) $(LIBFT)
	$(CC) $(CFLAGS) $(SFLAGS) $^ $(TEST_LDFLAGS) -o $@

test: $(TEST_BINS) ## Run the unit tests
	@for t in $^; do ./$$t || exit 1; done

test-asan: $(TEST_BINS_ASAN) ## Run the unit tests under AddressSanitizer and UBSan
	@for t in $^; do ./$$t || exit 1; done

test-valgrind: $(TEST_BINS) ## Run the unit tests under valgrind
	@for t in $^; do valgrind $(VFLAGS) ./$$t || exit 1; done

lint: ## Check formatting and run static analysis
	$(call tool,clang-format) --dry-run --Werror $(FORMAT_FILES)
	$(call tool,cppcheck) --enable=warning,performance,portability --inline-suppr \
		--error-exitcode=1 --suppress=missingIncludeSystem --quiet -I libft/includes srcs

fmt: ## Format the code
	$(call tool,clang-format) -i $(FORMAT_FILES)

ci: lint test test-asan test-valgrind build ## Run everything CI runs

clean: ## Remove object files and test programs
	$(RM) -r build
	@$(MAKE) --no-print-directory -C libft clean

fclean: clean ## Also remove the built library or program
	$(RM) $(NAME)
	@$(MAKE) --no-print-directory -C libft fclean

re: ## Rebuild from scratch
	$(MAKE) fclean
	$(MAKE) all

.SECONDARY:
.PHONY: FORCE help all build install test test-asan test-valgrind lint fmt ci clean fclean re

-include $(SOURCES:%.c=$(BUILD)/release/%.d) $(SOURCES:%.c=$(BUILD)/asan/%.d)
