/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "LocalTransport.h"

#include <AppFileInfo.h>
#include <Entry.h>
#include <Roster.h>

#include <new>
#include <unistd.h>
#include <vector>

#include "../../common/Utf8.h"


namespace haikurime {
namespace haiku {


const char* LocalTransport::kEngineSignature
	= "application/x-vnd.HaikuRime-engine";
const char* LocalTransport::kPreferencesSignature
	= "application/x-vnd.HaikuRime-preferences";

namespace {

const char* kPayloadField = "payload";
const uint32 kTransportMessage = 'HRIM';

/* BRoster::Launch(const char*) takes a MIME type, not a path: passing a
   path there fails with B_BAD_VALUE. Resolve the executable to an entry_ref
   first so the engine can be started on demand. */
status_t
LaunchExecutable(const char* path)
{
	entry_ref ref;
	status_t status = get_ref_for_path(path, &ref);
	if (status != B_OK)
		return status;
	return be_roster->Launch(&ref);
}


} // namespace


LocalTransport::LocalTransport()
	:
	fEngine(kEngineSignature)
{
}


BMessenger
LocalTransport::EngineMessenger() const
{
	return BMessenger(kEngineSignature);
}


bool
LocalTransport::IsEngineRunning() const
{
	BMessenger messenger(kEngineSignature);
	return messenger.IsValid();
}


status_t
LocalTransport::EnsureEngineRunning()
{
	BMessenger messenger(kEngineSignature);
	if (messenger.IsValid())
		return B_OK;

	/* The packaged engine is authoritative. A non-packaged engine is only a
	   development fallback for a tree that has not installed the package;
	   preferring it unconditionally would let a stale local build hijack a
	   packaged installation on another machine. */
	const char* packaged = "/boot/system/servers/rime_engine";
	const char* development = "/boot/system/non-packaged/servers/rime_engine";
	status_t status;
	if (access(packaged, X_OK) == 0)
		status = LaunchExecutable(packaged);
	else if (access(development, X_OK) == 0)
		status = LaunchExecutable(development);
	else
		status = be_roster->Launch(kEngineSignature);
	if (status == B_OK || status == B_ALREADY_RUNNING)
		return B_OK;
	return status;
}


Error
LocalTransport::Call(const wire::Message& request, wire::Message* reply,
	int64_t timeoutMicros)
{
	if (reply == NULL)
		return Error::kInvalidArgument;
	if (timeoutMicros <= 0)
		return Error::kTimeout;

	BMessenger messenger(kEngineSignature);
	if (!messenger.IsValid())
		return Error::kUnavailable;

	std::vector<uint8_t> frame;
	Error error = wire::Encode(request, frame);
	if (error != Error::kOk)
		return error;

	BMessage message(kTransportMessage);
	if (message.AddData(kPayloadField, B_RAW_TYPE, frame.data(),
			frame.size()) != B_OK) {
		return Error::kIoError;
	}

	BMessage response;
	status_t status = messenger.SendMessage(&message, &response,
		static_cast<bigtime_t>(timeoutMicros));
	if (status == B_TIMED_OUT || status == B_WOULD_BLOCK)
		return Error::kTimeout;
	if (status == B_BAD_PORT_ID || status == B_NAME_NOT_FOUND)
		return Error::kUnavailable;
	if (status != B_OK)
		return Error::kIoError;

	const void* data = NULL;
	ssize_t size = 0;
	if (response.FindData(kPayloadField, B_RAW_TYPE, &data, &size) != B_OK
		|| data == NULL || size < 0) {
		return Error::kProtocolError;
	}
	if (static_cast<size_t>(size) > limits::kMaxWireMessageBytes)
		return Error::kTooLarge;

	wire::Message decoded;
	error = wire::Decode(static_cast<const uint8_t*>(data),
		static_cast<size_t>(size), decoded);
	if (error != Error::kOk)
		return error;
	*reply = decoded;
	return Error::kOk;
}


} // namespace haiku
} // namespace haikurime
