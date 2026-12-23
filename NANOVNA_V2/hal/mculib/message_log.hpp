/* DipStick hal (GPL v3 or later): the message log, a ring of text in RAM that printk() writes to.
 * MESSAGELOG_SIZE bytes (a power of two, 1024 unless the build sets it). The oldest text is
 * overwritten once it is full. dmesg() gives it back as one string, oldest first. */
#pragma once
#include <stdint.h>
#include <string_view>

namespace mculib {
	class MessageLog {
	public:
		MessageLog(char *buffer, uint32_t sizeBytes);
		void append(std::string_view text, bool newLine = false);
		void printf(const char *fmt, ...);
		void rotate();                 /* oldest text first, and a terminating 0 */
		uint32_t bytesWritten();       /* bytes appended so far (moves when rotate() runs) */
		const char *text(uint32_t from);  /* the log from byte count 'from' (rotates first) */
	private:
		char *buf_;
		uint32_t mask_;               /* size - 1 */
		volatile uint32_t written_;   /* bytes appended so far */
	};
	extern MessageLog messageLog;
}

extern "C" const char *dmesg();
extern "C" const char *dmesg1(uint32_t startPos);
