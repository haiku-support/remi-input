/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Live IPC smoke test (not part of the default suite): starts the engine
 * service with the deterministic fake engine as a child process, talks to
 * it through the real BMessenger transport and shuts it down.
 *
 * Usage: live_ipc <path-to-rime_engine>
 */
#include <Messenger.h>
#include <OS.h>

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/common/Keysyms.h"
#include "../src/common/Wire.h"
#include "../src/ipc/EngineClient.h"
#include "../src/platform/haiku/LocalTransport.h"


using namespace haikurime;


namespace {

const char* kEngineSignature = "application/x-vnd.HaikuRime-engine";


void
Step(const char* text)
{
	fprintf(stderr, "live_ipc: %s\n", text);
}


bool
WaitForEngine(int seconds)
{
	for (int i = 0; i < seconds * 10; i++) {
		if (BMessenger(kEngineSignature).IsValid())
			return true;
		snooze(100000);
	}
	return false;
}


bool
WaitForExit(pid_t child, int seconds, int* status)
{
	for (int i = 0; i < seconds * 10; i++) {
		pid_t result = waitpid(child, status, WNOHANG);
		if (result == child)
			return true;
		if (result < 0)
			return true;
		snooze(100000);
	}
	return false;
}


int
Fail(const char* what)
{
	fprintf(stderr, "live_ipc FAIL: %s\n", what);
	return 1;
}


} // namespace


int
main(int argc, char** argv)
{
	if (argc < 2)
		return Fail("engine path argument missing");
	const bool realEngine = argc >= 3 && strcmp(argv[2], "--real") == 0;

	Step(realEngine ? "starting real engine process"
		: "starting engine process");
	pid_t child = fork();
	if (child < 0)
		return Fail("fork failed");
	if (child == 0) {
		if (realEngine)
			execl(argv[1], argv[1], (char*)NULL);
		else
			execl(argv[1], argv[1], "--fake-engine", (char*)NULL);
		_exit(127);
	}

	if (!WaitForEngine(realEngine ? 20 : 5)) {
		kill(child, SIGKILL);
		waitpid(child, NULL, 0);
		return Fail("engine did not register its signature");
	}
	Step("engine registered; hello");
 
	haiku::LocalTransport transport;
	EngineClient client(transport);

	bool ready = false;
	uint64_t generation = 0;
	std::string version;
	Error error = client.Hello(&ready, &generation, &version,
		realEngine ? 15000000 : 2000000);
	if (error != Error::kOk || !ready || generation == 0) {
		kill(child, SIGKILL);
		return Fail("hello handshake failed");
	}
	Step("activate");

	uint64_t session = 0;
	error = client.Activate(77, &session, 2000000);
	if (error != Error::kOk || session == 0) {
		kill(child, SIGKILL);
		return Fail("activate failed");
	}

	EngineResult result;
	error = client.ProcessKey(77, session, 1,
		KeyEvent{ 'n', 0, false, 1 }, &result, 2000000);
	if (error != Error::kOk || !result.consumed
		|| result.snapshot.composition.preedit != "n") {
		kill(child, SIGKILL);
		return Fail("first key failed");
	}

	error = client.ProcessKey(77, session, 2,
		KeyEvent{ 'i', 0, false, 2 }, &result, 2000000);
	if (error != Error::kOk
		|| result.snapshot.composition.preedit != "ni") {
		kill(child, SIGKILL);
		return Fail("second key failed");
	}
	Step("commit");

	error = client.ProcessKey(77, session, 3,
		KeyEvent{ ' ', 0, false, 3 }, &result, 2000000);
	if (error != Error::kOk || !result.hasCommit || result.commit.empty()
		|| (!realEngine && result.commit != "ni")) {
		kill(child, SIGKILL);
		return Fail("commit failed");
	}

	error = client.Deactivate(77, session, 2000000);
	if (error != Error::kOk) {
		kill(child, SIGKILL);
		return Fail("deactivate failed");
	}
	Step("shutdown");

	wire::Message shutdown;
	shutdown.type = wire::MessageType::kShutdown;
	shutdown.requestId = 1000;
	shutdown.generation = generation;
	wire::Message reply;
	error = transport.Call(shutdown, &reply, 2000000);
	if (error != Error::kOk) {
		fprintf(stderr, "shutdown error: %s\n", ErrorName(error));
		kill(child, SIGKILL);
		return Fail("shutdown request failed");
	}

	int status = 0;
	if (WaitForExit(child, 5, &status)) {
		Step("engine exited");
	} else {
		Step("engine did not exit; killing");
		kill(child, SIGKILL);
		waitpid(child, NULL, 0);
	}

	printf("live_ipc PASS: generation=%llu session=%llu version=%s\n",
		static_cast<unsigned long long>(generation),
		static_cast<unsigned long long>(session), version.c_str());
	return 0;
}
