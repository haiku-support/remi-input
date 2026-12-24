/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * RimeMethod.so: thin native input_server method add-on.
 *
 * The add-on contains no Rime engine and no Lua. It maps Haiku key messages
 * to the Rime key protocol, performs one bounded IPC request per key and
 * translates the engine's result into native B_INPUT_METHOD_EVENT messages.
 */
#include <InputServerMethod.h>

#include <AppDefs.h>
#include <OS.h>
#include <Application.h>
#include <Catalog.h>
#include <Handler.h>
#include <Input.h>
#include <InterfaceDefs.h>
#include <Looper.h>
#include <Menu.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Roster.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdlib>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "../../common/Keysyms.h"
#include "../../common/Types.h"
#include "../../common/Wire.h"
#include "../../ipc/EngineClient.h"
#include "../haiku/Composition.h"
#include "../haiku/KeyMapper.h"
#include "../haiku/LocalTransport.h"
#include "../haiku/Protocol.h"


namespace {


/* 16x16 B_CMAP8 icon derived from the user-supplied Rime original
   artwork (rime_haiku_original.zip). The source is nearly white on a
   transparent/white field and BInputServerMethod icons have no alpha, so
   the bitmap is rendered as a white Rime mark on a blue field to remain
   distinguishable from BeCJK's yellow "中" icon. */
static const uchar kRimeIcon[16 * 16] = {
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x3f,0x20,0x20,0x3f,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x3f,0x3f,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x20,0x20,0x20,
	0x20,0x20,0x20,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
	0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
};


/* ASCII mode uses a green field with a white "A" so the Deskbar method
   replicant reflects the active input mode instead of always showing the
   Chinese blue mark. BInputServerMethod icons are 16x16 B_CMAP8; 0x38 is
   the palette's medium green and 0x3f is white. */
static const uchar kRimeAsciiIcon[16 * 16] = {
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,0x3f,0x3f,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
	0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,0x38,
};
static bool
DebugLogEnabled()
{
	static const bool enabled = getenv("HAIKURIME_DEBUG") != NULL;
	return enabled;
}


static void
LogKey(const char* format, ...)
{
	/* Key logging is diagnostic only: it opens, writes and closes the log on
	   every call, so it stays off unless HAIKURIME_DEBUG is set.  Never embed
	   a build-tree path in the shipped add-on; the automated test build may
	   provide a fallback through HAIKURIME_KEY_LOG. */
	if (!DebugLogEnabled())
		return;
	const char* path = getenv("HAIKURIME_LOG");
	if (path == NULL || path[0] == '\0')
		path = getenv("HAIKURIME_KEY_LOG");
	if (path == NULL || path[0] == '\0') {
#ifdef HAIKURIME_KEY_LOG
		path = HAIKURIME_KEY_LOG;
#else
		return;
#endif
	}
	int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd < 0)
		return;
	char buffer[512];
	char prefix[64];
	int prefixLength = snprintf(prefix, sizeof(prefix), "%lld ",
		static_cast<long long>(system_time()));
	if (prefixLength > 0)
		write(fd, prefix, prefixLength);
	va_list args;
	va_start(args, format);
	int length = vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	if (length > 0)
		write(fd, buffer, std::min(static_cast<size_t>(length),
			sizeof(buffer) - 1));
	close(fd);
}


#define B_TRANSLATION_CONTEXT "RimeMethod"

#ifndef HAIKURIME_METHOD_NAME
#define HAIKURIME_METHOD_NAME "Rime"
#endif

const uint32 kMsgOpenPreferences = 'HRPF';
const uint32 kMsgRegisterFrontend = 'HRrg';
const uint32 kMsgSelectCandidate = 'HRsc';
const uint32 kMsgMenuRequestSchemas = 'HRmq';
const uint32 kMsgMenuToggleAscii = 'HRma';
const uint32 kMsgMenuToggleSimplified = 'HRms';
const uint32 kMsgMenuToggleFullShape = 'HRmf';
const uint32 kMsgMenuTogglePunctuation = 'HRmp';
const uint32 kMsgMenuSelectSchema = 'HRmc';
const uint32 kMsgSetOption = 'HRoo';
const uint32 kMsgEngineSelectSchema = 'RTsc';


class RimeMethod;


class MethodReplyHandler : public BHandler {
public:
	explicit MethodReplyHandler(RimeMethod* method)
		:
		BHandler("RimeMethodReply"),
		fMethod(method)
	{
	}

	void MessageReceived(BMessage* message) override;

private:
	RimeMethod*	fMethod;
};


