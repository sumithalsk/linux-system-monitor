// Utility helpers.

#pragma once

#include <stdbool.h>
#include <stddef.h>

bool read_file_to_buffer(const char *path, char *buf, size_t buf_len);
void sleep_ms(int ms);

// Returns true if s is composed only of ASCII digits.
bool is_all_digits(const char *s);

