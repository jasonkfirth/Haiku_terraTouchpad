/*
 * Project: Haiku Terra Touchpad Port
 * File: FuzzELANReport.cpp
 * Purpose: fuzz sequences of production ELAN packets under sanitizers.
 * Responsibilities: truncated frames, arbitrary IDs and state transitions.
 * This does not emulate I2C hardware or use Haiku kernel headers.
 * Distributed under the terms of the MIT license.
 */
#include "ELANReport.h"
#include <cstdlib>

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	ELANReport parser;
	parser.Configure(4000, 3000, true);
	int64_t now = 0;
	size_t offset = 0;
	while (offset < size) {
		size_t length = data[offset];
		if (length == 0)
			length = 1;
		if (length > 48)
			length = 48;
		if (length > size - offset)
			length = size - offset;
		elan_movement movement = {};
		const auto result = parser.Decode(data + offset, length, now, movement);
		if (result == ELANReport::VALID && (movement.x > 4000 || movement.y > 3000
			|| movement.fingers > 31 || movement.buttons > 7 || movement.pointer > 5
			|| (movement.pointer != 0
				&& (movement.fingers & (1U << (movement.pointer - 1))) == 0))) {
			std::abort();
		}
		parser.ReleaseIfExpired(now, movement);
		now += 10000;
		offset += length;
	}
	return 0;
}
/* end of FuzzELANReport.cpp */
