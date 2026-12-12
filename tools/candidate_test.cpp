/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Visual smoke test for the candidate window (development only).
 */
#include <Application.h>
#include <Messenger.h>
#include <OS.h>

#include <cstdio>

#include "../src/common/Types.h"
#include "../src/ui/CandidateWindow.h"


using namespace haikurime;


int
main()
{
	BApplication application("application/x-vnd.HaikuRime-candidate-test");
	CandidateWindow* window = new CandidateWindow();
	BMessenger target(window);

	Snapshot snapshot;
	snapshot.composition.preedit = "ni hao";
	snapshot.composition.cursorByte = 6;
	snapshot.status.schemaId = "luna_pinyin";
	snapshot.status.schemaName = "Luna Pinyin";
	snapshot.status.isComposing = true;
	snapshot.menu.pageSize = 5;
	snapshot.menu.pageNumber = 0;
	snapshot.menu.isLastPage = false;
	snapshot.menu.highlighted = 0;
	snapshot.menu.selectKeys = "12345";
	const char* texts[] = { "你好", "尼好", "呢", "泥", "拟" };
	const char* comments[] = { "ni hao", "ni hao", "ne", "ni", "ni" };
	for (int i = 0; i < 5; i++) {
		Candidate candidate;
		candidate.text = texts[i];
		candidate.comment = comments[i];
		candidate.label = std::to_string(i + 1);
		snapshot.menu.candidates.push_back(candidate);
	}

	CandidateWindow::PostSnapshot(target, snapshot);
	fprintf(stderr, "candidate_test: snapshot posted, window should be visible\n");
	snooze(8000000);

	window->Lock();
	window->Quit();
	return 0;
}
