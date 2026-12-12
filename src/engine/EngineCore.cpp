/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "EngineCore.h"


namespace haikurime {


EngineCore::EngineCore(Engine& engine)
	:
	fEngine(engine),
	fInitialized(false),
	fSessionToken(0),
	fHasPendingAnchor(false)
{
}


Error
EngineCore::Initialize(std::string* version)
{
	Error error = fEngine.Initialize(&fVersion);
	fInitialized = error == Error::kOk;
	if (version != NULL)
		*version = fVersion;
	return error;
}


bool
EngineCore::TakeAnchor(wire::Anchor* anchor)
{
	if (!fHasPendingAnchor || anchor == NULL)
		return false;
	*anchor = fPendingAnchor;
	fHasPendingAnchor = false;
	return true;
}


Error
EngineCore::_FailKey(wire::Message* reply, Error error)
{
	reply->type = wire::MessageType::kKeyReply;
	wire::KeyReply keyReply;
	keyReply.error = error;
	keyReply.consumed = false;
	keyReply.hasCommit = false;
	keyReply.hasSnapshot = false;
	return wire::EncodeKeyReply(keyReply, reply->payload);
}


Error
EngineCore::_FailPong(wire::Message* reply, Error error)
{
	reply->type = wire::MessageType::kPong;
	return wire::EncodePong(error, reply->payload);
}


Error
EngineCore::_HandleKey(const wire::Message& request, wire::Message* reply)
{
	wire::KeyRequest keyRequest;
	Error error = wire::DecodeKeyRequest(request, keyRequest);
	if (error != Error::kOk)
		return _FailKey(reply, Error::kProtocolError);

	if (!IsReady())
		return _FailKey(reply, Error::kUnavailable);
	if (fSessionToken == 0 || request.sessionToken != fSessionToken)
		return _FailKey(reply, Error::kStale);

	KeyEvent key;
	key.keycode = keyRequest.keycode;
	key.modifiers = keyRequest.modifiers;
	key.released = keyRequest.released;
	key.sequence = keyRequest.sequence;

	EngineResult result;
	error = fEngine.ProcessKey(fSessionToken, keyRequest.sequence, key, &result);
	if (error != Error::kOk)
		return _FailKey(reply, error);
	if (result.hasCommit
		&& (result.commit.empty() || result.commit.size()
			> limits::kMaxCommitBytes)) {
		return _FailKey(reply, Error::kEngineError);
	}

	wire::KeyReply keyReply;
	keyReply.error = Error::kOk;
	keyReply.consumed = result.consumed;
	keyReply.hasCommit = result.hasCommit;
	keyReply.commit = result.commit;
	keyReply.hasSnapshot = true;
	keyReply.snapshot = result.snapshot;
	reply->type = wire::MessageType::kKeyReply;
	return wire::EncodeKeyReply(keyReply, reply->payload);
}


Error
EngineCore::Handle(const wire::Message& request, wire::Message* reply,
	bool* shouldQuit)
{
	if (reply == NULL)
		return Error::kInvalidArgument;
	if (shouldQuit != NULL)
		*shouldQuit = false;

	reply->version = wire::kProtocolVersion;
	reply->flags = wire::kFlagReply;
	reply->requestId = request.requestId;
	reply->generation = fEngine.Generation();
	reply->methodGeneration = request.methodGeneration;
	reply->sessionToken = request.sessionToken;
	reply->payload.clear();

	if (request.type == wire::MessageType::kHello) {
		wire::HelloReply hello;
		hello.ready = IsReady();
		hello.error = hello.ready ? Error::kOk
			: Error::kUnavailable;
		hello.engineVersion = IsReady() ? fVersion : "";
		hello.generation = fEngine.Generation();
		reply->type = wire::MessageType::kHelloReply;
		return wire::EncodeHelloReply(hello, reply->payload);
	}

	if (request.generation != fEngine.Generation()) {
		if (request.type == wire::MessageType::kKey)
			return _FailKey(reply, Error::kStale);
		return _FailPong(reply, Error::kStale);
	}

	switch (request.type) {
		case wire::MessageType::kPing:
			return _FailPong(reply, Error::kOk);

		case wire::MessageType::kActivate:
		{
			if (!IsReady())
				return _FailPong(reply, Error::kUnavailable);
			if (fSessionToken != 0)
				fEngine.DestroySession(fSessionToken);
			uint64_t token = 0;
			Error error = fEngine.CreateSession(&token);
			if (error != Error::kOk)
				return _FailPong(reply, error);
			fSessionToken = token;
			reply->sessionToken = token;
			return _FailPong(reply, Error::kOk);
		}

		case wire::MessageType::kDeactivate:
		{
			if (fSessionToken != 0 && request.sessionToken == fSessionToken) {
				fEngine.DestroySession(fSessionToken);
				fSessionToken = 0;
			}
			reply->sessionToken = 0;
			return _FailPong(reply, Error::kOk);
		}

		case wire::MessageType::kKey:
			return _HandleKey(request, reply);

		case wire::MessageType::kCancel:
		{
			if (fSessionToken != 0
				&& request.sessionToken == fSessionToken) {
				fEngine.ClearComposition(fSessionToken);
			}
			return _FailPong(reply, Error::kOk);
		}

		case wire::MessageType::kAnchor:
		{
			wire::Anchor anchor;
			if (wire::DecodeAnchor(request, anchor) != Error::kOk)
				return _FailPong(reply, Error::kInvalidArgument);
			fPendingAnchor = anchor;
			fHasPendingAnchor = true;
			return _FailPong(reply, Error::kOk);
		}

		case wire::MessageType::kShutdown:
		{
			if (fSessionToken != 0) {
				fEngine.DestroySession(fSessionToken);
				fSessionToken = 0;
			}
			fEngine.Shutdown();
			fInitialized = false;
			if (shouldQuit != NULL)
				*shouldQuit = true;
			return _FailPong(reply, Error::kOk);
		}

		default:
			return _FailPong(reply, Error::kProtocolError);
	}
}


} // namespace haikurime
