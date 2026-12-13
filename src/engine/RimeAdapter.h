/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_ENGINE_RIME_ADAPTER_H
#define HAIKURIME_ENGINE_RIME_ADAPTER_H


#include <cstdint>
#include <string>

#include "../common/Types.h"
#include "Engine.h"


namespace haikurime {


/*! Paths and identity passed to RimeTraits. All strings are owned by the
	caller and must outlive the adapter.
*/
struct RimePaths {
	std::string	sharedDataDir;
	std::string	userDataDir;
	std::string	logDir;
	std::string	prebuiltDataDir;
	std::string	stagingDir;
	std::string	distributionName;
	std::string	distributionCodeName;
	std::string	distributionVersion;
	std::string	appName;
};


#ifdef HAIKURIME_HAVE_RIME


/*! Adapter over the public librime C API. Built only when the fixed
	librime release is available (see docs/dependencies.lock); it never
	touches rime::Engine or other private C++ classes.
*/
class RimeAdapter : public Engine {
public:
	explicit RimeAdapter(const RimePaths& paths);
	~RimeAdapter() override;

	Error Initialize(std::string* version) override;
	Error Shutdown() override;

	bool IsReady() const override { return fReady; }
	uint64_t Generation() const override { return fGeneration; }

	Error CreateSession(uint64_t* sessionToken) override;
	Error DestroySession(uint64_t sessionToken) override;

	Error ProcessKey(uint64_t sessionToken, uint32_t sequence,
		const KeyEvent& key, EngineResult* result) override;

	Error SelectSchema(const std::string& schemaId) override;
	Error GetSchemaList(std::vector<SchemaInfo>* schemas) override;
	Error ClearComposition(uint64_t sessionToken) override;
	Error SetOption(const std::string& name, bool value) override;
	Error SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
		int32_t index, EngineResult* result) override;

	/*! Deployment/synchronisation must be invoked only while no session is
		active (the coordinator enforces this). */
	Error Deploy(bool fullCheck);
	Error SyncUserData();

	const char* LastError() const { return fLastError.c_str(); }

private:
	struct Api;

	Api*		fApi;
	RimePaths	fPaths;
	bool		fInitialized;
	bool		fReady;
	uint64_t	fGeneration;
	uint64_t	fSessionId;
	uint64_t	fSessionToken;
	uint64_t	fNextSessionToken;
	std::string	fLastError;

	Error _CaptureResult(EngineResult* result);
};


#endif // HAIKURIME_HAVE_RIME


} // namespace haikurime


#endif // HAIKURIME_ENGINE_RIME_ADAPTER_H
