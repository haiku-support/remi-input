/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "Types.h"


namespace haikurime {


const char*
ErrorName(Error error)
{
	switch (error) {
		case Error::kOk:				return "ok";
		case Error::kInvalidArgument:	return "invalid-argument";
		case Error::kProtocolError:		return "protocol-error";
		case Error::kVersionMismatch:	return "version-mismatch";
		case Error::kTimeout:			return "timeout";
		case Error::kUnavailable:		return "unavailable";
		case Error::kStale:				return "stale";
		case Error::kTooLarge:			return "too-large";
		case Error::kIoError:			return "io-error";
		case Error::kEngineError:		return "engine-error";
		case Error::kCancelled:			return "cancelled";
	}
	return "unknown";
}


} // namespace haikurime
