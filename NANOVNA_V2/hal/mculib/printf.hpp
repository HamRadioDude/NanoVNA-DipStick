/* DipStick hal (GPL v3 or later): a small snprintf for the NanoVNA V2. See hal/README.md and
 * hal/message_log.cpp. Handles %d %i %u %x %X %c %s %p %f and %%, with '-', '0', width,
 * precision and the l, ll, h, z sizes. */
#pragma once
#include <stdarg.h>
#include <stddef.h>

namespace mculib {
	int chvsnprintf(char *s, size_t size, const char *fmt, va_list ap);
	int chsnprintf(char *s, size_t size, const char *fmt, ...);
}
