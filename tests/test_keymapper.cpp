/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "TestHarness.h"

#include "../src/common/Keysyms.h"
#include "../src/platform/haiku/KeyMapper.h"


using namespace haikurime;
using namespace haikurime::haiku;


namespace {


HaikuKeyInput
MakeInput(uint32_t key, uint32_t rawChar, uint32_t modifiers,
	const std::string& bytes)
{
	HaikuKeyInput input;
	input.key = key;
	input.rawChar = rawChar;
	input.modifiers = modifiers;
	input.bytes = bytes;
	input.hasKey = key != 0;
	input.hasRawChar = rawChar != 0;
	input.hasBytes = true;
	input.isKeyDown = true;
	return input;
}


} // namespace


HAR_TEST(KeyMapperPlainLetter)
{
	KeyMapping mapping = MapKey(MakeInput(0x04, 'a', 0, "a"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK(!mapping.modifier);
	HAR_CHECK_EQ(static_cast<uint32_t>('a'), mapping.event.keycode);
	HAR_CHECK_EQ(0u, mapping.event.modifiers);
	HAR_CHECK(!mapping.event.released);
}


HAR_TEST(KeyMapperShiftedLetterKeepsShiftMask)
{
	KeyMapping mapping = MapKey(MakeInput(0x04, 'a',
		modifier::kShift, "A"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('a'), mapping.event.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeShiftMask),
		mapping.event.modifiers);
}


HAR_TEST(KeyMapperShiftedDigitUsesProducedPunctuation)
{
	KeyMapping mapping = MapKey(MakeInput(0x1e, '1',
		modifier::kShift, "!"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('!'), mapping.event.keycode);
	HAR_CHECK_EQ(0u, mapping.event.modifiers);
}


HAR_TEST(KeyMapperShiftedSlashProducesQuestionMark)
{
	KeyMapping mapping = MapKey(MakeInput(0x38, '/',
		modifier::kShift, "?"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('?'), mapping.event.keycode);
	HAR_CHECK_EQ(0u, mapping.event.modifiers);
}


HAR_TEST(KeyMapperAllShiftedPunctuationUsesProducedChar)
{
	struct Case {
		uint32_t	raw;
		const char*	bytes;
		uint32_t	expected;
	};
	const Case cases[] = {
		{ 39, "\"", 34 }, { 44, "<", 60 }, { 46, ">", 62 },
		{ 47, "?", 63 }, { 59, ":", 58 }, { 61, "+", 43 },
		{ 45, "_", 95 }, { 96, "~", 126 }, { 91, "{", 123 },
		{ 93, "}", 125 }, { 92, "|", 124 },
		{ 49, "!", 33 }, { 50, "@", 64 }, { 51, "#", 35 },
		{ 52, "$", 36 }, { 53, "%", 37 }, { 54, "^", 94 },
		{ 55, "&", 38 }, { 56, "*", 42 }, { 57, "(", 40 },
		{ 48, ")", 41 }
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		KeyMapping mapping = MapKey(MakeInput(0, cases[i].raw,
			modifier::kShift, cases[i].bytes));
		HAR_CHECK(mapping.mapped);
		HAR_CHECK_EQ(cases[i].expected, mapping.event.keycode);
		HAR_CHECK_EQ(0u, mapping.event.modifiers);
	}
}


HAR_TEST(KeyMapperControlLetter)
{
	KeyMapping mapping = MapKey(MakeInput(0x06, 'c',
		modifier::kControl, "\x03"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('c'), mapping.event.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeControlMask),
		mapping.event.modifiers);
}


HAR_TEST(KeyMapperControlShiftLetter)
{
	KeyMapping mapping = MapKey(MakeInput(0x04, 'a',
		modifier::kShift | modifier::kControl, "\x01"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('a'), mapping.event.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeShiftMask | kRimeControlMask),
		mapping.event.modifiers);
}


HAR_TEST(KeyMapperCommandShortcutsPassThrough)
{
	KeyMapping mapping = MapKey(MakeInput(0x06, 'c',
		modifier::kCommand, "c"));
	HAR_CHECK(!mapping.mapped);

	mapping = MapKey(MakeInput(0x04, 'v', modifier::kCommand
		| modifier::kShift, "V"));
	HAR_CHECK(!mapping.mapped);
}


HAR_TEST(KeyMapperSpecialKeys)
{
	struct Case {
		uint32_t	key;
		uint32_t	keysym;
	};
	const Case cases[] = {
		{ 0x28, keysym::kReturn },
		{ 0x29, keysym::kEscape },
		{ 0x2a, keysym::kBackSpace },
		{ 0x2b, keysym::kTab },
		{ 0x3a, keysym::kF1 },
		{ 0x3c, keysym::kF1 + 2 },
		{ 0x45, keysym::kF1 + 11 },
		{ 0x4a, keysym::kHome },
		{ 0x4b, keysym::kPageUp },
		{ 0x4c, keysym::kDelete },
		{ 0x4d, keysym::kEnd },
		{ 0x4e, keysym::kPageDown },
		{ 0x50, keysym::kLeft },
		{ 0x51, keysym::kDown },
		{ 0x52, keysym::kUp },
		{ 0x4f, keysym::kRight },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		HaikuKeyInput input = MakeInput(cases[i].key, 0, 0, "");
		input.hasBytes = false;
		KeyMapping mapping = MapKey(input);
		HAR_CHECK_MSG(mapping.mapped, "special key should map");
		HAR_CHECK_EQ(cases[i].keysym, mapping.event.keycode);
	}
}


HAR_TEST(KeyMapperSpaceAndPunctuation)
{
	KeyMapping mapping = MapKey(MakeInput(0x2c, ' ', 0, " "));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>(' '), mapping.event.keycode);

	mapping = MapKey(MakeInput(0x2f, '[', 0, "["));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('['), mapping.event.keycode);
}


HAR_TEST(KeyMapperModifierKey)
{
	/* Use a fixed keymap: the active system keymap must not decide whether
	   this unit test passes. */
	KeymapInfo keymap;
	keymap.leftShift = 0x4b;
	keymap.rightShift = 0x56;
	keymap.leftControl = 0x5c;
	keymap.rightControl = 0x60;
	keymap.leftOption = 0x66;
	keymap.rightOption = 0x67;
	keymap.leftCommand = 0x5d;
	keymap.rightCommand = 0x5f;
	keymap.capsLock = 0x3b;
	keymap.numLock = 0x22;

	KeyMapping mapping = MapKey(MakeInput(0x4b, 0, modifier::kShift, ""),
		&keymap);
	HAR_CHECK(mapping.mapped);
	HAR_CHECK(mapping.modifier);
	HAR_CHECK_EQ(keysym::kShiftLeft, mapping.event.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeShiftMask),
		mapping.event.modifiers);

	mapping = MapKey(MakeInput(0x56, 0, modifier::kShift, ""), &keymap);
	HAR_CHECK(mapping.mapped);
	HAR_CHECK(mapping.modifier);
	HAR_CHECK_EQ(keysym::kShiftRight, mapping.event.keycode);

	mapping = MapKey(MakeInput(0x3b, 0, modifier::kCapsLock, ""), &keymap);
	HAR_CHECK(mapping.mapped);
	HAR_CHECK(mapping.modifier);
	HAR_CHECK_EQ(keysym::kCapsLock, mapping.event.keycode);
}


HAR_TEST(KeyMapperKeyUpSetsReleaseMask)
{
	HaikuKeyInput input = MakeInput(0x04, 'a', 0, "a");
	input.isKeyDown = false;
	KeyMapping mapping = MapKey(input);
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeReleaseMask),
		mapping.event.modifiers);
	HAR_CHECK(mapping.event.released);
}


