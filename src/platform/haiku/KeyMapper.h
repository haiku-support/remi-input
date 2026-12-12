/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_PLATFORM_HAIKU_KEY_MAPPER_H
#define HAIKURIME_PLATFORM_HAIKU_KEY_MAPPER_H


#include <cstdint>
#include <string>

#include "../../common/Types.h"


namespace haikurime {
namespace haiku {


/*! Values of the "modifiers" field of B_KEY_DOWN / B_KEY_UP on Haiku.
	Kept here so that the mapper stays testable without Haiku headers;
	tests/haiku/link_check.cpp asserts these match InterfaceDefs.h on the
	target SDK.
*/
namespace modifier {
	constexpr uint32_t kShift		= 0x00000001;
	constexpr uint32_t kCommand		= 0x00000002;
	constexpr uint32_t kControl		= 0x00000004;
	constexpr uint32_t kCapsLock	= 0x00000008;
	constexpr uint32_t kScrollLock	= 0x00000010;
	constexpr uint32_t kNumLock		= 0x00000020;
	constexpr uint32_t kOption		= 0x00000040;
	constexpr uint32_t kMenu		= 0x00000080;
	constexpr uint32_t kLeftShift	= 0x00000100;
	constexpr uint32_t kRightShift	= 0x00000200;
	constexpr uint32_t kLeftCommand	= 0x00000400;
	constexpr uint32_t kRightCommand = 0x00000800;
	constexpr uint32_t kLeftControl	= 0x00001000;
	constexpr uint32_t kRightControl = 0x00002000;
	constexpr uint32_t kLeftOption	= 0x00004000;
	constexpr uint32_t kRightOption	= 0x00008000;

	/*! Combined bits: a binding is meaningful only if one of these is set. */
	constexpr uint32_t kCombined = kShift | kCommand | kControl | kOption;
}


/*! A key event as delivered by input_server. The mapper does not depend on
	BMessage; the platform layer fills this from B_KEY_DOWN / B_KEY_UP.
*/
struct HaikuKeyInput {
	/*! "key": Haiku/HID usage code of the physical key. */
	uint32_t	key = 0;
	/*! "raw_char": unmodified character produced by the key, low 7 bits. */
	uint32_t	rawChar = 0;
	/*! "modifiers": Haiku modifier mask. */
	uint32_t	modifiers = 0;
	/*! "bytes": UTF-8 text produced by the key, may be empty. */
	std::string	bytes;

	bool		hasKey = false;
	bool		hasRawChar = false;
	bool		hasBytes = false;
	bool		isKeyDown = true;
	bool		isRepeat = false;
};


/*! Modifier keycodes from the active Haiku keymap (public key_map). */
struct KeymapInfo {
	uint32_t leftShift = 0;
	uint32_t rightShift = 0;
	uint32_t leftControl = 0;
	uint32_t rightControl = 0;
	uint32_t leftOption = 0;
	uint32_t rightOption = 0;
	uint32_t leftCommand = 0;
	uint32_t rightCommand = 0;
	uint32_t capsLock = 0;
	uint32_t numLock = 0;
	uint32_t scrollLock = 0;
};


struct KeyMapping {
	/*! False when the event should be passed through untouched. */
	bool		mapped = false;
	/*! True for Shift/Control/Alt/Command/CapsLock keys. The composition
		layer never consumes modifier keys; it only tracks them. */
	bool		modifier = false;
	KeyEvent	event;
};


/*! Maps a Haiku key event to a Rime keysym plus RimeModifier mask.
	Rules (documented in docs/adr/0003-key-mapping.md):

	- Modifier keys themselves are mapped to their keysyms but are not
	  consumed by the composition layer.
	- Printable ASCII produced without Control/Alt/Super is sent as the
	  unmodified key plus a Shift/Lock mask, so that Shift+1 arrives as
	  '1' + Shift and Rime can apply the schema's punctuation rules.
	- Non-ASCII text produced by the active keyboard layout (dead keys,
	  AltGr, accented letters) is sent as the produced code point, so
	  layouts do not have to be hard coded.
	- Control/Alt/Super combinations that produce printable text (AltGr)
	  drop those modifiers; combinations that produce a control byte fall
	  back to the raw character plus modifiers (Ctrl+C -> 'c' + Control).
	- Function, navigation, keypad-with-NumLock-off and modifier keys are
	  resolved through the HID usage table.
*/
KeyMapping MapKey(const HaikuKeyInput& input,
	const KeymapInfo* keymap = NULL);


} // namespace haiku
} // namespace haikurime


#endif // HAIKURIME_PLATFORM_HAIKU_KEY_MAPPER_H
