/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * HaikuRimeEngine: native engine service.
 *
 * The service owns the single Rime session (or reports that no engine is
 * available). It is deliberately headless and serialized: every request is
 * handled on one looper thread.
 */
#include <Application.h>
#include <FindDirectory.h>
#include <Handler.h>
#include <Looper.h>
#include <Message.h>
#include <Path.h>
#include <Roster.h>

#include <cstdlib>
#include <new>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "../common/Wire.h"
#include "../engine/EngineCore.h"
#include "../engine/FakeEngine.h"
#include "../platform/haiku/LocalTransport.h"
#include "../ui/CandidateWindow.h"
#ifdef HAIKURIME_HAVE_RIME
#include "RimeAdapter.h"
#endif


using namespace haikurime;


namespace {


const uint32 kTransportMessage = 'HRIM';


#ifdef HAIKURIME_HAVE_RIME
const char* kSharedDataOverride = "HAIKURIME_SHARED_DATA_DIR";
const char* kUserDataOverride = "HAIKURIME_USER_DATA_DIR";


std::string
EnvOr(const char* name, const std::string& fallback)
{
	const char* value = getenv(name);
	if (value != NULL && value[0] != '\0')
		return std::string(value);
	return fallback;
}


std::string
FindDirectoryPath(directory_which which, const char* fallback)
{
	BPath path;
	if (find_directory(which, &path) == B_OK)
		return std::string(path.Path());
	return std::string(fallback);
}


RimePaths
MakeRimePaths()
{
	RimePaths paths;
	const std::string shared = EnvOr(kSharedDataOverride,
		FindDirectoryPath(B_SYSTEM_DATA_DIRECTORY, "/boot/system/data")
			+ "/rime-data");
	const std::string user = EnvOr(kUserDataOverride,
		FindDirectoryPath(B_USER_SETTINGS_DIRECTORY,
			"/boot/home/config/settings") + "/HaikuRime/rime");

	paths.sharedDataDir = shared;
	paths.userDataDir = user;
	paths.logDir = user + "/logs";
	paths.prebuiltDataDir = shared + "/build";
	paths.stagingDir = user + "/build";
	paths.distributionName = "HaikuRime";
	paths.distributionCodeName = "haikurime";
	paths.distributionVersion = "0.0.1";
	paths.appName = "rime.haikurime";
	return paths;
}
#endif
const char* kPayloadField = "payload";


class UnavailableEngine : public Engine {
public:
	Error Initialize(std::string* version) override
	{
		if (version != NULL)
			version->clear();
		return Error::kUnavailable;
	}

	Error Shutdown() override { return Error::kOk; }
	bool IsReady() const override { return false; }
	uint64_t Generation() const override { return 1; }

	Error CreateSession(uint64_t* sessionToken) override
	{
		(void)sessionToken;
		return Error::kUnavailable;
	}

	Error DestroySession(uint64_t sessionToken) override
	{
		(void)sessionToken;
		return Error::kOk;
	}

	Error ProcessKey(uint64_t sessionToken, uint32_t sequence,
		const KeyEvent& key, EngineResult* result) override
	{
		(void)sessionToken;
		(void)sequence;
		(void)key;
		(void)result;
		return Error::kUnavailable;
	}

	Error ClearComposition(uint64_t sessionToken) override
	{
		(void)sessionToken;
		return Error::kUnavailable;
	}
};


class ServiceHandler : public BHandler {
public:
	ServiceHandler(Engine& engine, const BMessenger& candidates)
		:
		BHandler("HaikuRimeEngine"),
		fCore(engine),
		fShouldQuit(false),
		fCandidates(candidates)
	{
		std::string version;
		fCore.Initialize(&version);
	}

