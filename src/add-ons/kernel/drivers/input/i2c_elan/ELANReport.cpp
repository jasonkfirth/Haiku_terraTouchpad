/*
 * Project: Haiku Terra Touchpad Port
 * File: ELANReport.cpp
 * Purpose: translate complete ELAN input frames into checked movements.
 * Responsibilities: wire bounds, packed contacts, click release and pinch deltas.
 * This file contains no transport, user memory access or floating point math.
 * Distributed under the terms of the MIT license.
 */
#include "ELANReport.h"

/* ------------------------------------------------------------------------- */
/* Wire format and bounded arithmetic                                        */
/* ------------------------------------------------------------------------- */

/*
 * Frame layout, including the I2C-HID length prefix:
 *   0..1: little-endian total length, 2: report ID (0x5d or 0x60)
 *   3: buttons in bits 0..2, logical contacts in bits 3..7
 *   4..28: five-byte records packed by active contact, in logical ID order
 *   30: hover flag (bit 6)
 *   33..37: high-precision widths indexed by LOGICAL contact ID.
 * Normal coordinates use two packed 12-bit values. Precision coordinates use
 * two big-endian 16-bit values. Byte 4 of each record is pressure.
 */
static uint16_t
read_le16(const uint8_t* data)
{
	return static_cast<uint16_t>(data[0] | (uint16_t(data[1]) << 8));
}

static int32_t
contact_distance(int32_t dx, int32_t dy)
{
	// Each coordinate fits in 16 bits. The squared sum needs up to 33 bits.
	uint64_t value = static_cast<uint64_t>(int64_t(dx) * dx)
		+ static_cast<uint64_t>(int64_t(dy) * dy);
	uint64_t bit = uint64_t(1) << 32;
	uint64_t result = 0;
	while (bit > value)
		bit >>= 2;
	while (bit != 0) {
		if (value >= result + bit) {
			value -= result + bit;
			result = (result >> 1) + bit;
		} else
			result >>= 1;
		bit >>= 2;
	}
	// sqrt(2 * 65535^2) is less than 92682, well inside int32_t.
	return static_cast<int32_t>(result);
}

/* ------------------------------------------------------------------------- */
/* Parser state                                                              */
/* ------------------------------------------------------------------------- */

ELANReport::ELANReport()
	:	fMaxX(0),
		fMaxY(0),
		fTerra(false)
{
	Reset();
}

bool
ELANReport::Configure(uint16_t maxX, uint16_t maxY, bool terra)
{
	fMaxX = maxX;
	fMaxY = maxY;
	fTerra = terra;
	Reset();
	return maxX != 0 && maxY != 0;
}

void
ELANReport::Reset()
{
	fButtons = 0;
	fLastRawClick = 0;
	fPinchFingers = 0;
	fPinchDistance = 0;
	fPointer = 0;
	fDragFingers = 0;
}