class RimeMethod : public BInputServerMethod {
public:
	RimeMethod();
	virtual ~RimeMethod();

	status_t InitCheck() override;
	filter_result Filter(BMessage* message, BList* outList) override;
	status_t MethodActivated(bool active) override;

	/* Called by the reply handler (reply looper thread). */
	void ClientStopped();
	void SetLocations(const std::vector<BPoint>& points,
		const std::vector<float>& heights);

	/* Called by the reply handler for menu items. */
	void OpenPreferences();
	void SelectCandidate(int32 pageNumber, int32 index);
	void SelectSchema(const char* schemaId);
	void SetOption(const char* name, bool value);

private:
	friend class MethodReplyHandler;

	void _StartConnectionThread();
	void _RegisterFrontend();
	void _BuildMenu();
	void _StopConnectionThread();
	void _ConnectionLoop();
	void _PublishEngineState(bool ready, uint64_t generation);
	void _HandleEngineFailure(haikurime::Error error);
	void _LoadKeymap();
	void _UpdateMethodIcon();
	void _HandleModifierChange(uint32_t modifiers);
	void _ClearHeldKeys();
	void _TrackHeldKey(uint32_t keysym);
	bool _ReleaseHeldKey(uint32_t keysym);
	bool _EnqueueActions(const std::vector<haikurime::haiku::Action>& actions);
	void _AbortTransaction();
	haikurime::Error _SendKey(const haikurime::KeyEvent& key,
		uint64_t generation, haikurime::EngineResult* result);

	haikurime::haiku::LocalTransport	fTransport;
	haikurime::haiku::CompositionManager	fComposition;
	haikurime::haiku::KeymapInfo			fKeymap;
	bool					fHasKeymap;

	std::atomic<bool>		fActive;
	std::atomic<bool>		fStopThread;
	std::atomic<bool>		fEngineReady;
	std::atomic<bool>		fEngineLost;
	std::atomic<bool>		fClientStopped;
	std::atomic<uint64_t>	fEngineGeneration;
	std::atomic<uint64_t>	fSessionToken;
	std::atomic<uint64_t>	fMethodGeneration;
	uint32_t				fLastModifiers;
	bool					fRawShiftSeen;
	bool					fMenuBuilt;
	haikurime::SchemaStatus	fLastStatus;
	bool					fIconShowsAscii;

	std::thread				fConnectionThread;
	BLooper*				fReplyLooper;
	MethodReplyHandler*		fReplyHandler;
	BMessenger				fReplyMessenger;

	std::mutex				fLocationLock;
	std::vector<BPoint>		fLastLocations;
	std::vector<float>		fLastHeights;

	uint32_t				fSequence;
	uint32_t				fHeldKeys[32];
	uint8_t					fHeldCounts[32];
};


void
MethodReplyHandler::MessageReceived(BMessage* message)
{
	if (message == NULL)
		return;

	if (message->what == B_INPUT_METHOD_EVENT) {
		int32 opcode;
		if (message->FindInt32("be:opcode", &opcode) == B_OK) {
			if (opcode == B_INPUT_METHOD_STOPPED) {
				fMethod->ClientStopped();
			} else if (opcode == B_INPUT_METHOD_LOCATION_REQUEST) {
				std::vector<BPoint> points;
				std::vector<float> heights;
				if (haikurime::haiku::ParseLocationReply(*message, &points,
						&heights)) {
					fMethod->SetLocations(points, heights);
				}
			}
		}
		return;
	}

	if (message->what == kMsgOpenPreferences) {
		fMethod->OpenPreferences();
		return;
	}

	if (message->what == kMsgMenuToggleAscii) {
		bool ascii = !fMethod->fLastStatus.isAsciiMode;
		fMethod->SetOption("ascii_mode", ascii);
		fMethod->fLastStatus.isAsciiMode = ascii;
		fMethod->_UpdateMethodIcon();
		return;
	}
	if (message->what == kMsgMenuToggleSimplified) {
		fMethod->SetOption("simplification",
			!fMethod->fLastStatus.isSimplified);
		return;
	}
	if (message->what == kMsgMenuToggleFullShape) {
		fMethod->SetOption("full_shape", !fMethod->fLastStatus.isFullShape);
		return;
	}
	if (message->what == kMsgMenuTogglePunctuation) {
		fMethod->SetOption("ascii_punct",
			!fMethod->fLastStatus.isAsciiPunctuation);
		return;
	}
	if (message->what == kMsgMenuSelectSchema) {
		const char* id = NULL;
		if (message->FindString("id", &id) == B_OK)
			fMethod->SelectSchema(id);
		return;
	}
	if (message->what == kMsgSelectCandidate) {
		int32 pageNumber = 0;
		int32 index = 0;
		if (message->FindInt32("page", &pageNumber) == B_OK
			&& message->FindInt32("index", &index) == B_OK) {
			fMethod->SelectCandidate(pageNumber, index);
		}
		return;
	}

	BHandler::MessageReceived(message);
}


