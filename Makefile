CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -std=c11

TARGET := linux-system-monitor

SRCS := \
	main.c \
	cpu_monitor.c \
	memory_monitor.c \
	process_monitor.c \
	utils.c

OBJS := $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean

