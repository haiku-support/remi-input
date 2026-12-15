/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifdef HAIKURIME_HAVE_RIME

#include "RimeAdapter.h"

#include <cstdlib>
#include <cstring>

#include <OS.h>
#include <unistd.h>

#include <rime_api.h>

#include "../common/Utf8.h"


namespace haikurime {


struct RimeAdapter::Api {
	RimeApi*	api = NULL;
	RimeTraits	traits = {};
};


namespace {


void
CopyString(const char* source, std::string& target, size_t maxBytes)
{
	if (source == NULL) {
		target.clear();
		return;
	}
	const size_t length = strnlen(source, maxBytes + 1);
	if (length > maxBytes) {
		utf8::Truncate(std::string(source, maxBytes + 1), maxBytes, target);
		return;
	}
	target.assign(source, length);
}


} // namespace


RimeAdapter::RimeAdapter(const RimePaths& paths)
	:
	fApi(new Api()),
	fPaths(paths),
	fInitialized(false),
	fReady(false),
	fGeneration(static_cast<uint64_t>(system_time())
		^ (static_cast<uint64_t>(getpid()) << 32)),
	fSessionId(0),
	fSessionToken(0),
	fNextSessionToken(1)
{
}


RimeAdapter::~RimeAdapter()
{
	Shutdown();
	delete fApi;
}


Error
RimeAdapter::Initialize(std::string* version)
{
	if (fApi == NULL)
		return Error::kIoError;
	if (fInitialized)
		return Error::kOk;

	fApi->api = rime_get_api();
	RimeApi* api = fApi->api;
	if (api == NULL
		|| !RIME_API_AVAILABLE(api, setup)
		|| !RIME_API_AVAILABLE(api, initialize)
		|| !RIME_API_AVAILABLE(api, finalize)
		|| !RIME_API_AVAILABLE(api, create_session)
		|| !RIME_API_AVAILABLE(api, destroy_session)
		|| !RIME_API_AVAILABLE(api, process_key)
		|| !RIME_API_AVAILABLE(api, get_commit)
		|| !RIME_API_AVAILABLE(api, free_commit)
		|| !RIME_API_AVAILABLE(api, get_context)
		|| !RIME_API_AVAILABLE(api, free_context)
		|| !RIME_API_AVAILABLE(api, get_status)
		|| !RIME_API_AVAILABLE(api, free_status)) {
		fLastError = "librime API is missing required functions";
		return Error::kUnavailable;
	}

	RIME_STRUCT_INIT(RimeTraits, fApi->traits);
	fApi->traits.shared_data_dir = fPaths.sharedDataDir.c_str();
	fApi->traits.user_data_dir = fPaths.userDataDir.c_str();
	fApi->traits.log_dir = fPaths.logDir.c_str();
	fApi->traits.prebuilt_data_dir = fPaths.prebuiltDataDir.c_str();
	fApi->traits.staging_dir = fPaths.stagingDir.c_str();
	fApi->traits.distribution_name = fPaths.distributionName.c_str();
	fApi->traits.distribution_code_name = fPaths.distributionCodeName.c_str();
	fApi->traits.distribution_version = fPaths.distributionVersion.c_str();
	fApi->traits.app_name = fPaths.appName.c_str();

	api->setup(&fApi->traits);
	api->initialize(&fApi->traits);
	fInitialized = true;
	fGeneration++;
	fReady = true;
	if (version != NULL) {
#ifdef RIME_VERSION
		*version = RIME_VERSION;
#else
		*version = "librime";
#endif
	}
	return Error::kOk;
}


Error
RimeAdapter::Shutdown()
{
	if (fApi == NULL || fApi->api == NULL)
		return Error::kOk;
	RimeApi* api = fApi->api;
	if (fSessionId != 0) {
		api->destroy_session(fSessionId);
		fSessionId = 0;
		fSessionToken = 0;
	}
	if (fInitialized) {
		api->finalize();
		fInitialized = false;
	}
	fReady = false;
	return Error::kOk;
}


Error
RimeAdapter::CreateSession(uint64_t* sessionToken)
{
	if (!fInitialized || fApi->api == NULL || sessionToken == NULL)
		return Error::kUnavailable;

	RimeApi* api = fApi->api;
	if (fSessionId != 0)
		api->destroy_session(fSessionId);

	fSessionId = api->create_session();
	if (fSessionId == 0) {
		fLastError = "create_session failed";
		return Error::kEngineError;
	}
	/* A fresh librime session has no schema selected; without one every
	   key is passed through. The engine service does not yet expose schema
	   management, so use the configured development default. */
	const char* schema = getenv("HAIKURIME_SCHEMA");
	if (schema == NULL || schema[0] == '\0')
		schema = "rime_ice";
	if (RIME_API_AVAILABLE(api, select_schema)
		&& !api->select_schema(fSessionId, schema)) {
		fLastError = "select_schema failed for the default schema";
		api->destroy_session(fSessionId);
		fSessionId = 0;
		return Error::kEngineError;
	}

	/* luna_pinyin starts in traditional Chinese (zh_hant). The default
	   build requests simplified output; this is a session option so it
	   can later become a user setting. */
	if (RIME_API_AVAILABLE(api, set_option)) {
		api->set_option(fSessionId, "zh_hant", False);
		api->set_option(fSessionId, "zh_hans", True);
		api->set_option(fSessionId, "simplification", True);
		/* A newly created session must start in Chinese mode.  On a cold
		   boot the engine can otherwise retain an ASCII option state from
		   initialization; until the user switched away and back it looked
		   like the IME only typed English. */
		api->set_option(fSessionId, "ascii_mode", False);
	}

	fSessionToken = fNextSessionToken++;
	*sessionToken = fSessionToken;
	return Error::kOk;
}


Error
RimeAdapter::DestroySession(uint64_t sessionToken)
{
	if (fSessionId == 0)
		return Error::kOk;
	if (sessionToken != fSessionToken)
		return Error::kStale;
	fApi->api->destroy_session(fSessionId);
	fSessionId = 0;
	fSessionToken = 0;
	return Error::kOk;
}


Error
RimeAdapter::ProcessKey(uint64_t sessionToken, uint32_t sequence,
	const KeyEvent& key, EngineResult* result)
{
	(void)sequence;
	if (result == NULL)
		return Error::kInvalidArgument;
	if (!fReady || fSessionId == 0)
		return Error::kUnavailable;
	if (sessionToken != fSessionToken)
		return Error::kStale;

	RimeApi* api = fApi->api;
	result->consumed = api->process_key(fSessionId, key.keycode,
		key.modifiers) != 0;

	return _CaptureResult(result);
}


Error
RimeAdapter::_CaptureResult(EngineResult* result)
{
	RimeApi* api = fApi->api;
	RIME_STRUCT(RimeCommit, commit);
	if (api->get_commit(fSessionId, &commit)) {
		if (commit.text != NULL && commit.text[0] != '\0') {
			result->commit.assign(commit.text, strnlen(commit.text,
				limits::kMaxCommitBytes + 1));
			result->hasCommit = !result->commit.empty();
		}
		api->free_commit(&commit);
	}

	RIME_STRUCT(RimeContext, context);
	if (api->get_context(fSessionId, &context)) {
		Composition& composition = result->snapshot.composition;
		if (context.composition.preedit != NULL) {
			CopyString(context.composition.preedit, composition.preedit,
				limits::kMaxPreeditBytes);
			composition.cursorByte = context.composition.cursor_pos;
			composition.selectionStartByte
				= context.composition.sel_start;
			composition.selectionEndByte = context.composition.sel_end;
		}

		Menu& menu = result->snapshot.menu;
		menu.pageSize = context.menu.page_size;
		menu.pageNumber = context.menu.page_no;
		menu.isLastPage = context.menu.is_last_page != 0;
		menu.highlighted = context.menu.highlighted_candidate_index;
		if (context.menu.select_keys != NULL)
			CopyString(context.menu.select_keys, menu.selectKeys,
				limits::kMaxSelectKeysBytes);
		if (context.menu.num_candidates > 0
			&& context.menu.candidates != NULL) {
			const int32_t count = context.menu.num_candidates <
				static_cast<int32_t>(limits::kMaxCandidates)
				? context.menu.num_candidates
				: static_cast<int32_t>(limits::kMaxCandidates);
			menu.candidates.reserve(count);
			for (int32_t i = 0; i < count; i++) {
				Candidate candidate;
				CopyString(context.menu.candidates[i].text,
					candidate.text, limits::kMaxCandidateBytes);
				CopyString(context.menu.candidates[i].comment,
					candidate.comment,
					limits::kMaxCandidateCommentBytes);
				if (context.select_labels != NULL
					&& context.select_labels[i] != NULL) {
					CopyString(context.select_labels[i], candidate.label, 64);
				} else if (i < static_cast<int32_t>(
						menu.selectKeys.size())) {
					candidate.label.assign(1, menu.selectKeys[i]);
				} else {
					candidate.label = std::to_string(i + 1);
				}
				menu.candidates.push_back(candidate);
			}
		}
		api->free_context(&context);
	}

	RIME_STRUCT(RimeStatus, status);
	if (api->get_status(fSessionId, &status)) {
		SchemaStatus& schema = result->snapshot.status;
		CopyString(status.schema_id, schema.schemaId,
			limits::kMaxSchemaIdBytes);
		CopyString(status.schema_name, schema.schemaName,
			limits::kMaxSchemaNameBytes);
		schema.isDisabled = status.is_disabled != 0;
		schema.isComposing = status.is_composing != 0;
		schema.isAsciiMode = status.is_ascii_mode != 0;
		schema.isFullShape = status.is_full_shape != 0;
		schema.isSimplified = status.is_simplified != 0;
		schema.isTraditional = status.is_traditional != 0;
		schema.isAsciiPunctuation = status.is_ascii_punct != 0;
		api->free_status(&status);
	}

	if (!utf8::IsValid(result->commit)
		|| result->commit.size() > limits::kMaxCommitBytes) {
		result->hasCommit = false;
		result->commit.clear();
		return Error::kEngineError;
	}
	return Error::kOk;
}


Error
RimeAdapter::SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
	int32_t index, EngineResult* result)
{
	if (result == NULL)
		return Error::kInvalidArgument;
	if (!fReady || fSessionId == 0 || fApi == NULL || fApi->api == NULL)
		return Error::kUnavailable;
	if (sessionToken != fSessionToken)
		return Error::kStale;
	RimeApi* api = fApi->api;
	if (!RIME_API_AVAILABLE(api, select_candidate_on_current_page))
		return Error::kUnavailable;

	RIME_STRUCT(RimeContext, context);
	int32_t currentPage = -1;
	if (api->get_context(fSessionId, &context)) {
		currentPage = context.menu.page_no;
		api->free_context(&context);
	}
	if (currentPage < 0 || currentPage != pageNumber)
		return Error::kStale;
	if (index < 0 || !api->select_candidate_on_current_page(fSessionId,
			static_cast<size_t>(index))) {
		return Error::kInvalidArgument;
	}

	result->consumed = true;
	return _CaptureResult(result);
}


