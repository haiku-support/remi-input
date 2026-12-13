/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_ENGINE_ENGINE_CORE_H
#define HAIKURIME_ENGINE_ENGINE_CORE_H


#include <cstdint>
#include <string>

#include "../common/Wire.h"
#include "Engine.h"


namespace haikurime {


/*! Protocol dispatcher for the engine service. Holds the single active
	session and serializes all engine access.
*/
class EngineCore {
public:
	explicit EngineCore(Engine& engine);

	Error Initialize(std::string* version);
	bool IsReady() const { return fInitialized && fEngine.IsReady(); }
	uint64_t Generation() const { return fEngine.Generation(); }
	uint64_t SessionToken() const { return fSessionToken; }

	bool TakeAnchor(wire::Anchor* anchor);
	Error SetOption(const std::string& name, bool value);
	Error GetSchemaList(std::vector<SchemaInfo>* schemas);
	Error SelectSchema(const std::string& schemaId);
	Error Deploy(bool fullCheck);
	Error SyncUserData();

	/*! Handles one decoded request and fills a reply. |shouldQuit| is set
		for a clean shutdown request. Never throws. */
	Error Handle(const wire::Message& request, wire::Message* reply,
		bool* shouldQuit);

private:
	Error _HandleKey(const wire::Message& request,
		wire::Message* reply);
	Error _HandleSelect(const wire::Message& request,
		wire::Message* reply);
	Error _FailKey(wire::Message* reply, Error error);
	Error _FailSelect(wire::Message* reply, Error error);
	Error _FailPong(wire::Message* reply, Error error);

	Engine&		fEngine;
	bool		fInitialized;
	std::string	fVersion;
	uint64_t	fSessionToken;
	wire::Anchor fPendingAnchor;
	bool		fHasPendingAnchor;
};


} // namespace haikurime


#endif // HAIKURIME_ENGINE_ENGINE_CORE_H
