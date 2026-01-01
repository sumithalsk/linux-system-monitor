# Linux System Monitor - Makefile
# Build system for multithreaded system monitoring application

CC = gcc
CFLAGS = -Wall -Wextra -O2 -pthread -D_GNU_SOURCE
LDFLAGS = -lpthread
DEBUG_FLAGS = -g -DDEBUG

# Output binary
TARGET = system-monitor

# Source files
SOURCES = main.c cpu_monitor.c memory_monitor.c process_monitor.c utils.c
HEADERS = common.h cpu_monitor.h memory_monitor.h process_monitor.h utils.h

# Object files
OBJECTS = $(SOURCES:.c=.o)

# Phony targets
.PHONY: all clean debug install release help

# Default target
all: $(TARGET)

# Build the executable
$(TARGET): $(OBJECTS)
	@echo "Linking $@..."
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Build complete: $@"

# Compile object files
%.o: %.c $(HEADERS)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# Debug build with symbols and verbose output
debug: CFLAGS += $(DEBUG_FLAGS)
debug: clean $(TARGET)
	@echo "Debug build complete"

# Release build with optimizations
release: CFLAGS += -O3
release: clean $(TARGET)
	@echo "Release build complete"

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -f $(OBJECTS) $(TARGET)
	@echo "Clean complete"

# Install to system (requires sudo)
install: $(TARGET)
	@echo "Installing $(TARGET) to /usr/local/bin..."
	sudo install -m 755 $(TARGET) /usr/local/bin/
	@echo "Installation complete"

# Uninstall from system
uninstall:
	@echo "Removing $(TARGET) from /usr/local/bin..."
	sudo rm -f /usr/local/bin/$(TARGET)
	@echo "Uninstallation complete"

# Display help
help:
	@echo "Linux System Monitor - Build Options"
	@echo "===================================="
	@echo "make              - Build the project"
	@echo "make debug        - Build with debug symbols"
	@echo "make release      - Build with optimizations"
	@echo "make clean        - Remove build artifacts"
	@echo "make install      - Install to /usr/local/bin (requires sudo)"
	@echo "make uninstall    - Remove from /usr/local/bin (requires sudo)"
	@echo "make help         - Display this help message"

# Verbose compilation (show full commands)
verbose:
	@echo "Building with verbose output..."
	$(MAKE) clean
	$(MAKE) all

.SILENT: help verbose
