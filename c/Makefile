CC     := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror
SAN    := -fsanitize=address,undefined -g

SRCS := $(sort $(wildcard *.c))
BINS := $(SRCS:.c=.out)

.PHONY: all run sanitize clean

all: $(BINS)

%.out: %.c
	$(CC) $(CFLAGS) $< -o $@

run: all
	@for bin in $(BINS); do \
		echo ">>> Running $$bin"; \
		./$$bin || exit 1; \
		echo ""; \
	done

sanitize:
	@for src in $(SRCS); do \
		bin="$${src%.c}.out"; \
		$(CC) $(CFLAGS) $(SAN) "$$src" -o "$$bin" || exit 1; \
		echo ">>> Running $$bin (ASan+UBSan)"; \
		./"$$bin" || exit 1; \
		echo ""; \
	done

clean:
	rm -f $(BINS)