RimeMethod::RimeMethod()
	:
	BInputServerMethod(HAIKURIME_METHOD_NAME, kRimeIcon),
	fComposition(),
	fActive(false),
	fStopThread(false),
	fEngineReady(false),
	fEngineLost(false),
	fClientStopped(false),
	fEngineGeneration(0),
	fSessionToken(0),
	fMethodGeneration(0),
	fLastModifiers(0),
	fRawShiftSeen(false),
	fMenuBuilt(false),
	fIconShowsAscii(false),
	fConnectionThread(),
	fReplyLooper(NULL),
	fReplyHandler(NULL),
	fReplyMessenger(),
	fSequence(0)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
	}
	LogKey("addon constructed name=%s\n", HAIKURIME_METHOD_NAME);
}


RimeMethod::~RimeMethod()
{
	MethodActivated(false);

	/* AddOnManager::_UnregisterAddOn() deletes the add-on and unloads its
	   image as soon as this destructor returns, without deactivating the
	   method first.  Everything that can still run inside the image must
	   therefore be gone unconditionally: MethodActivated(false) shortcuts
	   out when the method was already inactive, which would leave the
	   connection thread and the reply looper executing in memory that is
	   about to be unmapped (observed as an invalid-opcode crash in
	   input_server). */
	_StopConnectionThread();
	if (fReplyLooper != NULL) {
		fReplyLooper->Lock();
		fReplyLooper->Quit();
		fReplyLooper = NULL;
		fReplyHandler = NULL;
	}
	fReplyMessenger = BMessenger();
}


status_t
RimeMethod::InitCheck()
{
	/* Constructing the add-on must not deploy dictionaries, load Lua or
	   block on the engine service. */
	LogKey("addon InitCheck\n");
	return B_OK;
}


status_t
RimeMethod::MethodActivated(bool active)
{
	if (!active) {
		if (!fActive.exchange(false))
			return B_OK;
		LogKey("HAIKU MethodActivated(false) ts=%lld thread=%ld "
			"methodGen=%llu engineGen=%llu session=%llu\n",
			static_cast<long long>(system_time()),
			static_cast<long>(find_thread(NULL)),
			static_cast<unsigned long long>(fMethodGeneration.load()),
			static_cast<unsigned long long>(fEngineGeneration.load()),
			static_cast<unsigned long long>(fSessionToken.load()));

		_StopConnectionThread();

		const uint64_t generation = fEngineGeneration.load();
		const uint64_t session = fSessionToken.load();
		if (generation != 0 && session != 0) {
			haikurime::EngineClient client(fTransport);
			client.Adopt(generation, true);
			LogKey("sending engine Deactivate because Haiku deactivated "
				"the method ts=%lld\n",
				static_cast<long long>(system_time()));
			client.Deactivate(fMethodGeneration.load(), session, 200000);
		}

		_EnqueueActions(fComposition.Deactivate());
		_ClearHeldKeys();

		if (fReplyLooper != NULL) {
			fReplyLooper->Lock();
			fReplyLooper->Quit();
			fReplyLooper = NULL;
			fReplyHandler = NULL;
		}
		fReplyMessenger = BMessenger();
		fEngineReady = false;
		fEngineGeneration = 0;
		fSessionToken = 0;
		fClientStopped = false;
		fEngineLost = false;
		return B_OK;
	}

	if (fActive.exchange(true))
		return B_OK;
	LogKey("HAIKU MethodActivated(true) ts=%lld thread=%ld "
		"methodGen=%llu\n", static_cast<long long>(system_time()),
		static_cast<long>(find_thread(NULL)),
		static_cast<unsigned long long>(fMethodGeneration.load() + 1));
	/* BInputServerMethod stores the constructor icon, but the Deskbar
	   replicant only updates on an explicit SetIcon message. */
	fIconShowsAscii = false;
	fLastStatus.isAsciiMode = false;
	SetIcon(kRimeIcon);

	fEngineLost = false;
	fClientStopped = false;
	fSessionToken = 0;
	fEngineReady = false;
	fEngineGeneration = 0;
	_LoadKeymap();
	fComposition.EngineReady(0);
	fComposition.Activate();
	fMethodGeneration++;

	fReplyLooper = new(std::nothrow) BLooper("RimeMethodReply");
	if (fReplyLooper == NULL) {
		fActive = false;
		return B_NO_MEMORY;
	}
	fReplyHandler = new(std::nothrow) MethodReplyHandler(this);
	if (fReplyHandler == NULL) {
		delete fReplyLooper;
		fReplyLooper = NULL;
		fActive = false;
		return B_NO_MEMORY;
	}
	fReplyLooper->AddHandler(fReplyHandler);
	fReplyLooper->Run();
	fReplyMessenger = BMessenger(fReplyHandler);

	/* The menu is built after the engine activation succeeds: the schema
	   submenu needs a live engine, and building it before the connection
	   would permanently mark it as done with an empty/partial menu. */
	_StartConnectionThread();
	return B_OK;
}


