/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "TestHarness.h"

#include <vector>

#include "../src/common/Keysyms.h"
#include "../src/common/Wire.h"
#include "../src/engine/EngineCore.h"
#include "../src/engine/FakeEngine.h"
#include "../src/ipc/EngineClient.h"


using namespace haikurime;


namespace {


class ScriptedTransport : public Transport {
public:
	ScriptedTransport()
		:
		error(Error::kOk),
		replyReady(false)
	{
	}

	Error Call(const wire::Message& request, wire::Message* reply,
		int64_t timeoutMicros) override
	{
		(void)timeoutMicros;
		requests.push_back(request);
		if (error != Error::kOk)
			return error;
		if (!replyReady || reply == NULL)
			return Error::kProtocolError;
		*reply = nextReply;
		replyReady = false;
		return Error::kOk;
	}

	void SetReply(const wire::Message& message)
	{
		nextReply = message;
		replyReady = true;
	}

	void SetError(Error value) { error = value; }

	std::vector<wire::Message>	requests;
	wire::Message				nextReply;
	Error					error;
	bool						replyReady;
};


class LoopbackTransport : public Transport {
public:
	LoopbackTransport(EngineCore& core)
		:
		fCore(core),
		fShouldQuit(false)
	{
	}

	Error Call(const wire::Message& request, wire::Message* reply,
		int64_t timeoutMicros) override
	{
		(void)timeoutMicros;
		fCore.Handle(request, reply, &fShouldQuit);
		return Error::kOk;
	}

	EngineCore&	fCore;
	bool		fShouldQuit;
};


wire::Message
MakeHelloReply(uint64_t requestId, uint64_t generation, bool ready,
	Error error)
{
	wire::HelloReply hello;
	hello.ready = ready;
	hello.error = error;
	hello.engineVersion = "test";
	hello.generation = generation;

	wire::Message message;
	message.type = wire::MessageType::kHelloReply;
	message.flags = wire::kFlagReply;
	message.requestId = requestId;
	message.generation = generation;
	HAR_CHECK(wire::EncodeHelloReply(hello, message.payload)
		== Error::kOk);
	return message;
}


wire::Message
MakeKeyReply(uint64_t requestId, uint64_t generation,
	uint64_t methodGeneration, uint64_t sessionToken,
	const wire::KeyReply& keyReply)
{
	wire::Message message;
	message.type = wire::MessageType::kKeyReply;
	message.flags = wire::kFlagReply;
	message.requestId = requestId;
	message.generation = generation;
	message.methodGeneration = methodGeneration;
	message.sessionToken = sessionToken;
	HAR_CHECK(wire::EncodeKeyReply(keyReply, message.payload)
		== Error::kOk);
	return message;
}


} // namespace


HAR_TEST(EngineClientHello)
{
	ScriptedTransport transport;
	EngineClient client(transport);

	transport.SetReply(MakeHelloReply(1, 5, true, Error::kOk));
	bool ready = false;
	uint64_t generation = 0;
	std::string version;
	HAR_CHECK(client.Hello(&ready, &generation, &version, 1000)
		== Error::kOk);
	HAR_CHECK(ready);
	HAR_CHECK_EQ(5u, generation);
	HAR_CHECK_EQ(std::string("test"), version);
	HAR_CHECK(client.Ready());

	transport.SetReply(MakeHelloReply(2, 6, false,
		Error::kUnavailable));
	HAR_CHECK(client.Hello(&ready, &generation, &version, 1000)
		== Error::kUnavailable);
	HAR_CHECK(!ready);
	HAR_CHECK(!client.Ready());
}


HAR_TEST(EngineClientTimeoutAndUnavailable)
{
	ScriptedTransport transport;
	EngineClient client(transport);

	transport.SetError(Error::kTimeout);
	bool ready = false;
	HAR_CHECK(client.Hello(&ready, NULL, NULL, 1000)
		== Error::kTimeout);
	HAR_CHECK_EQ(0u, client.Generation());

	EngineResult result;
	HAR_CHECK(client.ProcessKey(1, 2, 3,
		KeyEvent{ 'a', 0, false, 3 }, &result, 1000)
		== Error::kUnavailable);

	client.Adopt(3, true);
	HAR_CHECK(client.ProcessKey(1, 2, 3,
		KeyEvent{ 'a', 0, false, 3 }, &result, 1000)
		== Error::kTimeout);
}


