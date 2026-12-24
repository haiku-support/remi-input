/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Visual smoke test for the candidate window (development only).
 */
#include <Application.h>
#include <Messenger.h>
#include <OS.h>
#include <Screen.h>
#include <TextView.h>
#include <Window.h>

#include <cstdio>
#include <cstdlib>

#include "../src/common/Types.h"
#include "../src/ui/CandidateWindow.h"


using namespace haikurime;


int
main(int argc, char** argv)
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

	/* Optional: candidate_test <x> <y> <lineHeight> places the panel at an
	   explicit caret, which lets the placement be checked visually without
	   driving a real input session. */
	if (argc >= 4) {
		const BPoint anchor(atof(argv[1]), atof(argv[2]));
		const float lineHeight = atof(argv[3]);
		CandidateWindow::PostAnchor(target, anchor, lineHeight);
		fprintf(stderr, "candidate_test: anchor %.1f,%.1f height %.1f\n",
			anchor.x, anchor.y, lineHeight);
	}

	CandidateWindow::PostSnapshot(target, snapshot);
	fprintf(stderr, "candidate_test: snapshot posted, window should be visible\n");

	/* Reproduce the real stacking: input_server creates the pre-edit line
	   (BottomlineWindow) for a non-IME-aware view after the engine process
	   already owns its candidate window.  Passing "bottomline" creates the
	   same floating window at the same place, so an overlap shows up as an
	   occluded candidate row. */
	BWindow* bottomline = NULL;
	if (argc >= 5 && strcmp(argv[4], "bottomline") == 0) {
		BScreen screen;
		BRect screenFrame = screen.Frame();
		const float height = 16.0f;
		const float top = screenFrame.top + screenFrame.Height() * 2.0f / 3.0f
			- height / 2.0f;
		BRect frame(screenFrame.left + 100.0f, top,
			screenFrame.left + 449.0f, top + height - 1.0f);
		bottomline = new BWindow(frame, "bottomline", B_NO_BORDER_WINDOW_LOOK,
			B_FLOATING_ALL_WINDOW_FEEL,
			B_NOT_RESIZABLE | B_NOT_CLOSABLE | B_NOT_ZOOMABLE
				| B_NOT_MINIMIZABLE | B_AVOID_FOCUS | B_WILL_ACCEPT_FIRST_CLICK,
			B_ALL_WORKSPACES);
		BRect textRect(frame);
		textRect.OffsetTo(B_ORIGIN);
		textRect.InsetBy(2, 2);
		BTextView* text = new BTextView(textRect, "preedit", textRect,
			be_plain_font, NULL, B_FOLLOW_ALL, B_WILL_DRAW);
		text->SetText("ni hao");
		bottomline->AddChild(text);
		bottomline->Run();
		bottomline->Show();
		fprintf(stderr, "candidate_test: bottomline shown at %.0f,%.0f\n",
			frame.left, frame.top);
	}

	snooze(8000000);
	if (bottomline != NULL)
		bottomline->Quit();

	window->Lock();
	window->Quit();
	return 0;
}
