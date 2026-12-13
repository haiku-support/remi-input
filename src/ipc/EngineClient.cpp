/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "EngineClient.h"


namespace haikurime {


EngineClient::EngineClient(Transport& transport)
	:
	fTransport(transport),
	fGeneration(0),
	fNextRequestId(1),
	fReady(false)
{
}


void
EngineClient::Adopt(uint64_t generation, bool ready,
	const std::string& engineVersion)
{
	fGeneration = generation;
	fReady = ready;
	fEngineVersion = engineVersion;
}


void
EngineClient::Reset()
{
	fGeneration = 0;
	fReady = false;
	fEngineVersion.clear();
}


uint64_t
EngineClient::_NextRequestId()
{
	if (fNextRequestId == 0)
		fNextRequestId = 1;
	return fNextRequestId++;
}


Error
EngineClient::_Call(wire::Message& request, wire::Message* reply,
	uint64_t* expectedRequestId, int64_t timeoutMicros)
{
	*expectedRequestId = request.requestId;
	Error error = fTransport.Call(request, reply, timeoutMicros);
	if (error != Error::kOk)
		return error;
	return Error::kOk;
}


Error
EngineClient::Hello(bool* ready, uint64_t* generation,
	std::string* engineVersion, int64_t timeoutMicros)
{
	wire::Message request;
	request.type = wire::MessageType::kHello;
	request.requestId = _NextRequestId();

	wire::Message reply;
	uint64_t requestId;
	Error error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk) {
		Reset();
		return error;
	}
	if ((reply.flags & wire::kFlagReply) == 0
		|| reply.requestId != requestId) {
		Reset();
		return Error::kProtocolError;
	}
	if (reply.type != wire::MessageType::kHelloReply) {
		Reset();
		return Error::kProtocolError;
	}

	wire::HelloReply hello;
	if (wire::DecodeHelloReply(reply, hello) != Error::kOk) {
		Reset();
		return Error::kProtocolError;
	}

	fGeneration = reply.generation;
	fReady = hello.ready && hello.error == Error::kOk;
	fEngineVersion = hello.engineVersion;

	if (ready != NULL)
		*ready = fReady;
	if (generation != NULL)
		*generation = fGeneration;
	if (engineVersion != NULL)
		*engineVersion = fEngineVersion;
	return hello.error;
}


Error
EngineClient::CancelComposition(uint64_t sessionToken, int64_t timeoutMicros)
{
	if (fGeneration == 0)
		return Error::kUnavailable;
	wire::Message request;
	request.type = wire::MessageType::kCancel;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	request.sessionToken = sessionToken;
	wire::Message reply;
	uint64_t requestId;
	Error error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error;
	if (reply.type != wire::MessageType::kPong)
		return Error::kProtocolError;
	Error engineError;
	if (wire::DecodePong(reply, engineError) != Error::kOk)
		return Error::kProtocolError;
	return engineError;
}


Error
EngineClient::SetAnchor(const wire::Anchor& anchor, int64_t timeoutMicros)
{
	if (fGeneration == 0)
		return Error::kUnavailable;

	wire::Message request;
	request.type = wire::MessageType::kAnchor;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	Error error = wire::EncodeAnchor(anchor, request.payload);
	if (error != Error::kOk)
		return error;

	wire::Message reply;
	uint64_t requestId;
	error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error;
	if (reply.type != wire::MessageType::kPong)
		return Error::kProtocolError;
	Error engineError;
	if (wire::DecodePong(reply, engineError) != Error::kOk)
		return Error::kProtocolError;
	return engineError;
}


Error
EngineClient::Ping(uint64_t* generation, int64_t timeoutMicros)
{
	wire::Message request;
	request.type = wire::MessageType::kPing;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;

	wire::Message reply;
	uint64_t requestId;
	Error error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error;
	if (reply.type != wire::MessageType::kPong)
		return Error::kProtocolError;
	Error engineError;
	if (wire::DecodePong(reply, engineError) != Error::kOk)
		return Error::kProtocolError;
	if (generation != NULL)
		*generation = reply.generation;
	return engineError;
}


