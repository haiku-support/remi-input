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
#include <filesystem>
#include <fstream>
#include <chrono>
#include <ctime>
#include <Looper.h>
#include <Message.h>
#include <Path.h>
#include <Roster.h>

#include <cstdlib>
#include <new>
#include <cstdio>
#include <cstring>
#include <memory>
#include <unistd.h>
#include <string>
#include <vector>

#include "../common/Wire.h"
#include "../engine/EngineCore.h"
#include "../engine/FakeEngine.h"
#include "../platform/haiku/LocalTransport.h"
#include "../ui/CandidateWindow.h"
#include "../ui/PreferencesWindow.h"
#include "../ui/ToolbarWindow.h"
#ifdef HAIKURIME_HAVE_RIME
#include "RimeAdapter.h"
#endif


using namespace haikurime;


namespace {


#ifndef HAIKURIME_VERSION
#define HAIKURIME_VERSION "0.0.3"
#endif


const uint32 kTransportMessage = 'HRIM';
const uint32 kMsgRegisterFrontend = 'HRrg';
const uint32 kMsgClosePreferences = 'HRpx';
const uint32 kMsgMenuRequestSchemas = 'HRmq';
const uint32 kMsgSetOption = 'HRoo';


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


RimePaths MakeRimePaths();


/* HaikuRime deliberately makes `/` in half-shape Chinese punctuation mode
   show Chinese/ASCII choices. Upstream rime-ice maps half-shape `/` directly
   to an ASCII slash; leaving that untouched makes the frontend look as if it
   failed to map a Chinese symbol. This is a user-editable default: an
   existing rime_ice.custom.yaml is never overwritten. */
void
EnsureDefaultRimeCustomPatch()
{
	const RimePaths paths = MakeRimePaths();
	std::error_code ec;
	std::filesystem::create_directories(paths.userDataDir, ec);
	if (ec)
		return;
	const std::filesystem::path custom =
		std::filesystem::path(paths.userDataDir) / "rime_ice.custom.yaml";
	if (std::filesystem::exists(custom, ec))
		return;
	std::ofstream output(custom);
	if (!output)
		return;
	output << "patch:\n"
		<< "  punctuator:\n"
		<< "    half_shape:\n"
		<< "      \"/\": [\"、\", \"／\", \"/\"]\n";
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
	paths.distributionVersion = HAIKURIME_VERSION;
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

	Error SetOption(const std::string& name, bool value) override
	{
		(void)name;
		(void)value;
		return Error::kUnavailable;
	}

	Error SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
		int32_t index, EngineResult* result) override
	{
		(void)sessionToken;
		(void)pageNumber;
		(void)index;
		(void)result;
		return Error::kUnavailable;
	}

	Error GetSchemaList(std::vector<SchemaInfo>* schemas) override
	{
		if (schemas != NULL)
			schemas->clear();
		return Error::kUnavailable;
	}

	Error SelectSchema(const std::string& schemaId) override
	{
		(void)schemaId;
		return Error::kUnavailable;
	}
};


static Error
BackupUserData()
{
	const RimePaths paths = MakeRimePaths();
	const std::filesystem::path source(paths.userDataDir);
	if (!std::filesystem::is_directory(source))
		return Error::kIoError;
	const std::filesystem::path backupRoot =
		std::filesystem::path(paths.userDataDir).parent_path() / "backups";
	std::error_code ec;
	std::filesystem::create_directories(backupRoot, ec);
	if (ec)
		return Error::kIoError;
	char stamp[32];
	const std::time_t now = std::time(NULL);
	std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));
	const std::filesystem::path destination = backupRoot / stamp;
	std::filesystem::create_directories(destination, ec);
	if (ec)
		return Error::kIoError;
	for (std::filesystem::recursive_directory_iterator it(source, ec), end;
			!ec && it != end; it.increment(ec)) {
		const std::filesystem::path relative =
			std::filesystem::relative(it->path(), source, ec);
		if (ec)
			return Error::kIoError;
		const std::string first = relative.begin() != relative.end()
			? relative.begin()->string() : std::string();
		if (first == "build" || first == "logs")
			continue;
		const std::filesystem::path target = destination / relative;
		if (it->is_directory()) {
			std::filesystem::create_directories(target, ec);
		} else if (it->is_regular_file()) {
			std::filesystem::create_directories(target.parent_path(), ec);
			std::filesystem::copy_file(it->path(), target,
				std::filesystem::copy_options::overwrite_existing, ec);
		}
		if (ec)
			return Error::kIoError;
	}
	return ec ? Error::kIoError : Error::kOk;
}