HAR_TEST(KeyMapperNonUsLayout)
{
	/* German ü: raw_char only carries the low 7 bits of the first UTF-8
	   byte, the produced text is authoritative. */
	KeyMapping mapping = MapKey(MakeInput(0x33, 0x43, 0,
		"\xc3\xbc"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>(0xfc), mapping.event.keycode);
	HAR_CHECK_EQ(0u, mapping.event.modifiers);

	/* AltGr+q produces @; Ctrl/Alt are already part of the character. */
	mapping = MapKey(MakeInput(0x14, 'q',
		modifier::kControl | modifier::kOption, "@"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('@'), mapping.event.keycode);
	HAR_CHECK_EQ(0u, mapping.event.modifiers);
}


HAR_TEST(KeyMapperKeypadDependsOnNumLock)
{
	/* NumLock on: keypad 1 is the digit. */
	KeyMapping mapping = MapKey(MakeInput(0x59, '1',
		modifier::kNumLock, "1"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>('1'), mapping.event.keycode);

	/* NumLock off: keypad 1 is End. */
	mapping = MapKey(MakeInput(0x59, 0x04, 0, "\x04"));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(keysym::kEnd, mapping.event.keycode);
}


HAR_TEST(KeyMapperCtrlSpace)
{
	/* The keymap reports an empty string for NUL; raw_char still is space. */
	KeyMapping mapping = MapKey(MakeInput(0x2c, ' ',
		modifier::kControl, ""));
	HAR_CHECK(mapping.mapped);
	HAR_CHECK_EQ(static_cast<uint32_t>(' '), mapping.event.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeControlMask),
		mapping.event.modifiers);
}


HAR_TEST(KeyMapperUnmappedEvent)
{
	HaikuKeyInput input = MakeInput(0x7f, 0, 0, "");
	input.hasBytes = false;
	KeyMapping mapping = MapKey(input);
	HAR_CHECK(!mapping.mapped);
}
