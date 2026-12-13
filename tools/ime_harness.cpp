/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Minimal native client used to exercise the real input_server path:
 * one BTextView, input-method event logging and text-change logging.
 * Development/test only.
 */
#include <Application.h>
#include <Input.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <Messenger.h>
#include <OS.h>
#include <Roster.h>
#include <TextView.h>
#include <Window.h>

#include <cstdio>
#include <cstdlib>


static void
LogMessage(const char* where, const BMessage* message)
{
	if (message == NULL)
		return;
	int32 opcode = -1;
	message->FindInt32("be:opcode", &opcode);
	if (opcode < 0)
		return;
	const char* text = message->GetString("be:string", "");
	int32 start = -1, end = -1;
	message->FindInt32("be:selection", 0, &start);
	message->FindInt32("be:selection", 1, &end);
	bool confirmed = false;
	message->FindBool("be:confirmed", &confirmed);
	fprintf(stderr, "harness: %s opcode=%d string=\"%s\" sel=%d,%d confirmed=%d\n",
		where, static_cast<int>(opcode), text, static_cast<int>(start),
		static_cast<int>(end), confirmed ? 1 : 0);
}


class LoggingTextView : public BTextView {
public:
	LoggingTextView(const char* name)
		:
		BTextView(name)
	{
	}

	virtual void MessageReceived(BMessage* message)
	{
		LogMessage("view", message);
		BTextView::MessageReceived(message);
	}

	virtual void InsertText(const char* text, int32 length, int32 offset,
		const text_run_array* runs)
	{
		BTextView::InsertText(text, length, offset, runs);
		fprintf(stderr, "harness: inserted \"%.*s\" at %d\n",
			static_cast<int>(length), text, static_cast<int>(offset));
	}

	virtual void DeleteText(int32 start, int32 finish)
	{
		BTextView::DeleteText(start, finish);
		fprintf(stderr, "harness: deleted %d..%d\n",
			static_cast<int>(start), static_cast<int>(finish));
	}
};


class HarnessWindow : public BWindow {
public:
	HarnessWindow()
		:
		BWindow(BRect(160, 160, 760, 460), "HaikuRime harness",
			B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE)
	{
		fTextView = new LoggingTextView("text");
		fTextView->SetTextRect(BRect(8, 8, 584, 284));
		fTextView->MakeFocus(true);
		const char* noIme = getenv("HARNESS_NO_IME");
		if (noIme != NULL && noIme[0] != '\0')
			fTextView->SetFlags(fTextView->Flags() & ~B_INPUT_METHOD_AWARE);
		BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
			.Add(fTextView)
			.End();
	}

	virtual void MessageReceived(BMessage* message)
	{
		LogMessage("window", message);
		BWindow::MessageReceived(message);
	}

private:
	LoggingTextView* fTextView;
};


static void
SendKey(char character, bool down)
{
	BMessenger target("application/x-vnd.Be-input_server");
	BMessage message(down ? B_KEY_DOWN : B_KEY_UP);
	message.AddInt64("when", system_time());
	message.AddInt32("key", 0x04 + (character >= 'a' && character <= 'z'
		? character - 'a' : 0));
	message.AddInt32("modifiers", 0);
	uint8 states[16] = {};
	message.AddData("states", B_UINT8_TYPE, states, sizeof(states));
	char bytes[2] = { character, 0 };
	if (down) {
		message.AddInt8("byte", static_cast<int8>(character));
		message.AddData("bytes", B_STRING_TYPE, bytes, sizeof(bytes));
		message.AddInt32("raw_char", static_cast<uint32>(
			static_cast<uint8>(character) & 0x7f));
	}
	target.SendMessage(&message);
	snooze(50000);
}


static HarnessWindow* gWindow = NULL;


static int32
InjectThread(void*)
{
	snooze(1000000);
	if (gWindow != NULL) {
		be_roster->ActivateApp(be_app->Team());
		gWindow->Activate(true);
		gWindow->Lock();
		gWindow->ChildAt(0)->MakeFocus(true);
		gWindow->Unlock();
	}
	snooze(2000000);
	const char* configured = getenv("HARNESS_AUTOINJECT_TEXT");
	const char* text = configured != NULL && configured[0] != '\0'
		? configured : "nihao";
	for (const char* p = text; *p != '\0'; p++) {
		SendKey(*p, true);
		SendKey(*p, false);
	}
	fprintf(stderr, "harness: injected %s\n", text);
	if (getenv("HARNESS_AUTOINJECT_HOLD") != NULL) {
		fprintf(stderr, "harness: holding composition\n");
		for (int i = 0; i < 30; i++)
			snooze(1000000);
		return 0;
	}
	snooze(2000000);
	SendKey(' ', true);
	SendKey(' ', false);
	fprintf(stderr, "harness: injected space\n");
	return 0;
}


int
main()
{
	BApplication application("application/x-vnd.HaikuRime-harness");
	HarnessWindow* window = new HarnessWindow();
	gWindow = window;
	window->Show();
	fprintf(stderr, "harness: ready\n");
	snooze(2000000);
	window->Activate(true);
	window->Lock();
	window->ChildAt(0)->MakeFocus(true);
	window->Unlock();
	if (getenv("HARNESS_AUTOINJECT") != NULL) {
		thread_id thread = spawn_thread(InjectThread, "inject",
			B_NORMAL_PRIORITY, NULL);
		resume_thread(thread);
	}
	application.Run();
	return 0;
}
