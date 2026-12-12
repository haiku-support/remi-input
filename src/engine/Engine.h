/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_ENGINE_ENGINE_H
#define HAIKURIME_ENGINE_ENGINE_H


#include <cstdint>
#include <string>

#include "../common/Types.h"
#include "../common/Wire.h"


namespace haikurime {


/*! The serialized Rime session owner behind the IPC boundary.

	All methods are called from the engine service looper thread only. The
	interface intentionally contains no Haiku types so that a real adapter,
	the unavailable placeholder and the deterministic test double can share
	the same coordinator code.
*/
class Engine {
public:
	virtual ~Engine() {}

	/*! Loads configuration and initialises the underlying engine. Must not
		be called from a UI looper. */
	virtual Error Initialize(std::string* version) = 0;
	virtual Error Shutdown() = 0;

	virtual bool IsReady() const = 0;
	virtual uint64_t Generation() const = 0;

	virtual Error CreateSession(uint64_t* sessionToken) = 0;
	virtual Error DestroySession(uint64_t sessionToken) = 0;

	virtual Error ProcessKey(uint64_t sessionToken, uint32_t sequence,
		const KeyEvent& key, EngineResult* result) = 0;

	virtual Error ClearComposition(uint64_t sessionToken) = 0;
};


} // namespace haikurime


#endif // HAIKURIME_ENGINE_ENGINE_H
