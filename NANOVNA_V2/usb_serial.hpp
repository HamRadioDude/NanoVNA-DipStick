/*
 * DipStick for the NanoVNA V2: the USB port as a serial port (CDC ACM), for the console
 * PC programs such as NanoVNA-Saver use. Written for DipStick, on libopencm3's USB device
 * stack (LGPL v3 or later). Replaces mculib's usbserial, which has no licence.
 *
 * DipStick is free software: you can redistribute it and/or modify it under the terms of
 * the GNU General Public License as published by the Free Software Foundation, either
 * version 3 of the License, or (at your option) any later version.
 *
 * The unit keeps the USB identity the NanoVNA V2 has always had (04B4:0008), so the PC
 * programs that look for a NanoVNA V2 find it as before.
 */
#pragma once
#include <stdint.h>
#include <string.h>

class USBSerial {
public:
	typedef void (*ReceiveFn)(uint8_t *s, int len);

	/* Starts the port. The baud rate means nothing on USB and is ignored. */
	void begin(int baud);
	/* Called from the USB interrupt with each packet the PC sends. */
	void setReceiveCallback(ReceiveFn fn);

	/* Queues up to 64 bytes in one packet; false if the last packet has not gone yet. */
	bool trySend(const char *s, int len);
	/* Sends everything, waiting for each packet to go. */
	void print(const char *s, int len);
	void print(const char *s) { print(s, (int)strlen(s)); }
	void println(const char *s) { print(s); print("\r\n", 2); }
	void print(int64_t v);
	void println(int64_t v) { print(v); print("\r\n", 2); }
};
