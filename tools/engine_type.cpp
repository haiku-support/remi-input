/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Development-only: activate an already running engine, type an ASCII
 * string, print the resulting candidates/commit, then deactivate.
 */
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/ipc/EngineClient.h"
#include "../src/platform/haiku/LocalTransport.h"


using namespace haikurime;


int
main(int argc, char** argv)
{
	const std::string keys = argc >= 2 ? argv[1] : "nihao ";
	haiku::LocalTransport transport;
	EngineClient client(transport);
	bool ready = false;
	uint64_t generation = 0;
	std::string version;
	Error error = client.Hello(&ready, &generation, &version, 2000000);
	if (error != Error::kOk || !ready) {
		fprintf(stderr, "hello failed: %s ready=%d\n", ErrorName(error),
			ready ? 1 : 0);
		return 1;
	}

	uint64_t session = 0;
	error = client.Activate(1, &session, 2000000);
	if (error != Error::kOk) {
		fprintf(stderr, "activate failed: %s\n", ErrorName(error));
		return 1;
	}
	fprintf(stderr, "session=%llu\n",
		static_cast<unsigned long long>(session));

	EngineResult result;
	uint32_t sequence = 0;
	for (size_t i = 0; i < keys.size(); i++) {
		result = EngineResult();
		KeyEvent key;
		key.keycode = static_cast<uint32_t>(
			static_cast<unsigned char>(keys[i]));
		key.modifiers = 0;
		key.released = false;
		key.sequence = sequence + 1;
		error = client.ProcessKey(1, session, ++sequence, key, &result,
			2000000);
		fprintf(stderr, "key %u: error=%s consumed=%d preedit=%s\n",
			static_cast<unsigned char>(keys[i]), ErrorName(error),
			result.consumed ? 1 : 0,
			result.snapshot.composition.preedit.c_str());
		if (error != Error::kOk)
			break;
	}
	for (size_t i = 0; i < result.snapshot.menu.candidates.size()
			&& i < 10; i++) {
		printf("candidate %zu: %s\n", i,
			result.snapshot.menu.candidates[i].text.c_str());
	}
	if (result.hasCommit)
		printf("commit: %s\n", result.commit.c_str());
	client.Deactivate(1, session, 2000000);
	return error == Error::kOk ? 0 : 1;
}
