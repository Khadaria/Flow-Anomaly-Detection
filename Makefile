CC = gcc
CFLAGS = -Wall -Wextra -O2 -I.

# Find all .c files in the project
SRCS = main.c config.c \
       $(wildcard datasets/*.c) \
       $(wildcard benchmark/*.c) \
       $(wildcard metrics/*.c) \
       $(wildcard utils/*.c) \
       $(wildcard algos/*.c)

# Generate object file names
OBJS = $(SRCS:.c=.o)

# Executable name
TARGET = main

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ -lm

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