void
RimeMethod::_StartConnectionThread()
{
	/* Re-activating a method must never replace a joinable std::thread -
	   assigning to it would call std::terminate(). */
	if (fConnectionThread.joinable())
		fConnectionThread.join();
	fStopThread = false;
	try {
		fConnectionThread = std::thread([this] { _ConnectionLoop(); });
	} catch (...) {
		fEngineReady = false;
	}
}


void
RimeMethod::_StopConnectionThread()
{
	fStopThread = true;
	if (fConnectionThread.joinable())
		fConnectionThread.join();
}


void
RimeMethod::_ConnectionLoop()
{
	try {
		int64_t backoff = 1000000;	/* 1 s */
		bool activated = false;
		uint64_t activeGeneration = 0;
		int lastHelloError = -1;
		bool lastHelloReady = false;
		uint64_t lastHelloGeneration = 0;
		while (!fStopThread.load()) {
			if (!fTransport.IsEngineRunning()) {
				status_t status = fTransport.EnsureEngineRunning();
				if (status != B_OK) {
					_PublishEngineState(false, 0);
					backoff *= 2;
					if (backoff > 30000000)
						backoff = 30000000;
					for (int64_t slept = 0;
							slept < backoff && !fStopThread.load();
							slept += 100000) {
						usleep(100000);
					}
					continue;
				}
			}

			haikurime::EngineClient client(fTransport);
			bool ready = false;
			uint64_t generation = 0;
			std::string version;
			haikurime::Error error = client.Hello(&ready, &generation,
				&version, 500000);
			if (static_cast<int>(error) != lastHelloError
				|| ready != lastHelloReady
				|| generation != lastHelloGeneration) {
				LogKey("connection hello error=%d ready=%d gen=%llu "
					"activated=%d activeGen=%llu\n",
					static_cast<int>(error), ready ? 1 : 0,
					static_cast<unsigned long long>(generation),
					activated ? 1 : 0,
					static_cast<unsigned long long>(activeGeneration));
				lastHelloError = static_cast<int>(error);
				lastHelloReady = ready;
				lastHelloGeneration = generation;
			}

			if (error == haikurime::Error::kOk
				|| error == haikurime::Error::kUnavailable) {
				_PublishEngineState(ready, generation);
				backoff = 1000000;
				if (ready) {
					if (!activated || generation != activeGeneration) {
						/* Activate exactly once per engine generation;
						   re-activating every second would destroy the
						   live Rime session (and its composition). */
						uint64_t session = 0;
						error = client.Activate(fMethodGeneration.load(),
							&session, 1000000);
						LogKey("connection activate error=%d session=%llu\n",
							static_cast<int>(error),
							static_cast<unsigned long long>(session));
						if (error == haikurime::Error::kOk) {
							fSessionToken = session;
							activeGeneration = generation;
							activated = true;
							_RegisterFrontend();
							_BuildMenu();
						} else {
							fSessionToken = 0;
							fEngineReady = false;
							activated = false;
						}
					} else {
						uint64_t currentGeneration = 0;
						error = client.Ping(&currentGeneration, 1000000);
						if (error != haikurime::Error::kOk
							|| currentGeneration != activeGeneration) {
							fEngineReady = false;
							fSessionToken = 0;
							activated = false;
						}
					}
				} else {
					fSessionToken = 0;
					activated = false;
				}
			} else {
				_PublishEngineState(false, 0);
				fSessionToken = 0;
				backoff *= 2;
				if (backoff > 30000000)
					backoff = 30000000;
				for (int64_t slept = 0;
						slept < backoff && !fStopThread.load();
						slept += 100000) {
					usleep(100000);
				}
				continue;
			}

			/* Idle poll: detects a dead or restarted service without
			   blocking the key path. */
			for (int i = 0; i < 10 && !fStopThread.load(); i++)
				usleep(100000);
		}
	} catch (...) {
		fEngineReady = false;
		fSessionToken = 0;
	}
}