	void MessageReceived(BMessage* message) override
	{
		if (message == NULL)
			return;
		if (message->what != kTransportMessage) {
			BHandler::MessageReceived(message);
			return;
		}

		const void* data = NULL;
		ssize_t size = 0;
		wire::Message request;
		wire::Message reply;
		bool quit = false;

		if (message->FindData(kPayloadField, B_RAW_TYPE, &data, &size)
				!= B_OK || data == NULL || size <= 0
			|| static_cast<size_t>(size) > limits::kMaxWireMessageBytes
			|| wire::Decode(static_cast<const uint8_t*>(data),
				static_cast<size_t>(size), request) != Error::kOk) {
			reply.type = wire::MessageType::kPong;
			wire::EncodePong(Error::kProtocolError, reply.payload);
		} else {
			fCore.Handle(request, &reply, &quit);
			if (request.type == wire::MessageType::kCancel
				|| request.type == wire::MessageType::kDeactivate
				|| request.type == wire::MessageType::kShutdown) {
				Snapshot empty;
				if (fCandidates.IsValid())
					CandidateWindow::PostSnapshot(fCandidates, empty);
			}
			if (request.type == wire::MessageType::kAnchor) {
				wire::Anchor anchor;
				if (fCore.TakeAnchor(&anchor) && fCandidates.IsValid()) {
					CandidateWindow::PostAnchor(fCandidates,
						BPoint(anchor.x, anchor.y), anchor.height);
				}
			}
			if (request.type == wire::MessageType::kKey) {
				wire::KeyReply keyReply;
				if (wire::DecodeKeyReply(reply, keyReply) == Error::kOk
					&& keyReply.hasSnapshot) {
					fprintf(stderr, "engine: snapshot preedit=%d "
						"candidates=%zu messenger=%d\n",
						static_cast<int>(keyReply.snapshot.composition
							.preedit.size()),
						keyReply.snapshot.menu.candidates.size(),
						fCandidates.IsValid() ? 1 : 0);
					if (fCandidates.IsValid()) {
						CandidateWindow::PostSnapshot(fCandidates,
							keyReply.snapshot);
					}
				}
			}
			if (getenv("HAIKURIME_DEBUG") != NULL) {
				fprintf(stderr, "engine: req=%d reqid=%llu gen=%llu "
					"session=%llu -> reply=%d\n",
					static_cast<int>(request.type),
					static_cast<unsigned long long>(request.requestId),
					static_cast<unsigned long long>(request.generation),
					static_cast<unsigned long long>(request.sessionToken),
					static_cast<int>(reply.type));
				if (request.type == wire::MessageType::kCancel
				|| request.type == wire::MessageType::kDeactivate
				|| request.type == wire::MessageType::kShutdown) {
				Snapshot empty;
				if (fCandidates.IsValid())
					CandidateWindow::PostSnapshot(fCandidates, empty);
			}
			if (request.type == wire::MessageType::kAnchor) {
				wire::Anchor anchor;
				if (fCore.TakeAnchor(&anchor) && fCandidates.IsValid()) {
					CandidateWindow::PostAnchor(fCandidates,
						BPoint(anchor.x, anchor.y), anchor.height);
				}
			}
			if (request.type == wire::MessageType::kKey) {
					wire::KeyRequest keyRequest;
					wire::KeyReply keyReply;
					if (wire::DecodeKeyRequest(request, keyRequest)
							== Error::kOk
						&& wire::DecodeKeyReply(reply, keyReply)
							== Error::kOk) {
						fprintf(stderr, "engine: key=%u mods=0x%x "
							"consumed=%d preedit=%d commit=%d\n",
							keyRequest.keycode, keyRequest.modifiers,
							keyReply.consumed ? 1 : 0,
							static_cast<int>(keyReply.snapshot.composition
								.preedit.size()),
							keyReply.hasCommit
								? static_cast<int>(keyReply.commit.size()) : 0);
					}
				}
			}
		}

		std::vector<uint8_t> frame;
		if (wire::Encode(reply, frame) == Error::kOk) {
			BMessage response(kTransportMessage);
			if (response.AddData(kPayloadField, B_RAW_TYPE, frame.data(),
					frame.size()) == B_OK) {
				status_t status = message->SendReply(&response);
				if (status != B_OK) {
					fprintf(stderr, "engine: SendReply failed: %s\n",
						strerror(status));
				}
			}
		}

		if (quit) {
			fShouldQuit = true;
			be_app->PostMessage(B_QUIT_REQUESTED);
		}
	}

	bool ShouldQuit() const { return fShouldQuit; }

private:
	EngineCore	fCore;
	bool		fShouldQuit;
	BMessenger	fCandidates;
};


class EngineApplication : public BApplication {
public:
	explicit EngineApplication(bool useFakeEngine)
		:
		BApplication(haiku::LocalTransport::kEngineSignature),
		fUseFakeEngine(useFakeEngine),
		fHandler(NULL),
		fCandidateWindow(NULL)
	{
	}

	~EngineApplication() override
	{
		if (fCandidateWindow != NULL) {
			fCandidateWindow->Lock();
			fCandidateWindow->Quit();
			fCandidateWindow = NULL;
		}
		delete fHandler;
	}

	void ReadyToRun() override
	{
		if (fUseFakeEngine) {
			fEngine.reset(new(std::nothrow) FakeEngine());
		} else {
#ifdef HAIKURIME_HAVE_RIME
			fEngine.reset(new(std::nothrow) RimeAdapter(MakeRimePaths()));
#else
			fEngine.reset(new(std::nothrow) UnavailableEngine());
#endif
		}
		if (!fEngine) {
			Quit();
			return;
		}

		fCandidateWindow = new(std::nothrow) CandidateWindow();
		BMessenger candidates;
		if (fCandidateWindow != NULL)
			candidates = BMessenger(fCandidateWindow);

		fHandler = new(std::nothrow) ServiceHandler(*fEngine, candidates);
		if (fHandler == NULL)
			Quit();
	}

	void MessageReceived(BMessage* message) override
	{
		/* BMessenger(signature) addresses the application looper, so all
		   engine requests arrive here and are serialized on this thread. */
		if (message != NULL && fHandler != NULL
			&& message->what == kTransportMessage) {
			fHandler->MessageReceived(message);
			return;
		}
		BApplication::MessageReceived(message);
	}

	bool QuitRequested() override
	{
		return true;
	}

private:
	bool		fUseFakeEngine;
	std::unique_ptr<Engine> fEngine;
	ServiceHandler* fHandler;
	CandidateWindow* fCandidateWindow;
};


} // namespace


int
main(int argc, char** argv)
{
	bool useFakeEngine = false;
	try {
		for (int i = 1; i < argc; i++) {
			if (strcmp(argv[i], "--fake-engine") == 0)
				useFakeEngine = true;
		}
		EngineApplication application(useFakeEngine);
		application.Run();
	} catch (...) {
		return 1;
	}
	return 0;
}
