/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "FakeEngine.h"

#include "../common/Utf8.h"
#include "../common/Keysyms.h"


namespace haikurime {


FakeEngine::FakeEngine(uint64_t generation)
	:
	fReady(false),
	fGeneration(generation),
	fSessionToken(0),
	fNextSessionToken(1)
{
}


Error
FakeEngine::Initialize(std::string* version)
{
	fReady = true;
	if (version != NULL)
		*version = "fake-1";
	return Error::kOk;
}


Error
FakeEngine::Shutdown()
{
	fReady = false;
	fSessionToken = 0;
	fPreedit.clear();
	return Error::kOk;
}


Error
FakeEngine::CreateSession(uint64_t* sessionToken)
{
	if (!fReady || sessionToken == NULL)
		return Error::kUnavailable;
	fSessionToken = fNextSessionToken++;
	*sessionToken = fSessionToken;
	return Error::kOk;
}


Error
FakeEngine::DestroySession(uint64_t sessionToken)
{
	if (fSessionToken != 0 && sessionToken != fSessionToken)
		return Error::kStale;
	fSessionToken = 0;
	fPreedit.clear();
	return Error::kOk;
}


Snapshot
FakeEngine::_MakeSnapshot() const
{
	Snapshot snapshot;
	snapshot.composition.preedit = fPreedit;
	snapshot.composition.cursorByte
		= static_cast<int32_t>(fPreedit.size());
	snapshot.composition.selectionStartByte = 0;
	snapshot.composition.selectionEndByte = 0;

	snapshot.status.schemaId = "fake";
	snapshot.status.schemaName = "Fake";
	snapshot.status.isComposing = !fPreedit.empty();
	snapshot.status.isAsciiMode = fAsciiMode;

	if (!fPreedit.empty()) {
		snapshot.menu.pageSize = 2;
		snapshot.menu.pageNumber = 0;
		snapshot.menu.isLastPage = true;
		snapshot.menu.highlighted = 0;
		snapshot.menu.selectKeys = "12";
		Candidate first;
		first.text = "\xe7\x94\xb2";		/* 甲 */
		first.label = "1";
		first.comment = fPreedit;
		Candidate second;
		second.text = "\xe4\xb9\x99";		/* 乙 */
		second.label = "2";
		second.comment = fPreedit;
		snapshot.menu.candidates.push_back(first);
		snapshot.menu.candidates.push_back(second);
	}
	return snapshot;
}


Error
FakeEngine::ClearComposition(uint64_t sessionToken)
{
	if (fSessionToken == 0 || sessionToken != fSessionToken)
		return Error::kStale;
	fPreedit.clear();
	return Error::kOk;
}


Error
FakeEngine::SetOption(const std::string& name, bool value)
{
	if (fSessionToken == 0)
		return Error::kUnavailable;
	if (name == "ascii_mode")
		fAsciiMode = value;
	return Error::kOk;
}


Error
FakeEngine::ProcessKey(uint64_t sessionToken, uint32_t sequence,
	const KeyEvent& key, EngineResult* result)
{
	(void)sequence;
	if (result == NULL)
		return Error::kInvalidArgument;
	if (!fReady)
		return Error::kUnavailable;
	if (fSessionToken == 0 || sessionToken != fSessionToken)
		return Error::kStale;
	if (key.released)
		return Error::kOk;

	result->consumed = false;
	result->hasCommit = false;
	result->commit.clear();

	if (key.keycode >= 0x61 && key.keycode <= 0x7a) {
		if (fPreedit.size() < 64)
			fPreedit.push_back(static_cast<char>(key.keycode));
		result->consumed = true;
	} else if (key.keycode == keysym::kBackSpace) {
		if (!fPreedit.empty()) {
			const size_t offset = utf8::ByteOffsetFromCharIndex(fPreedit,
				utf8::CharCount(fPreedit) - 1);
			fPreedit.erase(offset);
			result->consumed = true;
		}
	} else if (key.keycode == keysym::kEscape) {
		if (!fPreedit.empty()) {
			fPreedit.clear();
			result->consumed = true;
		}
	} else if (key.keycode == 0x20) {
		if (!fPreedit.empty()) {
			result->hasCommit = true;
			result->commit = fPreedit;
			fPreedit.clear();
			result->consumed = true;
		}
	} else if (key.keycode >= 0x31 && key.keycode <= 0x39) {
		if (!fPreedit.empty()) {
			result->hasCommit = true;
			result->commit = fPreedit;
			result->commit.push_back('[');
			result->commit.push_back(static_cast<char>(key.keycode));
			result->commit.push_back(']');
			fPreedit.clear();
			result->consumed = true;
		}
	}

	result->snapshot = _MakeSnapshot();
	return Error::kOk;
}


Error
FakeEngine::GetSchemaList(std::vector<SchemaInfo>* schemas)
{
	if (schemas == NULL)
		return Error::kInvalidArgument;
	schemas->clear();
	schemas->push_back(SchemaInfo{"luna_pinyin", "Luna Pinyin"});
	return Error::kOk;
}


Error
FakeEngine::SelectSchema(const std::string& schemaId)
{
	return schemaId == "luna_pinyin" ? Error::kOk : Error::kInvalidArgument;
}


Error
FakeEngine::SelectCandidate(uint64_t sessionToken, int32_t pageNumber,
	int32_t index, EngineResult* result)
{
	if (result == NULL)
		return Error::kInvalidArgument;
	if (!fReady)
		return Error::kUnavailable;
	if (fSessionToken == 0 || sessionToken != fSessionToken
		|| pageNumber != 0)
		return Error::kStale;
	if (fPreedit.empty() || index < 0 || index > 1)
		return Error::kInvalidArgument;

	result->consumed = true;
	result->hasCommit = true;
	result->commit = index == 0
		? "\xe7\x94\xb2" : "\xe4\xb9\x99";
	fPreedit.clear();
	result->snapshot = _MakeSnapshot();
	return Error::kOk;
}


} // namespace haikurime
