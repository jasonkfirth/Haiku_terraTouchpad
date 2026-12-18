/*
 * Project: Haiku Terra Touchpad Port
 * File: ELANReport.h
 * Purpose: decode ELAN packets and retain click/gesture state.
 * Responsibilities: checked wire decoding, contact identity and click debounce.
 * This file contains no Haiku ABI, I2C operations, allocation or locking.
 * The caller serializes access and supplies monotonic microsecond timestamps.
 * Distributed under the terms of the MIT license.
 */
#ifndef ELAN_REPORT_H
#define ELAN_REPORT_H

#include <stddef.h>
#include <stdint.h>

struct elan_movement {
	uint32_t x;
	uint32_t y;
	uint8_t pressure;
	uint8_t width;
	uint8_t fingers;
	uint8_t buttons;
	bool clickpad;
	uint8_t pointer;
	int32_t pinch;
};

class ELANReport {
public:
	enum result { VALID, EMPTY, INVALID };
	static const size_t kStandardSize = 34;
	static const size_t kPrecisionSize = 39;
	static const int64_t kReleaseHold = 40000;
	static const int64_t kContactLossHold = 80000;

						ELANReport();
	bool				Configure(uint16_t maxX, uint16_t maxY, bool terra);
	void				Reset();
	result				Decode(const uint8_t* data, size_t length, int64_t now,
							elan_movement& movement);
	bool				ReleaseIfExpired(int64_t now, elan_movement& movement);

private:
	uint16_t			fMaxX;
	uint16_t			fMaxY;
	bool				fTerra;
	uint8_t				fButtons;
	int64_t				fLastRawClick;
	uint8_t				fPinchFingers;
	int32_t				fPinchDistance;
	uint8_t				fPointer;
	uint8_t				fDragFingers;
};

#endif
/* end of ELANReport.h */
