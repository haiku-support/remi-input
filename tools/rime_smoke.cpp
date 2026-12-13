/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Minimal real-engine smoke test: initializes librime with the supplied
 * data directories, types "ni" and space, and prints the commit.
 *
 * Usage: rime_smoke <shared-data-dir> <user-data-dir> [schema-id]
 */
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../src/engine/RimeAdapter.h"


using namespace haikurime;


namespace {


void
PrintResult(const char* label, const EngineResult& result)
{
	fprintf(stderr, "%s: consumed=%d commit=%s preedit=%s\n", label,
		result.consumed ? 1 : 0,
		result.hasCommit ? result.commit.c_str() : "(none)",
		result.snapshot.composition.preedit.c_str());
}


} // namespace


int
main(int argc, char** argv)
{
	if (argc < 3) {
		fprintf(stderr, "usage: %s <shared-data-dir> <user-data-dir> "
			"[schema-id]\n", argv[0]);
		return 2;
	}

	RimePaths paths;
	paths.sharedDataDir = argv[1];
	paths.userDataDir = argv[2];
	paths.logDir = paths.userDataDir + "/logs";
	paths.prebuiltDataDir = paths.sharedDataDir + "/build";
	paths.stagingDir = paths.userDataDir + "/build";
	paths.distributionName = "HaikuRime";
	paths.distributionCodeName = "haikurime-smoke";
	paths.distributionVersion = "0.0.1";
	paths.appName = "rime.haikurime-smoke";

	RimeAdapter engine(paths);
	fprintf(stderr, "initializing librime...\n");
	std::string version;
	Error error = engine.Initialize(&version);
	if (error != Error::kOk) {
		fprintf(stderr, "initialize failed: %s (%s)\n", ErrorName(error),
			engine.LastError());
		return 1;
	}
	fprintf(stderr, "librime ready: %s\n", version.c_str());

	fprintf(stderr, "deploying...\n");
	error = engine.Deploy(true);
	if (error != Error::kOk) {
		fprintf(stderr, "deploy failed: %s (%s)\n", ErrorName(error),
			engine.LastError());
		return 1;
	}
	fprintf(stderr, "deployed\n");

	uint64_t token = 0;
	error = engine.CreateSession(&token);
	if (error != Error::kOk) {
		fprintf(stderr, "create session failed: %s\n", ErrorName(error));
		return 1;
	}

	const char* schema = argc >= 4 ? argv[3] : "luna_pinyin";
	error = engine.SelectSchema(schema);
	if (error != Error::kOk) {
		fprintf(stderr, "select schema %s failed: %s\n", schema,
			ErrorName(error));
		return 1;
	}
	fprintf(stderr, "selected schema: %s\n", schema);

	uint32_t sequence = 0;
	std::string keyString = "ni ";
	if (const char* overrideKeys = getenv("RIME_KEYS"))
		keyString = overrideKeys;
	EngineResult result;
	for (size_t i = 0; i < keyString.size(); i++) {
		result = EngineResult();
		error = engine.ProcessKey(token, ++sequence,
			KeyEvent{ static_cast<uint32_t>(
				static_cast<unsigned char>(keyString[i])), 0, false,
				sequence }, &result);
		char label[32];
		snprintf(label, sizeof(label), "key %u",
			static_cast<unsigned char>(keyString[i]));
		PrintResult(label, result);
		if (error != Error::kOk) {
			fprintf(stderr, "process key failed: %s\n", ErrorName(error));
			return 1;
		}
	}

	for (size_t i = 0; i < result.snapshot.menu.candidates.size()
			&& i < 10; i++) {
		fprintf(stderr, "candidate %zu: %s\n", i,
			result.snapshot.menu.candidates[i].text.c_str());
	}
	if ((!result.hasCommit || result.commit.empty())
		&& result.snapshot.menu.candidates.empty()) {
		fprintf(stderr, "FAIL: no commit or candidates produced\n");
		return 1;
	}

	printf("PASS: commit=%s schema=%s\n", result.commit.c_str(),
		result.snapshot.status.schemaId.c_str());
	engine.DestroySession(token);
	engine.Shutdown();
	return 0;
}
