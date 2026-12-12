/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_IPC_TRANSPORT_H
#define HAIKURIME_IPC_TRANSPORT_H


#include <cstdint>

#include "../common/Wire.h"


namespace haikurime {


/*! Abstract request/response transport. The Haiku implementation uses a
	BMessenger with a bounded timeout; tests use an in-process fake.

	Implementations must never block longer than |timeoutMicros| and must
	return Error::kTimeout on expiry.
*/
class Transport {
public:
	virtual ~Transport() {}

	virtual Error Call(const wire::Message& request,
		wire::Message* reply, int64_t timeoutMicros) = 0;
};


} // namespace haikurime


#endif // HAIKURIME_IPC_TRANSPORT_H
