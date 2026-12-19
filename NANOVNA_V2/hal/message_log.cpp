/* DipStick hal (GPL v3 or later): the message log and a small snprintf. See hal/README.md.
 * Written for DipStick; replaces mculib's printf.cpp and message_log.cpp. */
#include <mculib/message_log.hpp>
#include <mculib/printf.hpp>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>

#ifndef MESSAGELOG_SIZE
#define MESSAGELOG_SIZE 1024
#endif
static_assert((MESSAGELOG_SIZE & (MESSAGELOG_SIZE - 1)) == 0, "MESSAGELOG_SIZE must be a power of two");

namespace {

/* Output into a buffer, counting what would have been written, as snprintf does */
struct Out {
	char *dst; size_t room; size_t n;
	void put(char c) { if (n + 1 < room) dst[n] = c; n++; }
	void pad(char c, int count) { while (count-- > 0) put(c); }
};

/* Digits of v in the given base into the end of b; returns the first digit */
char *digits(char *end, unsigned long long v, unsigned base, bool upper) {
	const char *set = upper ? "0123456789ABCDEF" : "0123456789abcdef";
	char *p = end;
	do { *--p = set[v % base]; v /= base; } while (v);
	return p;
}

void field(Out &o, const char *s, int len, bool neg, int width, bool left, bool zero) {
	int total = len + (neg ? 1 : 0);
	if (!left && !zero) o.pad(' ', width - total);
	if (neg) o.put('-');
	if (!left && zero) o.pad('0', width - total);
	for (int i = 0; i < len; i++) o.put(s[i]);
	if (left) o.pad(' ', width - total);
}

int format(Out &o, const char *f, va_list ap) {
	char b[32];
	while (*f) {
		if (*f != '%') { o.put(*f++); continue; }
		f++;
		bool left = false, zero = false;
		for (;; f++) {
			if (*f == '-') left = true;
			else if (*f == '0') zero = true;
			else break;
		}
		int width = 0, prec = -1;
		if (*f == '*') { width = va_arg(ap, int); f++; }
		else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
		if (*f == '.') {
			f++; prec = 0;
			if (*f == '*') { prec = va_arg(ap, int); f++; }
			else while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0');
		}
		int longs = 0;
		while (*f == 'l' || *f == 'h' || *f == 'z') { if (*f == 'l') longs++; f++; }
		char c = *f ? *f++ : 0;
		char *end = b + sizeof b, *p;
		switch (c) {
		case 'd': case 'i': {
			long long v = longs >= 2 ? va_arg(ap, long long) : longs == 1 ? va_arg(ap, long) : va_arg(ap, int);
			bool neg = v < 0;
			p = digits(end, neg ? 0ULL - (unsigned long long)v : (unsigned long long)v, 10, false);
			field(o, p, (int)(end - p), neg, width, left, zero);
			break;
		}
		case 'u': case 'x': case 'X': case 'o': {
			unsigned long long v = longs >= 2 ? va_arg(ap, unsigned long long)
			                     : longs == 1 ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
			p = digits(end, v, c == 'u' ? 10 : c == 'o' ? 8 : 16, c == 'X');
			field(o, p, (int)(end - p), false, width, left, zero);
			break;
		}
		case 'p': {
			p = digits(end, (uintptr_t)va_arg(ap, void *), 16, false);
			*--p = 'x'; *--p = '0';
			field(o, p, (int)(end - p), false, width, left, false);
			break;
		}
		case 'c': b[0] = (char)va_arg(ap, int); field(o, b, 1, false, width, left, false); break;
		case 's': {
			const char *s = va_arg(ap, const char *);
			if (!s) s = "(null)";
			int len = (int)strlen(s);
			if (prec >= 0 && len > prec) len = prec;
			field(o, s, len, false, width, left, false);
			break;
		}
		case 'f': case 'F': {
			double v = va_arg(ap, double);
			if (prec < 0) prec = 6;
			if (prec > 9) prec = 9;
			bool neg = v < 0;
			if (neg) v = -v;
			unsigned long long scale = 1;
			for (int i = 0; i < prec; i++) scale *= 10;
			unsigned long long whole = (unsigned long long)v;
			unsigned long long frac = (unsigned long long)((v - (double)whole) * (double)scale + 0.5);
			if (frac >= scale) { whole++; frac -= scale; }
			p = end;
			if (prec > 0) {
				for (int i = 0; i < prec; i++) { *--p = (char)('0' + frac % 10); frac /= 10; }
				*--p = '.';
			}
			p = digits(p, whole, 10, false);
			field(o, p, (int)(end - p), neg, width, left, zero);
			break;
		}
		case '%': o.put('%'); break;
		case 0: break;
		default: o.put('%'); o.put(c); break;
		}
	}
	return (int)o.n;
}

char log_store[MESSAGELOG_SIZE];

} // namespace

namespace mculib {

int chvsnprintf(char *s, size_t size, const char *fmt, va_list ap) {
	Out o{s, size, 0};
	int n = format(o, fmt, ap);
	if (size) s[o.n < size ? o.n : size - 1] = 0;
	return n;
}
int chsnprintf(char *s, size_t size, const char *fmt, ...) {
	va_list ap; va_start(ap, fmt);
	int n = chvsnprintf(s, size, fmt, ap);
	va_end(ap);
	return n;
}

MessageLog::MessageLog(char *buffer, uint32_t sizeBytes) : buf_(buffer), mask_(sizeBytes - 1), written_(0) {
	memset(buf_, 0, sizeBytes);
}

void MessageLog::append(std::string_view text, bool newLine) {
	/* Each byte goes to written_'s slot; claiming the slots first keeps appends from
	   interrupts and the main program from overwriting each other. */
	uint32_t n = (uint32_t)text.size() + (newLine ? 1 : 0);
	uint32_t at = __atomic_fetch_add(&written_, n, __ATOMIC_RELAXED);
	for (uint32_t i = 0; i < text.size(); i++) buf_[(at + i) & mask_] = text[i];
	if (newLine) buf_[(at + n - 1) & mask_] = '\n';
}

void MessageLog::printf(const char *fmt, ...) {
	char line[128];
	va_list ap; va_start(ap, fmt);
	int n = chvsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	if (n > (int)sizeof line - 1) n = sizeof line - 1;
	if (n > 0) append(std::string_view(line, (size_t)n));
}

static void reverse(char *a, uint32_t n) {
	for (uint32_t i = 0, j = n; i + 1 < j; i++, j--) { char t = a[i]; a[i] = a[j - 1]; a[j - 1] = t; }
}

void MessageLog::rotate() {
	uint32_t size = mask_ + 1, start = written_ & mask_;
	if (written_ >= size) {
		if (start) {                           /* turn the ring so the oldest byte comes first */
			reverse(buf_, start);
			reverse(buf_ + start, size - start);
			reverse(buf_, size);
		}
		memmove(buf_, buf_ + 1, size - 1);     /* drop the oldest byte: room for the terminating 0 */
		written_ = size - 1;
	}
	buf_[written_] = 0;
}

uint32_t MessageLog::bytesWritten() { return written_; }

const char *MessageLog::text(uint32_t from) {
	rotate();
	return buf_ + (from < written_ ? from : written_);
}

MessageLog messageLog(log_store, MESSAGELOG_SIZE);

} // namespace mculib

extern "C" const char *dmesg() { return mculib::messageLog.text(0); }
extern "C" const char *dmesg1(uint32_t startPos) { return mculib::messageLog.text(startPos); }