void
RimeMethod::_PublishEngineState(bool ready, uint64_t generation)
{
	const uint64_t previous = fEngineGeneration.exchange(generation);
	if (previous != 0 && previous != generation)
		fEngineLost = true;
	fEngineReady = ready && generation != 0;
	if (!fEngineReady)
		fEngineLost = true;
}


void
RimeMethod::SelectSchema(const char* schemaId)
{
	if (schemaId == NULL)
		return;
	BMessenger engine(haikurime::haiku::LocalTransport::kEngineSignature);
	if (!engine.IsValid())
		return;
	BMessage message(kMsgEngineSelectSchema);
	if (message.AddString("id", schemaId) == B_OK)
		engine.SendMessage(&message);
}


void
RimeMethod::SetOption(const char* name, bool value)
{
	if (name == NULL)
		return;
	BMessenger engine(haikurime::haiku::LocalTransport::kEngineSignature);
	if (!engine.IsValid())
		return;
	BMessage message(kMsgSetOption);
	if (message.AddString("name", name) == B_OK
		&& message.AddBool("value", value) == B_OK) {
		engine.SendMessage(&message);
	}
}


void
RimeMethod::_UpdateMethodIcon()
{
	bool ascii = fLastStatus.isAsciiMode;
	if (ascii == fIconShowsAscii)
		return;
	fIconShowsAscii = ascii;
	SetIcon(ascii ? kRimeAsciiIcon : kRimeIcon);
}


void
RimeMethod::_BuildMenu()
{
	if (fMenuBuilt)
		return;
	BMenu* menu = new(std::nothrow) BMenu("Rime");
	if (menu == NULL)
		return;
	menu->AddItem(new BMenuItem("中/英",
		new BMessage(kMsgMenuToggleAscii)));
	menu->AddItem(new BMenuItem("简/繁",
		new BMessage(kMsgMenuToggleSimplified)));
	menu->AddItem(new BMenuItem("全角/半角",
		new BMessage(kMsgMenuToggleFullShape)));
	menu->AddItem(new BMenuItem("中文/英文标点",
		new BMessage(kMsgMenuTogglePunctuation)));

	BMenu* schemas = new(std::nothrow) BMenu("方案");
	if (schemas != NULL) {
		BMessenger engine(haikurime::haiku::LocalTransport::kEngineSignature);
		BMessage request(kMsgMenuRequestSchemas);
		BMessage reply;
		if (engine.IsValid()
			&& engine.SendMessage(&request, &reply, 300000) == B_OK) {
			const char* id = NULL;
			const char* name = NULL;
			for (int32 i = 0; reply.FindString("id", i, &id) == B_OK; i++) {
				if (reply.FindString("name", i, &name) != B_OK)
					name = id;
				BMessage* select = new(std::nothrow)
					BMessage(kMsgMenuSelectSchema);
				if (select == NULL)
					continue;
				select->AddString("id", id);
				BMenuItem* item = new(std::nothrow) BMenuItem(name,
					select);
				if (item != NULL)
					schemas->AddItem(item);
				else
					delete select;
			}
		}
		if (fReplyMessenger.IsValid())
			schemas->SetTargetForItems(fReplyMessenger);
		BMenuItem* schemaItem = new(std::nothrow) BMenuItem(schemas);
		if (schemaItem != NULL)
			menu->AddItem(schemaItem);
	}

	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem("Rime 设置…",
		new BMessage(kMsgOpenPreferences)));
	/* _BMethodAddOn_ takes ownership of the menu and deletes it in its
	   destructor. Do not delete it here: doing so creates a dangling
	   fMenu and the double free reported by debug_server. */
	status_t menuStatus = SetMenu(menu, fReplyMessenger);
	fMenuBuilt = menuStatus == B_OK;
	LogKey("menu build status=%d built=%d schemas=%ld\n",
		static_cast<int>(menuStatus), fMenuBuilt ? 1 : 0,
		static_cast<long>(schemas == NULL ? 0 : schemas->CountItems()));
}