ELANReport::result
ELANReport::Decode(const uint8_t* data, size_t length, int64_t now,
	elan_movement& movement)
{
	movement = {};
	if (data == NULL || length < 2 || now < 0 || fMaxX == 0 || fMaxY == 0)
		return INVALID;
	const size_t frameLength = read_le16(data);
	if (frameLength == 0 || frameLength == 2)
		return EMPTY;
	if (frameLength > length || frameLength < kStandardSize)
		return INVALID;
	const bool precision = data[2] == 0x60;
	if ((!precision && data[2] != 0x5d)
		|| frameLength != (precision ? kPrecisionSize : kStandardSize)) {
		return INVALID;
	}

	elan_movement decoded = {};
	decoded.clickpad = fTerra;
	decoded.fingers = static_cast<uint8_t>(data[3] >> 3);
	const uint8_t rawButtons = data[3] & 7;
	unsigned count = 0;
	uint32_t sumX = 0, sumY = 0, sumPressure = 0, sumWidth = 0;
	int32_t firstX = 0, firstY = 0, secondX = 0, secondY = 0;
	struct contact_data {
		uint32_t x, y;
		uint8_t pressure, width;
	} contacts[5] = {};
	for (unsigned finger = 0; finger < 5; finger++) {
		if ((decoded.fingers & (1U << finger)) == 0)
			continue;
		const uint8_t* contact = data + 4 + count * 5;
		const uint32_t x = precision
			? (uint32_t(contact[0]) << 8) | contact[1]
			: (uint32_t(contact[0] & 0xf0) << 4) | contact[1];
		const uint32_t y = precision
			? (uint32_t(contact[2]) << 8) | contact[3]
			: (uint32_t(contact[0] & 0x0f) << 8) | contact[2];
		if (x > fMaxX || y > fMaxY)
			return INVALID;
		const uint8_t width = precision ? data[33 + finger] : contact[3];
		const uint8_t widthX = width & 15;
		const uint8_t widthY = width >> 4;
		contacts[finger] = {x, y, contact[4], widthX > widthY ? widthX : widthY};
		sumX += x;
		sumY += y;
		sumPressure += contact[4];
		sumWidth += widthX > widthY ? widthX : widthY;
		if (count == 0) {
			firstX = static_cast<int32_t>(x);
			firstY = static_cast<int32_t>(y);
		} else if (count == 1) {
			secondX = static_cast<int32_t>(x);
			secondY = static_cast<int32_t>(y);
		}
		count++;
	}

	// Do not synthesize a touch from a hovering contact.
	if ((data[30] & 0x40) != 0) {
		count = 0;
		decoded.fingers = 0;
	}
	if (count != 0) {
		decoded.x = sumX / count;
		decoded.y = sumY / count;
		decoded.pressure = static_cast<uint8_t>(sumPressure / count);
		// Beta 6 uses Synaptics width encodings: 0 = two, 1 = three or more.
		unsigned width = sumWidth / count;
		if (width < 4)
			width = 4;
		decoded.width = count == 2 ? 0 : count > 2 ? 1 : static_cast<uint8_t>(width);
	}

	/*
	 * Terra's central click bit is noisy. Only initiate a click in its outer
	 * fifth, as in the hardware-tested port. The bottom-right region selects
	 * right click; other accepted presses select left. Raw ELAN Y increases
	 * towards the top, unlike Linux's inverted ABS_MT_POSITION_Y.
	 * Once pressed, retain that selection across contact changes and motion.
	 * Only a real raw click refreshes the deadline. Otherwise a finger resting
	 * on the pad after click-up could hold the button indefinitely.
	 */
	if (fTerra) {
		const uint32_t band = fMaxY / 5U;
		unsigned clickFinger = 5;
		for (unsigned finger = 0; finger < 5; finger++) {
			if ((decoded.fingers & (1U << finger)) == 0)
				continue;
			const uint32_t y = contacts[finger].y;
			if ((y < band || y > fMaxY - band)
				&& (clickFinger == 5 || y < contacts[clickFinger].y)) {
				clickFinger = finger;
			}
		}
		// This is a single-switch clickpad, not three physical mouse buttons.
		if ((rawButtons & 1) != 0 && count != 0
			&& (fButtons != 0 || clickFinger != 5)) {
			if (fButtons == 0) {
				const contact_data& click = contacts[clickFinger];
				fButtons = click.y < band && click.x >= fMaxX / 2U ? 2 : 1;
			}
			fLastRawClick = now;
		} else if (fButtons != 0 && (now < fLastRawClick
			|| now - fLastRawClick >= (count == 0 ? kContactLossHold : kReleaseHold))) {
			fButtons = 0;
		}
	} else {
		fButtons = rawButtons;
		if (rawButtons != 0)
			fLastRawClick = now;
	}
	decoded.buttons = fButtons;

	/*
	 * A thumb at the bottom can hold the switch while another finger moves.
	 * Select an actual contact, not their centroid, and keep its identity until
	 * it leaves. A newly added finger may take over from a bottom-band thumb.
	 * The consumer rebases motion on identity changes instead of jumping from
	 * the old thumb coordinate to the new finger's coordinate.
	 */
	if (fTerra && fButtons != 0 && count != 0) {
		unsigned candidate = 5;
		for (unsigned finger = 0; finger < 5; finger++) {
			if ((decoded.fingers & (1U << finger)) != 0
				&& (candidate == 5 || contacts[finger].y > contacts[candidate].y)) {
				candidate = finger;
			}
		}
		const bool missing = fPointer == 0
			|| (decoded.fingers & (1U << (fPointer - 1))) == 0;
		const bool addedFinger = (decoded.fingers & ~fDragFingers) != 0;
		if (missing || (addedFinger && contacts[fPointer - 1].y < fMaxY / 5U
			&& contacts[candidate].y >= fMaxY / 5U)) {
			fPointer = static_cast<uint8_t>(candidate + 1);
		}
		const contact_data& pointer = contacts[fPointer - 1];
		decoded.x = pointer.x;
		decoded.y = pointer.y;
		decoded.pressure = pointer.pressure;
		// A pressed fingertip spreads. Do not translate that into Synaptics
		// palm width while the physical drag is active. Non-click palm filtering
		// is unchanged, and the contact bitmap still describes every finger.
		decoded.width = pointer.width < 4 ? 4 : pointer.width > 7 ? 7 : pointer.width;
		decoded.pointer = fPointer;
	} else
		fPointer = 0;
	fDragFingers = fButtons != 0 ? decoded.fingers : 0;

	// Compare the same logical pair only. Replacing a finger is not a pinch.
	if (count == 2 && decoded.buttons == 0) {
		const int32_t distance = contact_distance(firstX - secondX, firstY - secondY);
		if (fPinchFingers == decoded.fingers)
			decoded.pinch = distance - fPinchDistance;
		fPinchFingers = decoded.fingers;
		fPinchDistance = distance;
	} else {
		fPinchFingers = 0;
		fPinchDistance = 0;
	}
	movement = decoded;
	return VALID;
}

bool
ELANReport::ReleaseIfExpired(int64_t now, elan_movement& movement)
{
	if (fButtons == 0 || now < 0 || (now >= fLastRawClick
		&& now - fLastRawClick < kContactLossHold)) {
		return false;
	}
	Reset();
	movement = {};
	movement.clickpad = fTerra;
	return true;
}

/* end of ELANReport.cpp */
