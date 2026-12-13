/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_ENGINE_FAKE_ENGINE_H
#define HAIKURIME_ENGINE_FAKE_ENGINE_H


#include <string>

#include "Engine.h"


namespace haikurime {


/*! Deterministic engine used only by unit/integration tests. It is not a
	Rime implementation and is never selected in production builds.
*/
class FakeEngine : public Engine {
public:
	explicit FakeEngine(uint64_t generation = 1);

	Error Initialize(std::string* version) override;
	Error Shutdown() override;
	bool IsReady() const override { return fReady; }
	uint64_t Generation() const override { return fGeneration; }

	Error CreateSession(uint64_t* sessionToken) override;
	Error DestroySession(uint64_t sessionToken) override;

	Error ProcessKey(uint64_t sessionToken, uint32_t sequence,
		const KeyEvent& key, EngineResult* result) override;
	Error ClearComposition(uint64_t sessionToken) override;
	Error SetOption(const std::string& name, bool value) override;
	Error SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
		int32_t index, EngineResult* result) override;
	Error GetSchemaList(std::vector<SchemaInfo>* schemas) override;
	Error SelectSchema(const std::string& schemaId) override;

	void SetReady(bool ready) { fReady = ready; }
	void SetGeneration(uint64_t generation) { fGeneration = generation; }

private:
	Snapshot _MakeSnapshot() const;

	bool		fReady;
	uint64_t	fGeneration;
	uint64_t	fSessionToken;
	uint64_t	fNextSessionToken;
	std::string	fPreedit;
	bool		fAsciiMode;
};


} // namespace haikurime


#endif // HAIKURIME_ENGINE_FAKE_ENGINE_H
