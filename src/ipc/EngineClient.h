/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_IPC_ENGINE_CLIENT_H
#define HAIKURIME_IPC_ENGINE_CLIENT_H


#include <cstdint>
#include <string>

#include "../common/Wire.h"
#include "Transport.h"


namespace haikurime {


/*! Typed, generation-aware client for the engine service.

	The client never retries a key after an ambiguous timeout: callers get
	Error::kTimeout and must cancel the local composition, drop late replies
	and let the original event through.
*/
class EngineClient {
public:
	explicit EngineClient(Transport& transport);

	/*! Performs the hello handshake and records the engine generation.
		|ready| is false when the engine is alive but cannot serve input
		(e.g. deployment still running or librime unavailable). */
	Error Hello(bool* ready, uint64_t* generation,
		std::string* engineVersion, int64_t timeoutMicros);

	Error Ping(uint64_t* generation, int64_t timeoutMicros);

	Error SetAnchor(const wire::Anchor& anchor, int64_t timeoutMicros);
	Error CancelComposition(uint64_t sessionToken, int64_t timeoutMicros);

	Error SelectCandidate(uint64_t methodGeneration, uint64_t sessionToken,
		int32_t pageNumber, int32_t index, EngineResult* result,
		int64_t timeoutMicros);

	Error ProcessKey(uint64_t methodGeneration, uint64_t sessionToken,
		uint32_t sequence, const KeyEvent& key, EngineResult* result,
		int64_t timeoutMicros);

	/*! Activates the method generation. On success |sessionToken| receives
		the engine-allocated session. */
	Error Activate(uint64_t methodGeneration, uint64_t* sessionToken,
		int64_t timeoutMicros);
	Error Deactivate(uint64_t methodGeneration, uint64_t sessionToken,
		int64_t timeoutMicros);

	/*! Adopts a generation established by another EngineClient instance
		(the connection thread owns the handshake; the key path only sends
		requests). */
	void Adopt(uint64_t generation, bool ready,
		const std::string& engineVersion = std::string());

	/*! Forgets the engine generation, e.g. after a failed handshake. */
	void Reset();

	uint64_t Generation() const { return fGeneration; }
	bool Ready() const { return fReady; }
	const std::string& EngineVersion() const { return fEngineVersion; }

private:
	Error _Call(wire::Message& request, wire::Message* reply,
		uint64_t* expectedRequestId, int64_t timeoutMicros);
	uint64_t _NextRequestId();

	Transport&	fTransport;
	uint64_t	fGeneration;
	uint64_t	fNextRequestId;
	bool		fReady;
	std::string	fEngineVersion;
};


} // namespace haikurime


#endif // HAIKURIME_IPC_ENGINE_CLIENT_H
