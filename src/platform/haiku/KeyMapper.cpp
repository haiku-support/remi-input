/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "KeyMapper.h"

#include <cctype>

#include "../../common/Keysyms.h"
#include "../../common/Utf8.h"


namespace haikurime {
namespace haiku {


namespace {


struct SpecialKey {
	uint32_t	key;		/* Haiku "key" field, USB HID usage id */
	uint32_t	keysym;
};


/*! Keys whose Haiku/HID code does not denote a printable character.
	Letters, digits and punctuation are intentionally absent: they are
	resolved through "raw_char" / "bytes" so non-US layouts work.
*/
const SpecialKey kSpecialKeys[] = {
	{ 0x28, keysym::kReturn },
	{ 0x29, keysym::kEscape },
	{ 0x2a, keysym::kBackSpace },
	{ 0x2b, keysym::kTab },
	{ 0x39, keysym::kCapsLock },
	{ 0x3a, keysym::kF1 },
	{ 0x3b, keysym::kF1 + 1 },
	{ 0x3c, keysym::kF1 + 2 },
	{ 0x3d, keysym::kF1 + 3 },
	{ 0x3e, keysym::kF1 + 4 },
	{ 0x3f, keysym::kF1 + 5 },
	{ 0x40, keysym::kF1 + 6 },
	{ 0x41, keysym::kF1 + 7 },
	{ 0x42, keysym::kF1 + 8 },
	{ 0x43, keysym::kF1 + 9 },
	{ 0x44, keysym::kF1 + 10 },
	{ 0x45, keysym::kF1 + 11 },
	{ 0x46, keysym::kPrint },
	{ 0x47, keysym::kScrollLock },
	{ 0x48, keysym::kPause },
	{ 0x49, keysym::kInsert },
	{ 0x4a, keysym::kHome },
	{ 0x4b, keysym::kPageUp },
	{ 0x4c, keysym::kDelete },
	{ 0x4d, keysym::kEnd },
	{ 0x4e, keysym::kPageDown },
	{ 0x4f, keysym::kRight },
	{ 0x50, keysym::kLeft },
	{ 0x51, keysym::kDown },
	{ 0x52, keysym::kUp },
	{ 0x53, keysym::kNumLock },
	{ 0x54, keysym::kKeypadDivide },
	{ 0x55, keysym::kKeypadMultiply },
	{ 0x56, keysym::kKeypadSubtract },
	{ 0x57, keysym::kKeypadAdd },
	{ 0x58, keysym::kKeypadEnter },
	{ 0x59, keysym::kKeypad0 + 1 },
	{ 0x5a, keysym::kKeypad0 + 2 },
	{ 0x5b, keysym::kKeypad0 + 3 },
	{ 0x5c, keysym::kKeypad0 + 4 },
	{ 0x5d, keysym::kKeypad0 + 5 },
	{ 0x5e, keysym::kKeypad0 + 6 },
	{ 0x5f, keysym::kKeypad0 + 7 },
	{ 0x60, keysym::kKeypad0 + 8 },
	{ 0x61, keysym::kKeypad0 + 9 },
	{ 0x62, keysym::kKeypad0 },
	{ 0x63, keysym::kKeypadDecimal },
	{ 0x64, keysym::kIsoLevel3Shift },
	{ 0x65, keysym::kMenu },
	{ 0x67, keysym::kKeypadEqual },
	{ 0x68, keysym::kF1 + 12 },
	{ 0x69, keysym::kF1 + 13 },
	{ 0x6a, keysym::kF1 + 14 },
	{ 0x6b, keysym::kF1 + 15 },
	{ 0x6c, keysym::kF1 + 16 },
	{ 0x6d, keysym::kF1 + 17 },
	{ 0x6e, keysym::kF1 + 18 },
	{ 0x6f, keysym::kF1 + 19 },
	{ 0x70, keysym::kF1 + 20 },
	{ 0x71, keysym::kF1 + 21 },
	{ 0x72, keysym::kF1 + 22 },
	{ 0x73, keysym::kF1 + 23 },
	{ 0xe0, keysym::kControlLeft },
	{ 0xe1, keysym::kShiftLeft },
	{ 0xe2, keysym::kAltLeft },
	{ 0xe3, keysym::kSuperLeft },
	{ 0xe4, keysym::kControlRight },
	{ 0xe5, keysym::kShiftRight },
	{ 0xe6, keysym::kAltRight },
	{ 0xe7, keysym::kSuperRight },
};


uint32_t
SpecialKeysym(uint32_t key)
{
	for (size_t i = 0; i < sizeof(kSpecialKeys) / sizeof(kSpecialKeys[0]);
			i++) {
		if (kSpecialKeys[i].key == key)
			return kSpecialKeys[i].keysym;
	}
	return 0;
}


bool
IsModifierKey(uint32_t key)
{
	return key >= 0xe0 && key <= 0xe7;
}


uint32_t
RimeModifiers(uint32_t haikuModifiers)
{
	uint32_t modifiers = 0;
	if ((haikuModifiers & modifier::kShift) != 0)
		modifiers |= kRimeShiftMask;
	if ((haikuModifiers & modifier::kCapsLock) != 0)
		modifiers |= kRimeLockMask;
	if ((haikuModifiers & modifier::kControl) != 0)
		modifiers |= kRimeControlMask;
	if ((haikuModifiers & modifier::kOption) != 0)
		modifiers |= kRimeAltMask;
	if ((haikuModifiers & modifier::kCommand) != 0)
		modifiers |= kRimeSuperMask;
	return modifiers;
}


/*! Last-resort table for events that carry no usable "key" field. Ambiguous
	codes follow the navigation interpretation; function keys are normally
	identified by their HID code before this table is consulted.
*/
uint32_t
ControlCharKeysym(uint32_t code)
{
	switch (code) {
		case 0x01: return keysym::kHome;
		case 0x04: return keysym::kEnd;
		case 0x05: return keysym::kInsert;
		case 0x08: return keysym::kBackSpace;
		case 0x09: return keysym::kTab;
		case 0x0a: return keysym::kReturn;
		case 0x0b: return keysym::kPageUp;
		case 0x0c: return keysym::kPageDown;
		case 0x0d: return keysym::kReturn;
		case 0x1b: return keysym::kEscape;
		case 0x1c: return keysym::kLeft;
		case 0x1d: return keysym::kRight;
		case 0x1e: return keysym::kUp;
		case 0x1f: return keysym::kDown;
		case 0x7f: return keysym::kDelete;
	}
	return 0;
}


uint32_t
KeysymForCodePoint(uint32_t codePoint)
{
	if (codePoint <= 0xff)
		return codePoint;
	return keysym::kUnicodeBase | codePoint;
}


} // namespace


KeyMapping
MapKey(const HaikuKeyInput& input, const KeymapInfo* keymap)
{
	KeyMapping result;

	uint32_t modifiers = RimeModifiers(input.modifiers);
	if (!input.isKeyDown)
		modifiers |= kRimeReleaseMask;
	result.event.released = !input.isKeyDown;

	/* Modifier keys must come from the active keymap: BeOS/Haiku keycodes
	   are not USB HID ids. Rime needs modifier events (Shift release
	   toggles ascii_mode), but they must never be consumed. */
	uint32_t modifierKeysym = 0;
	if (keymap != NULL && input.hasKey) {
		const uint32_t key = input.key;
		if (key == keymap->leftShift) modifierKeysym = keysym::kShiftLeft;
		else if (key == keymap->rightShift) modifierKeysym = keysym::kShiftRight;
		else if (key == keymap->leftControl) modifierKeysym = keysym::kControlLeft;
		else if (key == keymap->rightControl) modifierKeysym = keysym::kControlRight;
		else if (key == keymap->leftOption) modifierKeysym = keysym::kAltLeft;
		else if (key == keymap->rightOption) modifierKeysym = keysym::kAltRight;
		else if (key == keymap->leftCommand) modifierKeysym = keysym::kSuperLeft;
		else if (key == keymap->rightCommand) modifierKeysym = keysym::kSuperRight;
		else if (key == keymap->capsLock) modifierKeysym = keysym::kCapsLock;
		else if (key == keymap->numLock) modifierKeysym = keysym::kNumLock;
		else if (key == keymap->scrollLock) modifierKeysym = keysym::kScrollLock;
	}
	if (modifierKeysym == 0 && input.hasKey && IsModifierKey(input.key)) {
		switch (input.key) {
			case 0xe0: modifierKeysym = keysym::kControlLeft; break;
			case 0xe1: modifierKeysym = keysym::kShiftLeft; break;
			case 0xe2: modifierKeysym = keysym::kAltLeft; break;
			case 0xe3: modifierKeysym = keysym::kSuperLeft; break;
			case 0xe4: modifierKeysym = keysym::kControlRight; break;
			case 0xe5: modifierKeysym = keysym::kShiftRight; break;
			case 0xe6: modifierKeysym = keysym::kAltRight; break;
			case 0xe7: modifierKeysym = keysym::kSuperRight; break;
		}
	}
	if (modifierKeysym != 0) {
		result.mapped = true;
		result.modifier = true;
		result.event.keycode = modifierKeysym;
		result.event.modifiers = modifiers;
		return result;
	}

	/* Command shortcuts belong to the focused application. The input method
	   must never eat Cmd+C/V/X/A, Cmd+Tab, etc. */
	if ((input.modifiers & modifier::kCommand) != 0)
		return result;

	/* Decode the text produced by the key. */
	bool hasProduced = false;
	uint32_t produced = 0;
	if (input.hasBytes && !input.bytes.empty()
			&& utf8::IsValid(input.bytes)) {
		size_t offset = 0;
		hasProduced = utf8::DecodeNext(input.bytes, offset, produced);
	}

	const bool producedPrintable = hasProduced && produced >= 0x20
		&& produced != 0x7f;
	const bool producedControl = hasProduced
		&& (produced < 0x20 || produced == 0x7f);
	const bool rawPrintable = input.hasRawChar
		&& input.rawChar >= 0x20 && input.rawChar != 0x7f;
	const bool textModifiers = (input.modifiers
		& (modifier::kControl | modifier::kOption
			| modifier::kCommand)) != 0;

	const bool keypadKey = input.hasKey
		&& input.key >= 0x59 && input.key <= 0x63;
	const uint32_t special = input.hasKey
		? SpecialKeysym(input.key) : 0;

	/* Printable text first. Haiku keycodes overlap the old HID table range
	   (e.g. a keycode that looks like F3 can still produce 'a'), so the
	   produced character is authoritative whenever there is one. */
	if (producedPrintable) {
		const bool producedDiffers = input.hasRawChar
			&& produced != input.rawChar;
		if (produced > 0x7e || (textModifiers && producedDiffers)) {
			result.mapped = true;
			result.event.keycode = KeysymForCodePoint(produced);
			result.event.modifiers = modifiers & ~(kRimeShiftMask
				| kRimeLockMask | kRimeControlMask | kRimeAltMask
				| kRimeSuperMask);
			return result;
		}
		/* Shifted punctuation/digits must use the character produced by
		   the keymap. Sending 'slash' + Shift makes Rime commit '/', not
		   '?'; the same applies to Shift+1 -> '!' and Shift+; -> ':'.
		   Keep the special letter behavior (raw letter + Shift) so Rime's
		   schema can handle uppercase/inline-ASCII transitions. */
		if ((input.modifiers & modifier::kShift) != 0
			&& (input.modifiers & (modifier::kControl | modifier::kOption
				| modifier::kCommand)) == 0
			&& produced != ' '
			&& std::isalpha(static_cast<unsigned char>(produced)) == 0) {
			result.mapped = true;
			result.event.keycode = KeysymForCodePoint(produced);
			result.event.modifiers = modifiers & ~kRimeShiftMask;
			return result;
		}
		if (rawPrintable) {
			result.mapped = true;
			result.event.keycode = input.rawChar;
			result.event.modifiers = modifiers;
			return result;
		}
		result.mapped = true;
		result.event.keycode = KeysymForCodePoint(produced);
		result.event.modifiers = modifiers;
		return result;
	}

	/* Ctrl+letter and friends produce a control byte. */
	if (rawPrintable) {
		result.mapped = true;
		result.event.keycode = input.rawChar;
		result.event.modifiers = modifiers;
		return result;
	}

	/* Keypad with NumLock off navigates. */
	if (keypadKey && producedControl) {
		const uint32_t navigation = ControlCharKeysym(produced);
		if (navigation != 0) {
			result.mapped = true;
			result.event.keycode = navigation;
			result.event.modifiers = modifiers;
			return result;
		}
	}

	if (special != 0) {
		result.mapped = true;
		result.event.keycode = special;
		result.event.modifiers = modifiers;
		return result;
	}

	if (producedControl) {
		const uint32_t navigation = ControlCharKeysym(produced);
		if (navigation != 0) {
			result.mapped = true;
			result.event.keycode = navigation;
			result.event.modifiers = modifiers;
			return result;
		}
	}

	/* Nothing usable: the method must pass the original message. */
	return result;
}

} // namespace haiku
} // namespace haikurime