HAR_TEST(EngineClientRejectsStaleReply)
{
	ScriptedTransport transport;
	EngineClient client(transport);
	client.Adopt(5, true);

	wire::KeyReply keyReply;
	keyReply.consumed = true;
	wire::Message reply = MakeKeyReply(999, 5, 1, 2, keyReply);
	transport.SetReply(reply);

	EngineResult result;
	HAR_CHECK(client.ProcessKey(1, 2, 3,
		KeyEvent{ 'a', 0, false, 3 }, &result, 1000)
		== Error::kStale);

	/* Same request id but a different engine generation is stale too. */
	reply = MakeKeyReply(1, 6, 1, 2, keyReply);
	transport.SetReply(reply);
	HAR_CHECK(client.ProcessKey(1, 2, 3,
		KeyEvent{ 'a', 0, false, 3 }, &result, 1000)
		== Error::kStale);

	/* Matching method generation but stale session token. */
	reply = MakeKeyReply(3, 5, 1, 99, keyReply);
	transport.SetReply(reply);
	HAR_CHECK(client.ProcessKey(1, 2, 3,
		KeyEvent{ 'a', 0, false, 3 }, &result, 1000)
		== Error::kStale);
}


HAR_TEST(EngineClientProcessKey)
{
	ScriptedTransport transport;
	EngineClient client(transport);
	client.Adopt(5, true);

	wire::KeyReply keyReply;
	keyReply.consumed = true;
	keyReply.hasCommit = true;
	keyReply.commit = "你";
	keyReply.hasSnapshot = true;
	keyReply.snapshot.composition.preedit = "ni";
	keyReply.snapshot.composition.cursorByte = 2;

	transport.SetReply(MakeKeyReply(1, 5, 7, 9, keyReply));
	EngineResult result;
	HAR_CHECK(client.ProcessKey(7, 9, 4,
		KeyEvent{ keysym::kReturn, kRimeShiftMask, false, 4 }, &result, 1000)
		== Error::kOk);
	HAR_CHECK(result.consumed);
	HAR_CHECK(result.hasCommit);
	HAR_CHECK_EQ(std::string("你"), result.commit);
	HAR_CHECK_EQ(std::string("ni"), result.snapshot.composition.preedit);

	HAR_CHECK_EQ(1u, transport.requests.size());
	wire::KeyRequest request;
	HAR_CHECK(wire::DecodeKeyRequest(transport.requests[0], request)
		== Error::kOk);
	HAR_CHECK_EQ(4u, request.sequence);
	HAR_CHECK_EQ(keysym::kReturn, request.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeShiftMask), request.modifiers);
}


HAR_TEST(EngineClientMalformedReply)
{
	ScriptedTransport transport;
	EngineClient client(transport);
	client.Adopt(5, true);

	wire::Message reply;
	reply.type = wire::MessageType::kKeyReply;
	reply.flags = wire::kFlagReply;
	reply.requestId = 1;
	reply.generation = 5;
	reply.methodGeneration = 1;
	reply.sessionToken = 2;
	reply.payload.assign(3, 0xff);
	transport.SetReply(reply);

	EngineResult result;
	HAR_CHECK(client.ProcessKey(1, 2, 1,
		KeyEvent{ 'a', 0, false, 1 }, &result, 1000)
		== Error::kProtocolError);

	/* Engine reports unavailable: the client stops claiming readiness. */
	wire::KeyReply unavailable;
	unavailable.error = Error::kUnavailable;
	transport.SetReply(MakeKeyReply(2, 5, 1, 2, unavailable));
	HAR_CHECK(client.ProcessKey(1, 2, 2,
		KeyEvent{ 'a', 0, false, 2 }, &result, 1000)
		== Error::kUnavailable);
	HAR_CHECK(!client.Ready());
}