void
RimeMethod::_RegisterFrontend()
{
	if (!fReplyMessenger.IsValid())
		return;
	BMessenger engine(haikurime::haiku::LocalTransport::kEngineSignature);
	if (!engine.IsValid())
		return;
	BMessage message(kMsgRegisterFrontend);
	if (message.AddMessenger("frontend", fReplyMessenger) == B_OK)
		engine.SendMessage(&message);
}


void
RimeMethod::SelectCandidate(int32 pageNumber, int32 index)
{
	const uint64_t generation = fEngineGeneration.load();
	const uint64_t session = fSessionToken.load();
	if (generation == 0 || session == 0)
		return;

	haikurime::EngineClient client(fTransport);
	client.Adopt(generation, true);
	haikurime::EngineResult result;
	haikurime::Error error = client.SelectCandidate(
		fMethodGeneration.load(), session, pageNumber, index, &result,
		200000);
	if (error != haikurime::Error::kOk) {
		LogKey("select candidate failed page=%d index=%d error=%d\n",
			static_cast<int>(pageNumber), static_cast<int>(index),
			static_cast<int>(error));
		return;
	}
	std::vector<haikurime::haiku::Action> actions
		= fComposition.ApplyEngineResult(generation, result);
	LogKey("select candidate page=%d index=%d consumed=%d commit=%d "
		"actions=%zu\n", static_cast<int>(pageNumber),
		static_cast<int>(index), result.consumed ? 1 : 0,
		result.hasCommit ? 1 : 0, actions.size());
	if (!_EnqueueActions(actions))
		_AbortTransaction();
}


void
RimeMethod::ClientStopped()
{
	const uint64_t generation = fEngineGeneration.load();
	const uint64_t session = fSessionToken.load();
	if (generation != 0 && session != 0) {
		haikurime::EngineClient client(fTransport);
		client.Adopt(generation, true);
		client.CancelComposition(session, 20000);
	}
	fClientStopped = true;
}


void
RimeMethod::SetLocations(const std::vector<BPoint>& points,
	const std::vector<float>& heights)
{
	if (points.empty() || heights.empty())
		return;
	const uint64_t generation = fEngineGeneration.load();
	if (generation == 0)
		return;

	haikurime::wire::Anchor anchor;
	anchor.x = points[0].x;
	anchor.y = points[0].y;
	anchor.height = heights[0];

	haikurime::EngineClient client(fTransport);
	client.Adopt(generation, true);
	client.SetAnchor(anchor, 20000);

	std::lock_guard<std::mutex> lock(fLocationLock);
	fLastLocations = points;
	fLastHeights = heights;
}


void
RimeMethod::OpenPreferences()
{
	/* The settings window lives in the serialized engine process; the
	   add-on must not open librime or the user database itself. */
	BMessenger engine(haikurime::haiku::LocalTransport::kEngineSignature);
	if (engine.IsValid()) {
		BMessage message('HRps');	/* kMsgShowPreferences */
		engine.SendMessage(&message);
	}
}


haikurime::Error
RimeMethod::_SendKey(const haikurime::KeyEvent& key, uint64_t generation,
	haikurime::EngineResult* result)
{
	haikurime::EngineClient client(fTransport);
	client.Adopt(generation, true);
	return client.ProcessKey(fMethodGeneration.load(), fSessionToken.load(),
		++fSequence, key, result, haikurime::limits::kKeyTimeoutMicros);
}


