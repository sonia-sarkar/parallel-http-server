CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c99

# Source files
SRCS = httpserver.c request.c response.c handler.c audit.c
OBJS = $(SRCS:.c=.o)

# Target binary
TARGET = httpserver

.PHONY: all clean format

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ -lpthread

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Dependencies
httpserver.o: httpserver.c common.h request.h response.h handler.h audit.h
request.o: request.c request.h common.h
response.o: response.c response.h common.h
handler.o: handler.c handler.h response.h common.h
audit.o: audit.c audit.h

clean:
	rm -f $(OBJS) $(TARGET)

format:
	clang-format -i *.c *.h
