/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Numeric X11 keysym values needed by the Haiku key mapper. The values are
 * taken from the public X.Org keysymdef.h (MIT/X11 licensed). No X11 runtime
 * or X11 headers are required; librime itself uses the same numeric values
 * (see librime/src/rime/key_table.h).
 */
#ifndef HAIKURIME_COMMON_KEYSYMS_H
#define HAIKURIME_COMMON_KEYSYMS_H


#include <cstdint>


namespace haikurime {
namespace keysym {


constexpr uint32_t kBackSpace		= 0xff08;
constexpr uint32_t kTab				= 0xff09;
constexpr uint32_t kLinefeed		= 0xff0a;
constexpr uint32_t kClear			= 0xff0b;
constexpr uint32_t kReturn			= 0xff0d;
constexpr uint32_t kPause			= 0xff13;
constexpr uint32_t kScrollLock		= 0xff14;
constexpr uint32_t kSysReq			= 0xff15;
constexpr uint32_t kEscape			= 0xff1b;
constexpr uint32_t kDelete			= 0xffff;

constexpr uint32_t kHome			= 0xff50;
constexpr uint32_t kLeft			= 0xff51;
constexpr uint32_t kUp				= 0xff52;
constexpr uint32_t kRight			= 0xff53;
constexpr uint32_t kDown			= 0xff54;
constexpr uint32_t kPageUp			= 0xff55;
constexpr uint32_t kPageDown		= 0xff56;
constexpr uint32_t kEnd				= 0xff57;
constexpr uint32_t kBegin			= 0xff58;
constexpr uint32_t kSelect			= 0xff60;
constexpr uint32_t kPrint			= 0xff61;
constexpr uint32_t kExecute			= 0xff62;
constexpr uint32_t kInsert			= 0xff63;
constexpr uint32_t kUndo			= 0xff65;
constexpr uint32_t kRedo			= 0xff66;
constexpr uint32_t kMenu			= 0xff67;
constexpr uint32_t kFind			= 0xff68;
constexpr uint32_t kCancel			= 0xff69;
constexpr uint32_t kHelp			= 0xff6a;
constexpr uint32_t kBreak			= 0xff6b;
constexpr uint32_t kModeSwitch		= 0xff7e;
constexpr uint32_t kNumLock			= 0xff7f;

constexpr uint32_t kKeypadSpace		= 0xff80;
constexpr uint32_t kKeypadTab		= 0xff89;
constexpr uint32_t kKeypadEnter		= 0xff8d;
constexpr uint32_t kKeypadHome		= 0xff95;
constexpr uint32_t kKeypadLeft		= 0xff96;
constexpr uint32_t kKeypadUp		= 0xff97;
constexpr uint32_t kKeypadRight		= 0xff98;
constexpr uint32_t kKeypadDown		= 0xff99;
constexpr uint32_t kKeypadPageUp	= 0xff9a;
constexpr uint32_t kKeypadPageDown	= 0xff9b;
constexpr uint32_t kKeypadEnd		= 0xff9c;
constexpr uint32_t kKeypadBegin		= 0xff9d;
constexpr uint32_t kKeypadInsert	= 0xff9e;
constexpr uint32_t kKeypadDelete	= 0xff9f;
constexpr uint32_t kKeypadMultiply	= 0xffaa;
constexpr uint32_t kKeypadAdd		= 0xffab;
constexpr uint32_t kKeypadSeparator	= 0xffac;
constexpr uint32_t kKeypadSubtract	= 0xffad;
constexpr uint32_t kKeypadDecimal	= 0xffae;
constexpr uint32_t kKeypadDivide	= 0xffaf;
constexpr uint32_t kKeypad0			= 0xffb0;
constexpr uint32_t kKeypad9			= 0xffb9;
constexpr uint32_t kKeypadEqual		= 0xffbd;

constexpr uint32_t kF1				= 0xffbe;
constexpr uint32_t kF24				= 0xffd5;

constexpr uint32_t kShiftLeft		= 0xffe1;
constexpr uint32_t kShiftRight		= 0xffe2;
constexpr uint32_t kControlLeft		= 0xffe3;
constexpr uint32_t kControlRight	= 0xffe4;
constexpr uint32_t kCapsLock		= 0xffe5;
constexpr uint32_t kShiftLock		= 0xffe6;
constexpr uint32_t kMetaLeft		= 0xffe7;
constexpr uint32_t kMetaRight		= 0xffe8;
constexpr uint32_t kAltLeft			= 0xffe9;
constexpr uint32_t kAltRight		= 0xffea;
constexpr uint32_t kSuperLeft		= 0xffeb;
constexpr uint32_t kSuperRight		= 0xffec;
constexpr uint32_t kHyperLeft		= 0xffed;
constexpr uint32_t kHyperRight		= 0xffee;
constexpr uint32_t kIsoLevel3Shift	= 0xfe03;

/*! X11 encodes code points outside Latin-1 as 0x01000000 | code point. */
constexpr uint32_t kUnicodeBase		= 0x01000000;


} // namespace keysym
} // namespace haikurime


#endif // HAIKURIME_COMMON_KEYSYMS_H