filter_result
RimeMethod::Filter(BMessage* message, BList* outList)
{
	(void)outList;
	try {
		if (!fActive.load() || message == NULL)
			return B_DISPATCH_MESSAGE;

		/* The STOPPED/LOST flags are posted from the reply looper, but the
		 * composition state belongs to this thread.  Apply them before any
		 * early return (modifiers, key parsing), or a STOPPED that arrives
		 * between two keys of another window stays queued and the stale
		 * composition leaks into the next window. */
		if (fClientStopped.exchange(false)) {
			fComposition.ClientStopped();
			_ClearHeldKeys();
		}
		if (fEngineLost.exchange(false)) {
			_EnqueueActions(fComposition.EngineLost());
			_ClearHeldKeys();
		}

		if (message->what == B_MODIFIERS_CHANGED) {
			int32 modifiers = 0;
			if (message->FindInt32("modifiers", &modifiers) == B_OK)
				_HandleModifierChange(static_cast<uint32_t>(modifiers));
			return B_DISPATCH_MESSAGE;
		}

		bool isKeyDown = true;
		haikurime::haiku::HaikuKeyInput input;
		if (!haikurime::haiku::ParseKeyMessage(*message, &isKeyDown, &input))
			return B_DISPATCH_MESSAGE;
		LogKey("raw key=%u raw=%u mods=0x%x bytes=%zu down=%d\n",
			input.key, input.rawChar, input.modifiers, input.bytes.size(),
			isKeyDown ? 1 : 0);

		if (!fEngineReady.load() || fSessionToken.load() == 0)
			return B_DISPATCH_MESSAGE;

		const uint64_t generation = fEngineGeneration.load();
		if (fComposition.EngineGeneration() != generation)
			fComposition.EngineReady(generation);

		haikurime::haiku::KeyMapping mapping
			= haikurime::haiku::MapKey(input,
				fHasKeymap ? &fKeymap : NULL);
		LogKey("map mapped=%d sym=%u mods=0x%x modifier=%d\n",
			mapping.mapped ? 1 : 0, mapping.event.keycode,
			mapping.event.modifiers, mapping.modifier ? 1 : 0);
		if (!mapping.mapped)
			return B_DISPATCH_MESSAGE;

		/* Modifier keys are never consumed, but Rime still needs to see
		   them: Shift release toggles ascii_mode in the default schema.
		   The event is passed to the application unchanged. */
		if (mapping.modifier) {
			if (mapping.event.keycode == haikurime::keysym::kShiftLeft
				|| mapping.event.keycode == haikurime::keysym::kShiftRight) {
				fRawShiftSeen = true;
				if (fRawShiftSeen)
					return B_DISPATCH_MESSAGE;
			}
			haikurime::EngineResult modifierResult;
			if (_SendKey(mapping.event, generation, &modifierResult)
					== haikurime::Error::kOk) {
				fLastStatus = modifierResult.snapshot.status;
				_UpdateMethodIcon();
			}
			return B_DISPATCH_MESSAGE;
		}

		if (!isKeyDown) {
			/* Keep press/release pairs together for keys we consumed. */
			if (_ReleaseHeldKey(mapping.event.keycode))
				return B_SKIP_MESSAGE;
			return B_DISPATCH_MESSAGE;
		}

		haikurime::EngineResult result;
		haikurime::Error error = _SendKey(mapping.event, generation,
			&result);
		if (error != haikurime::Error::kOk) {
			_HandleEngineFailure(error);
			return B_DISPATCH_MESSAGE;
		}

		fLastStatus = result.snapshot.status;
		_UpdateMethodIcon();
		std::vector<haikurime::haiku::Action> actions
			= fComposition.ApplyEngineResult(generation, result);
		LogKey("result key=%u consumed=%d actions=%zu\n",
			mapping.event.keycode, result.consumed ? 1 : 0,
			actions.size());
		if (!_EnqueueActions(actions)) {
			_AbortTransaction();
			/* The key was consumed by the engine; inserting the raw key
			   now would duplicate or corrupt input. Drop it once. */
			return result.consumed ? B_SKIP_MESSAGE : B_DISPATCH_MESSAGE;
		}

		if (!result.consumed)
			return B_DISPATCH_MESSAGE;

		_TrackHeldKey(mapping.event.keycode);
		return B_SKIP_MESSAGE;
	} catch (...) {
		_AbortTransaction();
		return B_DISPATCH_MESSAGE;
	}
}


void
RimeMethod::_HandleEngineFailure(haikurime::Error error)
{
	if (error == haikurime::Error::kUnavailable)
		fEngineReady = false;

	/* Any failure is ambiguous: the engine may or may not have changed
	   its state. Cancel the visible composition, do not retry the key and
	   let the *original* event through untouched. */
	_EnqueueActions(fComposition.EngineLost());
	_ClearHeldKeys();
	fClientStopped = false;
}


void
RimeMethod::_AbortTransaction()
{
	_EnqueueActions(fComposition.EngineLost());
	_ClearHeldKeys();
}