Error
RimeAdapter::ClearComposition(uint64_t sessionToken)
{
	if (fApi == NULL || fApi->api == NULL || fSessionId == 0)
		return Error::kUnavailable;
	if (sessionToken != fSessionToken)
		return Error::kStale;
	RimeApi* api = fApi->api;
	if (!RIME_API_AVAILABLE(api, clear_composition))
		return Error::kUnavailable;
	api->clear_composition(fSessionId);
	return Error::kOk;
}


Error
RimeAdapter::SetOption(const std::string& name, bool value)
{
	if (fApi == NULL || fApi->api == NULL || fSessionId == 0)
		return Error::kUnavailable;
	if (!RIME_API_AVAILABLE(fApi->api, set_option))
		return Error::kUnavailable;
	fApi->api->set_option(fSessionId, name.c_str(), value);
	return Error::kOk;
}


Error
RimeAdapter::GetSchemaList(std::vector<SchemaInfo>* schemas)
{
	if (schemas == NULL)
		return Error::kInvalidArgument;
	if (fApi == NULL || fApi->api == NULL)
		return Error::kUnavailable;
	RimeApi* api = fApi->api;
	if (!RIME_API_AVAILABLE(api, get_schema_list)
		|| !RIME_API_AVAILABLE(api, free_schema_list))
		return Error::kUnavailable;

	RimeSchemaList list = {};
	if (!api->get_schema_list(&list))
		return Error::kEngineError;
	schemas->clear();
	for (size_t i = 0; i < list.size; i++) {
		SchemaInfo info;
		if (list.list[i].schema_id != NULL)
			info.id = list.list[i].schema_id;
		if (list.list[i].name != NULL)
			info.name = list.list[i].name;
		if (!info.id.empty())
			schemas->push_back(info);
	}
	api->free_schema_list(&list);
	return Error::kOk;
}


