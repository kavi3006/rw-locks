CC      := gcc
CFLAGS  := -g -Wall -Wextra -pedantic -std=c11 -I.
LDFLAGS := -lpthread
TARGET  := target.out
SRCS    := $(wildcard *.c)
HDRS    := $(wildcard *.h)

.PHONY: all clean lint format

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

lint:
	clang-tidy $(SRCS) -- $(CFLAGS)

format:
	clang-format -i --style=file $(SRCS) $(HDRS)

clean:
	rm -f $(TARGET)