HAR_TEST(EngineRoundTripWithFakeEngine)
{
	FakeEngine engine(1);
	EngineCore core(engine);
	HAR_CHECK(core.Initialize(NULL) == Error::kOk);
	LoopbackTransport transport(core);
	EngineClient client(transport);

	bool ready = false;
	uint64_t generation = 0;
	HAR_CHECK(client.Hello(&ready, &generation, NULL, 1000)
		== Error::kOk);
	HAR_CHECK(ready);
	HAR_CHECK_EQ(1u, generation);

	uint64_t session = 0;
	HAR_CHECK(client.Activate(11, &session, 1000) == Error::kOk);
	HAR_CHECK(session != 0);

	EngineResult result;
	HAR_CHECK(client.ProcessKey(11, session, 1,
		KeyEvent{ 'n', 0, false, 1 }, &result, 1000) == Error::kOk);
	HAR_CHECK(result.consumed);
	HAR_CHECK_EQ(std::string("n"), result.snapshot.composition.preedit);

	HAR_CHECK(client.ProcessKey(11, session, 2,
		KeyEvent{ 'i', 0, false, 2 }, &result, 1000) == Error::kOk);
	HAR_CHECK_EQ(std::string("ni"), result.snapshot.composition.preedit);

	/* A stale page must not select a row. */
	HAR_CHECK(client.SelectCandidate(11, session, 1, 0, &result, 1000)
		== Error::kStale);

	/* Candidate selection returns the commit through the same reply
	   structure as the key path. */
	HAR_CHECK(client.SelectCandidate(11, session, 0, 0, &result, 1000)
		== Error::kOk);
	HAR_CHECK(result.consumed);
	HAR_CHECK(result.hasCommit);
	HAR_CHECK_EQ(std::string("\xe7\x94\xb2"), result.commit);
	HAR_CHECK(result.snapshot.composition.preedit.empty());

	HAR_CHECK(client.ProcessKey(11, session, 3,
		KeyEvent{ 'n', 0, false, 3 }, &result, 1000) == Error::kOk);
	HAR_CHECK(client.ProcessKey(11, session, 4,
		KeyEvent{ ' ', 0, false, 4 }, &result, 1000) == Error::kOk);
	HAR_CHECK(result.hasCommit);
	HAR_CHECK_EQ(std::string("n"), result.commit);
	HAR_CHECK(result.snapshot.composition.preedit.empty());

	/* Old session token is rejected after re-activation. */
	const uint64_t oldSession = session;
	HAR_CHECK(client.Activate(12, &session, 1000) == Error::kOk);
	HAR_CHECK(session != oldSession);
	HAR_CHECK(client.ProcessKey(12, oldSession, 4,
		KeyEvent{ 'a', 0, false, 4 }, &result, 1000)
		== Error::kStale);

	HAR_CHECK(client.Deactivate(12, session, 1000) == Error::kOk);
}


HAR_TEST(EngineCoreWithoutEngineIsHonest)
{
	class MissingEngine : public Engine {
	public:
		Error Initialize(std::string*) override
			{ return Error::kUnavailable; }
		Error Shutdown() override { return Error::kOk; }
		bool IsReady() const override { return false; }
		uint64_t Generation() const override { return 1; }
		Error CreateSession(uint64_t*) override
			{ return Error::kUnavailable; }
		Error DestroySession(uint64_t) override
			{ return Error::kOk; }
		Error ProcessKey(uint64_t, uint32_t, const KeyEvent&,
			EngineResult*) override
			{ return Error::kUnavailable; }
		Error ClearComposition(uint64_t) override
			{ return Error::kUnavailable; }
		Error SetOption(const std::string&, bool) override
			{ return Error::kUnavailable; }
		Error SelectCandidate(uint64_t, int32_t, int32_t,
			EngineResult*) override
			{ return Error::kUnavailable; }
		Error GetSchemaList(std::vector<SchemaInfo>*) override
			{ return Error::kUnavailable; }
		Error SelectSchema(const std::string&) override
			{ return Error::kUnavailable; }
	};

	MissingEngine engine;
	EngineCore core(engine);
	HAR_CHECK(core.Initialize(NULL) == Error::kUnavailable);
	HAR_CHECK(!core.IsReady());

	wire::Message hello;
	hello.type = wire::MessageType::kHello;
	hello.requestId = 1;
	wire::Message reply;
	bool quit = false;
	HAR_CHECK(core.Handle(hello, &reply, &quit) == Error::kOk);
	HAR_CHECK(reply.type == wire::MessageType::kHelloReply);

	wire::HelloReply decoded;
	HAR_CHECK(wire::DecodeHelloReply(reply, decoded) == Error::kOk);
	HAR_CHECK(!decoded.ready);
	HAR_CHECK(decoded.error == Error::kUnavailable);

	wire::Message activate;
	activate.type = wire::MessageType::kActivate;
	activate.requestId = 2;
	activate.generation = 1;
	HAR_CHECK(core.Handle(activate, &reply, &quit) == Error::kOk);
	Error error;
	HAR_CHECK(wire::DecodePong(reply, error) == Error::kOk);
	HAR_CHECK(error == Error::kUnavailable);
}


HAR_TEST(FakeEngineSchemaList)
{
	FakeEngine engine(1);
	std::vector<SchemaInfo> schemas;
	HAR_CHECK(engine.GetSchemaList(&schemas) == Error::kOk);
	HAR_CHECK_EQ(static_cast<size_t>(1), schemas.size());
	HAR_CHECK_EQ(std::string("luna_pinyin"), schemas[0].id);
	HAR_CHECK(engine.SelectSchema("luna_pinyin") == Error::kOk);
	HAR_CHECK(engine.SelectSchema("missing") != Error::kOk);
}
