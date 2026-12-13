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
	virtual Error SetOption(const std::string& name, bool value) = 0;

	/*! Selects a candidate by index on the current page. The page number
		comes from the snapshot that produced the click and is validated by
		the adapter; stale clicks must not select a different row. */
	virtual Error SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
		int32_t index, EngineResult* result) = 0;

	virtual Error GetSchemaList(std::vector<SchemaInfo>* schemas) = 0;
	virtual Error SelectSchema(const std::string& schemaId) = 0;

	/*! Maintenance is serialized with all other engine calls. The adapter
		must close its session before rebuilding or syncing user data. */
	virtual Error Deploy(bool fullCheck) { (void)fullCheck; return Error::kUnavailable; }
	virtual Error SyncUserData() { return Error::kUnavailable; }
};


} // namespace haikurime


#endif // HAIKURIME_ENGINE_ENGINE_H