Error
EngineClient::ProcessKey(uint64_t methodGeneration, uint64_t sessionToken,
	uint32_t sequence, const KeyEvent& key, EngineResult* result,
	int64_t timeoutMicros)
{
	if (result == NULL)
		return Error::kInvalidArgument;
	if (fGeneration == 0 || !fReady)
		return Error::kUnavailable;

	wire::KeyRequest keyRequest;
	keyRequest.sequence = sequence;
	keyRequest.keycode = key.keycode;
	keyRequest.modifiers = key.modifiers;
	keyRequest.released = key.released;

	wire::Message request;
	request.type = wire::MessageType::kKey;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	request.methodGeneration = methodGeneration;
	request.sessionToken = sessionToken;
	Error error = wire::EncodeKeyRequest(keyRequest,
		request.payload);
	if (error != Error::kOk)
		return error;

	wire::Message reply;
	uint64_t requestId;
	error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;

	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk) {
		if (error == Error::kStale)
			return error;
		return Error::kProtocolError;
	}
	if (reply.type != wire::MessageType::kKeyReply)
		return Error::kProtocolError;
	if (reply.methodGeneration != methodGeneration
		|| reply.sessionToken != sessionToken) {
		return Error::kStale;
	}

	wire::KeyReply keyReply;
	error = wire::DecodeKeyReply(reply, keyReply);
	if (error != Error::kOk)
		return error;
	if (keyReply.error == Error::kUnavailable) {
		fReady = false;
		return keyReply.error;
	}
	if (keyReply.error != Error::kOk)
		return keyReply.error;

	result->consumed = keyReply.consumed;
	result->hasCommit = keyReply.hasCommit;
	result->commit = keyReply.commit;
	result->snapshot = keyReply.snapshot;
	return Error::kOk;
}


Error
EngineClient::SelectCandidate(uint64_t methodGeneration, uint64_t sessionToken,
	int32_t pageNumber, int32_t index, EngineResult* result,
	int64_t timeoutMicros)
{
	if (result == NULL)
		return Error::kInvalidArgument;
	if (fGeneration == 0 || !fReady)
		return Error::kUnavailable;

	wire::SelectRequest selectRequest;
	selectRequest.pageNumber = pageNumber;
	selectRequest.index = index;
	wire::Message request;
	request.type = wire::MessageType::kSelect;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	request.methodGeneration = methodGeneration;
	request.sessionToken = sessionToken;
	Error error = wire::EncodeSelectRequest(selectRequest, request.payload);
	if (error != Error::kOk)
		return error;

	wire::Message reply;
	uint64_t requestId;
	error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error == Error::kStale ? error : Error::kProtocolError;
	if (reply.type != wire::MessageType::kSelectReply
		|| reply.methodGeneration != methodGeneration
		|| reply.sessionToken != sessionToken) {
		return Error::kStale;
	}

	wire::KeyReply keyReply;
	error = wire::DecodeKeyReply(reply, keyReply);
	if (error != Error::kOk)
		return error;
	if (keyReply.error != Error::kOk)
		return keyReply.error;
	*result = EngineResult();
	result->consumed = keyReply.consumed;
	result->hasCommit = keyReply.hasCommit;
	result->commit = keyReply.commit;
	if (keyReply.hasSnapshot)
		result->snapshot = keyReply.snapshot;
	return Error::kOk;
}


Error
EngineClient::Activate(uint64_t methodGeneration, uint64_t* sessionToken,
	int64_t timeoutMicros)
{
	if (fGeneration == 0 || sessionToken == NULL)
		return Error::kUnavailable;

	wire::Message request;
	request.type = wire::MessageType::kActivate;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	request.methodGeneration = methodGeneration;

	wire::Message reply;
	uint64_t requestId;
	Error error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error;
	if (reply.type != wire::MessageType::kPong)
		return Error::kProtocolError;
	Error engineError;
	if (wire::DecodePong(reply, engineError) != Error::kOk)
		return Error::kProtocolError;
	if (engineError == Error::kOk)
		*sessionToken = reply.sessionToken;
	return engineError;
}


Error
EngineClient::Deactivate(uint64_t methodGeneration, uint64_t sessionToken,
	int64_t timeoutMicros)
{
	if (fGeneration == 0)
		return Error::kUnavailable;

	wire::Message request;
	request.type = wire::MessageType::kDeactivate;
	request.requestId = _NextRequestId();
	request.generation = fGeneration;
	request.methodGeneration = methodGeneration;
	request.sessionToken = sessionToken;

	wire::Message reply;
	uint64_t requestId;
	Error error = _Call(request, &reply, &requestId, timeoutMicros);
	if (error != Error::kOk)
		return error;
	error = wire::ValidateReply(reply, requestId, fGeneration);
	if (error != Error::kOk)
		return error;
	if (reply.type != wire::MessageType::kPong)
		return Error::kProtocolError;
	Error engineError;
	if (wire::DecodePong(reply, engineError) != Error::kOk)
		return Error::kProtocolError;
	return engineError;
}


} // namespace haikurime
