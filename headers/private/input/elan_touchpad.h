/*
 * Project: Haiku Terra Touchpad Port
 * File: elan_touchpad.h
 * Purpose: identify ELAN samples within Beta 6's existing touchpad ABI.
 * Responsibilities: share contact and button ownership between driver and consumer.
 * This does not change touchpad_movement layout or define generic gestures.
 * wheel_zdelta holds integer contact-distance change; wheel_wdelta is the tag.
 * For the clickpad tag, buttons are already mapped and wheel_xdelta identifies
 * the selected pointer contact (logical slot + 1, or zero without a pointer).
 * The current Terra polling path has untrustworthy lift reports. Its consumer
 * must not synthesize taps from this tag until that transport defect is fixed.
 * Distributed under the terms of the MIT license.
 */
#ifndef ELAN_TOUCHPAD_H
#define ELAN_TOUCHPAD_H
#define ELAN_PINCH_EVENT_MARKER 0x454c414e
#define ELAN_CLICKPAD_EVENT_MARKER 0x454c4143
#endif
/* end of elan_touchpad.h */
