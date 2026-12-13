/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_COMMON_TYPES_H
#define HAIKURIME_COMMON_TYPES_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>


namespace haikurime {


/*! Wire and engine level error codes. These are stable values that may
	cross the process boundary; never renumber them.
*/
enum class Error : int32_t {
	kOk = 0,
	kInvalidArgument = 1,
	kProtocolError = 2,
	kVersionMismatch = 3,
	kTimeout = 4,
	kUnavailable = 5,
	kStale = 6,
	kTooLarge = 7,
	kIoError = 8,
	kEngineError = 9,
	kCancelled = 10,
};

const char* ErrorName(Error error);


/*! Hard limits for everything that crosses the IPC boundary. */
namespace limits {
	constexpr size_t kMaxPreeditBytes = 4096;
	constexpr size_t kMaxCommitBytes = 4096;
	constexpr size_t kMaxCandidates = 512;
	constexpr size_t kMaxCandidateBytes = 1024;
	constexpr size_t kMaxCandidateCommentBytes = 1024;
	constexpr size_t kMaxSelectKeysBytes = 256;
	constexpr size_t kMaxSchemaIdBytes = 128;
	constexpr size_t kMaxSchemaNameBytes = 256;
	constexpr size_t kMaxWirePayloadBytes = 256 * 1024;
	constexpr size_t kMaxWireMessageBytes =
		kMaxWirePayloadBytes + 64;
	constexpr uint32_t kMaxSequence = 0xffffffffu;
	constexpr int64_t kKeyTimeoutMicros = 50 * 1000;
}


/*! Modifier mask compatible with librime (key_table.h, RimeModifier).
	Values are part of the Rime key protocol; do not renumber.
*/
enum RimeModifier : uint32_t {
	kRimeShiftMask		= 1u << 0,
	kRimeLockMask		= 1u << 1,
	kRimeControlMask	= 1u << 2,
	kRimeAltMask		= 1u << 3,
	kRimeSuperMask		= 1u << 26,
	kRimeReleaseMask	= 1u << 30,
};


struct KeyEvent {
	uint32_t	keycode = 0;		/* X11 keysym value, see librime */
	uint32_t	modifiers = 0;		/* RimeModifier bits */
	bool		released = false;
	uint32_t	sequence = 0;
};


struct Candidate {
	std::string	text;
	std::string	comment;
	std::string	label;
};


struct Menu {
	int32_t					pageSize = 0;
	int32_t					pageNumber = 0;
	bool					isLastPage = true;
	int32_t					highlighted = 0;
	std::vector<Candidate>	candidates;
	std::string				selectKeys;
};


struct Composition {
	/*! Preedit text in UTF-8. Empty means "no composition". */
	std::string	preedit;

	/*! All offsets are byte offsets into |preedit| and are guaranteed to
		lie on UTF-8 code point boundaries once validated. */
	int32_t		cursorByte = 0;
	int32_t		selectionStartByte = 0;
	int32_t		selectionEndByte = 0;
};


struct SchemaStatus {
	std::string	schemaId;
	std::string	schemaName;
	bool		isDisabled = false;
	bool		isComposing = false;
	bool		isAsciiMode = true;
	bool		isFullShape = false;
	bool		isSimplified = false;
	bool		isTraditional = false;
	bool		isAsciiPunctuation = true;
};


struct SchemaInfo {
	std::string	id;
	std::string	name;
};


struct Snapshot {
	Composition	composition;
	Menu		menu;
	SchemaStatus status;
};


/*! Result of a single engine key invocation. The engine is the only
	authority on whether the key was consumed and what got committed.
*/
struct EngineResult {
	bool		consumed = false;
	bool		hasCommit = false;
	std::string	commit;
	Snapshot	snapshot;
};


inline bool
IsEmpty(const Composition& composition)
{
	return composition.preedit.empty();
}


} // namespace haikurime


#endif // HAIKURIME_COMMON_TYPES_H