class ServiceHandler : public BHandler {
public:
	ServiceHandler(Engine& engine, const BMessenger& candidates,
		const BMessenger& toolbar)
		:
		BHandler("HaikuRimeEngine"),
		fCore(engine),
		fShouldQuit(false),
		fCandidates(candidates),
		fToolbar(toolbar)
	{
		std::string version;
		fCore.Initialize(&version);
	}

	void MessageReceived(BMessage* message) override
	{
		if (message == NULL)
			return;
		fprintf(stderr, "service message %.4s\n",
			message != NULL ? (char*)&message->what : "null");
		if (message->what == kMsgMenuRequestSchemas) {
			std::vector<SchemaInfo> schemas;
			fCore.GetSchemaList(&schemas);
			BMessage reply('HRml');
			for (size_t i = 0; i < schemas.size(); i++) {
				reply.AddString("id", schemas[i].id.c_str());
				reply.AddString("name", schemas[i].name.c_str());
			}
			message->SendReply(&reply);
			return;
		}
		if (message->what == 'HRpd'
			|| message->what == 'HRpy'
			|| message->what == 'HRpk') {
			Error error = Error::kUnavailable;
			if (message->what == 'HRpd')
				error = fCore.Deploy(true);
			else if (message->what == 'HRpy')
				error = fCore.SyncUserData();
			else
				error = BackupUserData();
			fprintf(stderr, "prefs maintenance what=%.4s error=%d\n",
				(char*)&message->what, static_cast<int>(error));
			return;
		}
		if (message->what == kMsgSetOption) {
			const char* name = NULL;
			bool value = false;
			if (message->FindString("name", &name) == B_OK
				&& message->FindBool("value", &value) == B_OK)
				fCore.SetOption(name, value);
			return;
		}
		if (message->what == kMsgPrefsRequestSchemas) {
			std::vector<SchemaInfo> schemas;
			Error error = fCore.GetSchemaList(&schemas);
			fprintf(stderr, "prefs handler: schemas error=%d count=%zu valid=%d\n",
				static_cast<int>(error), schemas.size(),
				fPreferences.IsValid() ? 1 : 0);
			BMessage reply(kMsgPrefsSchemaList);
			for (size_t i = 0; i < schemas.size(); i++) {
				reply.AddString("id", schemas[i].id.c_str());
				reply.AddString("name", schemas[i].name.c_str());
			}
			if (fPreferences.IsValid())
				fPreferences.SendMessage(&reply);
			return;
		}
		if (message->what == kMsgPrefsSelectSchema) {
			const char* id = NULL;
			if (message->FindString("id", &id) == B_OK)
				fCore.SelectSchema(id);
			if (fPreferences.IsValid()) {
				BMessage status(kMsgPrefsSchemaList);
				std::vector<SchemaInfo> schemas;
				fCore.GetSchemaList(&schemas);
				for (size_t i = 0; i < schemas.size(); i++) {
					status.AddString("id", schemas[i].id.c_str());
					status.AddString("name", schemas[i].name.c_str());
				}
				fPreferences.SendMessage(&status);
			}
			return;
		}
		if (message->what == kMsgToolbarRequestSchemas) {
			std::vector<SchemaInfo> schemas;
			Error schemaError = fCore.GetSchemaList(&schemas);
			fprintf(stderr, "toolbar schemas: error=%d count=%zu valid=%d\n",
				static_cast<int>(schemaError), schemas.size(),
				fToolbar.IsValid() ? 1 : 0);
			BMessage reply(kMsgToolbarSchemaList);
			for (size_t i = 0; i < schemas.size(); i++) {
				reply.AddString("id", schemas[i].id.c_str());
				reply.AddString("name", schemas[i].name.c_str());
			}
			if (fToolbar.IsValid())
				fToolbar.SendMessage(&reply);
			return;
		}
		if (message->what == kMsgToolbarSelectSchema) {
			const char* id = NULL;
			if (message->FindString("id", &id) == B_OK)
				fCore.SelectSchema(id);
			return;
		}
		if (message->what == kMsgToolbarToggleAscii
			|| message->what == kMsgToolbarToggleSimplified) {
			bool value = false;
			message->FindBool("value", &value);
			fCore.SetOption(message->what == kMsgToolbarToggleAscii
				? "ascii_mode" : "simplification", value);
			return;
		}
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

			if (request.type == wire::MessageType::kKey
				|| request.type == wire::MessageType::kSelect) {
				wire::KeyReply keyReply;
				if (wire::DecodeKeyReply(reply, keyReply) == Error::kOk
					&& keyReply.hasSnapshot) {
					if (getenv("HAIKURIME_DEBUG") != NULL) {
						fprintf(stderr, "engine: snapshot preedit=%d "
							"candidates=%zu messenger=%d\n",
							static_cast<int>(keyReply.snapshot.composition
								.preedit.size()),
							keyReply.snapshot.menu.candidates.size(),
							fCandidates.IsValid() ? 1 : 0);
					}
					if (fCandidates.IsValid()) {
						CandidateWindow::PostSnapshot(fCandidates,
							keyReply.snapshot);
					}
					ToolbarWindow::PostStatus(fToolbar,
						keyReply.snapshot.status);
				}
			}

			if (getenv("HAIKURIME_DEBUG") != NULL) {
				fprintf(stderr, "engine: ts=%lld req=%d reqid=%llu "
					"gen=%llu session=%llu -> reply=%d\n",
					static_cast<long long>(system_time()),
					static_cast<int>(request.type),
					static_cast<unsigned long long>(request.requestId),
					static_cast<unsigned long long>(request.generation),
					static_cast<unsigned long long>(request.sessionToken),
					static_cast<int>(reply.type));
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

	void SetToolbar(const BMessenger& toolbar) { fToolbar = toolbar; }
	void SetPreferences(const BMessenger& preferences)
		{ fPreferences = preferences; }

private:
	EngineCore	fCore;
	bool		fShouldQuit;
	BMessenger	fCandidates;
	BMessenger	fToolbar;
	BMessenger	fPreferences;
};


class EngineApplication : public BApplication {
public:
	explicit EngineApplication(bool useFakeEngine, bool disableUi,
		bool enableToolbar)
		:
		BApplication(haiku::LocalTransport::kEngineSignature),
		fUseFakeEngine(useFakeEngine),
		fDisableUi(disableUi),
		fEnableToolbar(enableToolbar),
		fHandler(NULL),
		fCandidateWindow(NULL),
		fPreferencesWindow(NULL),
		fToolbar(NULL)
	{
	}

	~EngineApplication() override
	{
		if (fCandidateWindow != NULL) {
			fCandidateWindow->Lock();
			fCandidateWindow->Quit();
			fCandidateWindow = NULL;
		}
		if (fPreferencesWindow != NULL) {
			fPreferencesWindow->Lock();
			fPreferencesWindow->Quit();
			fPreferencesWindow = NULL;
		}
		if (fToolbar != NULL) {
			fToolbar->Lock();
			fToolbar->Quit();
			fToolbar = NULL;
		}
		delete fHandler;
	}

	void ReadyToRun() override
	{
		if (fUseFakeEngine) {
			fEngine.reset(new(std::nothrow) FakeEngine());
		} else {
#ifdef HAIKURIME_HAVE_RIME
			EnsureDefaultRimeCustomPatch();
			fEngine.reset(new(std::nothrow) RimeAdapter(MakeRimePaths()));
#else
			fEngine.reset(new(std::nothrow) UnavailableEngine());
#endif
		}
		if (!fEngine) {
			Quit();
			return;
		}

		BMessenger candidates;
		if (!fDisableUi) {
			fCandidateWindow = new(std::nothrow) CandidateWindow();
			if (fCandidateWindow != NULL)
				candidates = BMessenger(fCandidateWindow);
		}

		fHandler = new(std::nothrow) ServiceHandler(*fEngine, candidates,
			BMessenger());
		if (fHandler == NULL) {
			Quit();
			return;
		}
		AddHandler(fHandler);

		if (!fDisableUi && fEnableToolbar) {
			fToolbar = new(std::nothrow) ToolbarWindow(BMessenger(fHandler));
			if (fToolbar != NULL) {
				fToolbar->Show();
				fHandler->SetToolbar(BMessenger(fToolbar));
			}
		}
	}

	void MessageReceived(BMessage* message) override
	{
		fprintf(stderr, "app message %.4s handler=%p\n",
			message != NULL ? (char*)&message->what : "null",
			(void*)fHandler);
		if (message != NULL && message->what == kMsgShowPreferences) {
			if (fPreferencesWindow == NULL) {
				fPreferencesWindow = new(std::nothrow)
					PreferencesWindow(BMessenger(fHandler));
				if (fHandler != NULL && fPreferencesWindow != NULL)
					fHandler->SetPreferences(BMessenger(fPreferencesWindow));
				if (fPreferencesWindow != NULL)
					fPreferencesWindow->RequestSchemas();
			}
			if (fPreferencesWindow != NULL) {
				fPreferencesWindow->Show();
				fPreferencesWindow->Activate();
			}
			return;
		}
		if (message != NULL && fHandler != NULL
			&& (message->what == kMsgMenuRequestSchemas
				|| message->what == kMsgSetOption
				|| message->what == 'HRpd'
				|| message->what == 'HRpy'
				|| message->what == 'HRpk'
				|| message->what == 'RTsc'
				|| message->what == kMsgToolbarRequestSchemas)) {
			fHandler->MessageReceived(message);
			return;
		}
		if (message != NULL && message->what == kMsgPreferencesClosed) {
			/* The window is already quitting (and will delete itself).
			   Only forget the pointer; do not call Quit() again. */
			fPreferencesWindow = NULL;
			if (fHandler != NULL)
				fHandler->SetPreferences(BMessenger());
			return;
		}
		if (message != NULL && message->what == kMsgClosePreferences) {
			if (fPreferencesWindow != NULL) {
				fPreferencesWindow->Lock();
				fPreferencesWindow->Quit();
				fPreferencesWindow = NULL;
				if (fHandler != NULL)
					fHandler->SetPreferences(BMessenger());
			}
			return;
		}
		if (message != NULL && message->what == kMsgRegisterFrontend) {
			BMessenger frontend;
			if (message->FindMessenger("frontend", &frontend) == B_OK
				&& fCandidateWindow != NULL) {
				fCandidateWindow->SetFrontend(frontend);
			}
			return;
		}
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
	bool		fDisableUi;
	bool		fEnableToolbar;
	std::unique_ptr<Engine> fEngine;
	ServiceHandler* fHandler;
	CandidateWindow* fCandidateWindow;
	PreferencesWindow* fPreferencesWindow;
	ToolbarWindow* fToolbar;
};


} // namespace


int
main(int argc, char** argv)
{
	bool useFakeEngine = false;
	bool disableUi = getenv("HAIKURIME_DISABLE_UI") != NULL;
	try {
		for (int i = 1; i < argc; i++) {
			if (strcmp(argv[i], "--fake-engine") == 0)
				useFakeEngine = true;
			else if (strcmp(argv[i], "--no-ui") == 0
				|| strcmp(argv[i], "--headless") == 0)
				disableUi = true;
		}
		bool enableToolbar = false;
		if (!disableUi) {
			/* Development switches: marker files keep the add-on launch path
			   unchanged. Candidate UI is on by default; the persistent
			   toolbar is opt-in until its ownership is settled by ADR 0005. */
			BPath settings;
			if (find_directory(B_USER_SETTINGS_DIRECTORY, &settings) == B_OK) {
				settings.Append("HaikuRime/headless");
				if (access(settings.Path(), F_OK) == 0)
					disableUi = true;
				settings = BPath();
				find_directory(B_USER_SETTINGS_DIRECTORY, &settings);
				settings.Append("HaikuRime/toolbar");
				if (access(settings.Path(), F_OK) == 0)
					enableToolbar = true;
			}
		}
		EngineApplication application(useFakeEngine, disableUi,
			enableToolbar);
		application.Run();
	} catch (...) {
		return 1;
	}
	return 0;
}
