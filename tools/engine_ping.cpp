/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Pings an already running HaikuRimeEngine and prints its state.
 */
#include <cstdio>
#include <string>

#include "../src/ipc/EngineClient.h"
#include "../src/platform/haiku/LocalTransport.h"


using namespace haikurime;


int
main()
{
	haiku::LocalTransport transport;
	EngineClient client(transport);
	bool ready = false;
	uint64_t generation = 0;
	std::string version;
	Error error = client.Hello(&ready, &generation, &version, 2000000);
	if (error != Error::kOk) {
		fprintf(stderr, "engine ping failed: %s\n", ErrorName(error));
		return 1;
	}
	printf("engine ready=%d generation=%llu version=%s\n", ready ? 1 : 0,
		static_cast<unsigned long long>(generation), version.c_str());
	return ready ? 0 : 2;
}