Error
RimeAdapter::SelectSchema(const std::string& schemaId)
{
	if (fApi == NULL || fApi->api == NULL || fSessionId == 0)
		return Error::kUnavailable;
	RimeApi* api = fApi->api;
	if (!RIME_API_AVAILABLE(api, select_schema))
		return Error::kUnavailable;
	if (!api->select_schema(fSessionId, schemaId.c_str())) {
		fLastError = "select_schema failed";
		return Error::kEngineError;
	}
	return Error::kOk;
}


Error
RimeAdapter::Deploy(bool fullCheck)
{
	if (fApi == NULL || fApi->api == NULL)
		return Error::kUnavailable;
	RimeApi* api = fApi->api;
	if (!RIME_API_AVAILABLE(api, start_maintenance)
		|| !RIME_API_AVAILABLE(api, join_maintenance_thread)) {
		return Error::kUnavailable;
	}
	if (fSessionId != 0) {
		DestroySession(fSessionToken);
		fGeneration++;
	}
	if (!api->start_maintenance(fullCheck))
		return Error::kEngineError;
	api->join_maintenance_thread();
	return Error::kOk;
}


Error
RimeAdapter::SyncUserData()
{
	if (fApi == NULL || fApi->api == NULL
		|| !RIME_API_AVAILABLE(fApi->api, sync_user_data)) {
		return Error::kUnavailable;
	}
	if (fSessionId != 0) {
		DestroySession(fSessionToken);
		fGeneration++;
	}
	return fApi->api->sync_user_data()
		? Error::kOk : Error::kEngineError;
}


} // namespace haikurime


#endif // HAIKURIME_HAVE_RIME
