/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_PLATFORM_HAIKU_LOCAL_TRANSPORT_H
#define HAIKURIME_PLATFORM_HAIKU_LOCAL_TRANSPORT_H


#include <Messenger.h>

#include "../../ipc/Transport.h"


namespace haikurime {
namespace haiku {


/*! BMessenger based transport. One request message carries one bounded
	wire frame as raw data. The reply is synchronous and therefore bounded
	by the caller supplied timeout.
*/
class LocalTransport : public Transport {
public:
	static const char* kEngineSignature;
	static const char* kPreferencesSignature;

	LocalTransport();

	Error Call(const wire::Message& request, wire::Message* reply,
		int64_t timeoutMicros) override;

	/*! Launches the engine service if it is not running. Rate limited by
		the caller. Returns B_OK when a messenger could be created. */
	status_t EnsureEngineRunning();

	bool IsEngineRunning() const;
	BMessenger EngineMessenger() const;

private:
	BMessenger	fEngine;
};


} // namespace haiku
} // namespace haikurime


#endif // HAIKURIME_PLATFORM_HAIKU_LOCAL_TRANSPORT_H