bool
RimeMethod::_EnqueueActions(
	const std::vector<haikurime::haiku::Action>& actions)
{
	for (size_t i = 0; i < actions.size(); i++) {
		const haikurime::haiku::Action& action = actions[i];
		BMessage* message = NULL;
		switch (action.type) {
			case haikurime::haiku::ActionType::kStarted:
				message = haikurime::haiku::CreateStarted(fReplyMessenger,
					action.inlineOnly);
				break;
			case haikurime::haiku::ActionType::kChanged:
				message = haikurime::haiku::CreateChanged(action);
				break;
			case haikurime::haiku::ActionType::kStopped:
				message = haikurime::haiku::CreateStopped(action.inlineOnly);
				break;
		}
		if (message == NULL) {
			debug_printf("Rime: could not build action %d\n",
				static_cast<int>(action.type));
			return false;
		}
		if (EnqueueMessage(message) != B_OK) {
			LogKey("enqueue failed action=%d\n",
				static_cast<int>(action.type));
			delete message;
			return false;
		}

		if (action.type == haikurime::haiku::ActionType::kStopped) {
			/* Commit/cancel must take the engine candidate window down even if
			   a snapshot message was lost or reordered. */
			const uint64_t generation = fEngineGeneration.load();
			const uint64_t session = fSessionToken.load();
			if (generation != 0 && session != 0) {
				haikurime::EngineClient client(fTransport);
				client.Adopt(generation, true);
				client.CancelComposition(session, 20000);
			}
		}

		if (action.type == haikurime::haiku::ActionType::kStarted
			|| action.type == haikurime::haiku::ActionType::kChanged) {
			/* Ask the client for the caret positions of the inline text so
			   the engine-owned candidate window can follow it. */
			BMessage* request = haikurime::haiku::CreateLocationRequest();
			if (request != NULL && EnqueueMessage(request) != B_OK)
				delete request;
		}
	}
	return true;
}


void
RimeMethod::_TrackHeldKey(uint32_t keysym)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		if (fHeldKeys[i] == keysym) {
			if (fHeldCounts[i] < 255)
				fHeldCounts[i]++;
			return;
		}
		if (fHeldKeys[i] == 0) {
			fHeldKeys[i] = keysym;
			fHeldCounts[i] = 1;
			return;
		}
	}
}


bool
RimeMethod::_ReleaseHeldKey(uint32_t keysym)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		if (fHeldKeys[i] != keysym)
			continue;
		if (fHeldCounts[i] > 1) {
			fHeldCounts[i]--;
			return true;
		}
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
		return true;
	}
	return false;
}


void
RimeMethod::_HandleModifierChange(uint32_t modifiers)
{
	const uint32_t shiftBit = B_SHIFT_KEY;
	const bool wasDown = (fLastModifiers & shiftBit) != 0;
	const bool isDown = (modifiers & shiftBit) != 0;
	fLastModifiers = modifiers;
	if (wasDown == isDown)
		return;

	/* Haiku delivers lone modifier keys as B_MODIFIERS_CHANGED to methods on
	   this system; Rime's ascii_composer needs the actual Shift press and
	   release to toggle ascii_mode. Never consume the original message. */
	const uint64_t generation = fEngineGeneration.load();
	if (generation == 0 || fSessionToken.load() == 0)
		return;

	bool right = false;
	const uint8* states = NULL;
	ssize_t stateSize = 0;
	/* The caller's message is not available here; use left by default.
	   Right Shift is still recognized when a raw key event arrives. */
	(void)states;
	(void)stateSize;

	haikurime::KeyEvent event;
	event.keycode = right ? haikurime::keysym::kShiftRight
		: haikurime::keysym::kShiftLeft;
	event.released = !isDown;
	event.modifiers = haikurime::kRimeShiftMask;
	if (!isDown)
		event.modifiers |= haikurime::kRimeReleaseMask;

	haikurime::EngineResult ignored;
	haikurime::Error error = _SendKey(event, generation, &ignored);
	LogKey("modifier shift %s -> %d\n", isDown ? "down" : "up",
		static_cast<int>(error));
}


void
RimeMethod::_LoadKeymap()
{
	key_map* map = NULL;
	char* buffer = NULL;
	get_key_map(&map, &buffer);
	if (map == NULL) {
		fHasKeymap = false;
		return;
	}
	fKeymap.leftShift = map->left_shift_key;
	fKeymap.rightShift = map->right_shift_key;
	fKeymap.leftControl = map->left_control_key;
	fKeymap.rightControl = map->right_control_key;
	fKeymap.leftOption = map->left_option_key;
	fKeymap.rightOption = map->right_option_key;
	fKeymap.leftCommand = map->left_command_key;
	fKeymap.rightCommand = map->right_command_key;
	fKeymap.capsLock = map->caps_key;
	fKeymap.numLock = map->num_key;
	fKeymap.scrollLock = map->scroll_key;
	fHasKeymap = true;
	free(map);
	free(buffer);
}


void
RimeMethod::_ClearHeldKeys()
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
	}
	LogKey("addon constructed name=%s\n", HAIKURIME_METHOD_NAME);
}


} // namespace


extern "C" BInputServerMethod*
instantiate_input_method()
{
	try {
		return new(std::nothrow) RimeMethod();
	} catch (...) {
		return NULL;
	}
}
