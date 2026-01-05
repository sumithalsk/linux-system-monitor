#include "utils.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

bool read_file_to_buffer(const char *path, char *buf, size_t buf_len) {
	if (buf_len == 0) {
		return false;
	}

	FILE *f = fopen(path, "r");
	if (!f) {
		buf[0] = '\0';
		return false;
	}

	size_t n = fread(buf, 1, buf_len - 1, f);
	buf[n] = '\0';
	fclose(f);
	return n > 0;
}

void sleep_ms(int ms) {
	if (ms <= 0) {
		return;
	}

	struct timespec ts;
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000L * 1000L;
	nanosleep(&ts, NULL);
}

bool is_all_digits(const char *s) {
	if (!s || !*s) {
		return false;
	}

	for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
		if (!isdigit(*p)) {
			return false;
		}
	}
	return true;
}

