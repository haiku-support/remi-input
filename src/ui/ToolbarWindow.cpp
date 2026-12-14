/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "ToolbarWindow.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Message.h>
#include <Screen.h>

#include <new>


namespace haikurime {


const uint32 kMsgToolbarStatus = 'RTst';
const uint32 kMsgToolbarToggleAscii = 'RTaa';
const uint32 kMsgToolbarToggleSimplified = 'RTss';
const uint32 kMsgToolbarRequestSchemas = 'RTsl';
const uint32 kMsgToolbarSchemaList = 'RTsr';
const uint32 kMsgToolbarSelectSchema = 'RTsc';


ToolbarWindow::ToolbarWindow(const BMessenger& engine)
	:
	BWindow(BRect(0, 0, 400, 30), "Rime", B_NO_BORDER_WINDOW_LOOK,
		B_FLOATING_ALL_WINDOW_FEEL,
		B_AVOID_FOCUS | B_NOT_CLOSABLE | B_NOT_MINIMIZABLE
			| B_NOT_RESIZABLE | B_WILL_ACCEPT_FIRST_CLICK),
	fEngine(engine),
	fMode(NULL),
	fSchema(NULL),
	fStatus()
{
	fMode = new(std::nothrow) BStringView("mode", "Rime 中");
	BButton* ascii = new(std::nothrow) BButton("中/英",
		"中/英", new BMessage(kMsgToolbarToggleAscii));
	BButton* simplified = new(std::nothrow) BButton("简/繁",
		"简/繁", new BMessage(kMsgToolbarToggleSimplified));
	fSchema = new(std::nothrow) BStringView("schema", "luna_pinyin");
	fSchemaMenu = new(std::nothrow) BMenu("方案");
	fSchemaField = fSchemaMenu != NULL
		? new(std::nothrow) BMenuField("schemas", NULL, fSchemaMenu) : NULL;
	if (fSchemaMenu != NULL)
		fSchemaMenu->AddItem(new BMenuItem("加载中", NULL));

	if (fMode != NULL && ascii != NULL && simplified != NULL
		&& fSchema != NULL && fSchemaField != NULL) {
		BLayoutBuilder::Group<>(this, B_HORIZONTAL, 4)
			.SetInsets(6, 4, 6, 4)
			.Add(fMode)
			.Add(ascii)
			.Add(simplified)
			.Add(fSchemaField)
			.End();
	}

	BScreen screen(this);
	BRect frame = screen.Frame();
	MoveTo(frame.right - 420, frame.top + 8);
	Run();
	BMessage request(kMsgToolbarRequestSchemas);
	fEngine.SendMessage(&request);
}


ToolbarWindow::~ToolbarWindow()
{
}


void
ToolbarWindow::PostStatus(const SchemaStatus& status)
{
	BMessage message(kMsgToolbarStatus);
	message.AddString("schema", status.schemaId.c_str());
	message.AddBool("ascii", status.isAsciiMode);
	message.AddBool("simplified", status.isSimplified);
	BMessenger target(this);
	target.SendMessage(&message);
}


void
ToolbarWindow::PostStatus(const BMessenger& target, const SchemaStatus& status)
{
	if (!target.IsValid())
		return;
	BMessage message(kMsgToolbarStatus);
	message.AddString("schema", status.schemaId.c_str());
	message.AddBool("ascii", status.isAsciiMode);
	message.AddBool("simplified", status.isSimplified);
	target.SendMessage(&message);
}


void
ToolbarWindow::_Update(const SchemaStatus& status)
{
	fStatus = status;
	if (fMode != NULL)
		fMode->SetText(status.isAsciiMode ? "Rime 英" : "Rime 中");
	if (fSchema != NULL) {
		fSchema->SetText(status.schemaId.empty()
			? "luna_pinyin" : status.schemaId.c_str());
	}
}


void
ToolbarWindow::MessageReceived(BMessage* message)
{
	if (message == NULL)
		return;
	if (message->what == kMsgToolbarStatus) {
		const char* schema = "";
		bool ascii = false;
		bool simplified = false;
		message->FindString("schema", &schema);
		message->FindBool("ascii", &ascii);
		message->FindBool("simplified", &simplified);
		SchemaStatus status = fStatus;
		status.schemaId = schema;
		status.isAsciiMode = ascii;
		status.isSimplified = simplified;
		_Update(status);
		return;
	}
	if (message->what == kMsgToolbarSchemaList) {
		if (fSchemaMenu == NULL || fSchemaField == NULL)
			return;
		while (fSchemaMenu->CountItems() > 0) {
			BMenuItem* item = fSchemaMenu->RemoveItem(static_cast<int32>(0));
			delete item;
		}
		const char* id = NULL;
		const char* name = NULL;
		for (int32 i = 0; message->FindString("id", i, &id) == B_OK; i++) {
			if (message->FindString("name", i, &name) != B_OK)
				name = id;
			BMessage* select = new(std::nothrow)
				BMessage(kMsgToolbarSelectSchema);
			if (select == NULL)
				continue;
			select->AddString("id", id);
			BMenuItem* item = new(std::nothrow) BMenuItem(name, select);
			if (item != NULL)
				fSchemaMenu->AddItem(item);
			else
				delete select;
		}
		if (fSchemaMenu->CountItems() > 0)
			fSchemaMenu->ItemAt(0)->SetMarked(true);
		return;
	}
	if (message->what == kMsgToolbarSelectSchema) {
		const char* id = NULL;
		if (message->FindString("id", &id) == B_OK) {
			BMessage request(kMsgToolbarSelectSchema);
			request.AddString("id", id);
			fEngine.SendMessage(&request);
			if (fSchema != NULL)
				fSchema->SetText(id);
		}
		return;
	}
	if (message->what == kMsgToolbarToggleAscii) {
		BMessage request(kMsgToolbarToggleAscii);
		request.AddBool("value", !fStatus.isAsciiMode);
		fEngine.SendMessage(&request);
		return;
	}
	if (message->what == kMsgToolbarToggleSimplified) {
		BMessage request(kMsgToolbarToggleSimplified);
		request.AddBool("value", !fStatus.isSimplified);
		fEngine.SendMessage(&request);
		return;
	}
	BWindow::MessageReceived(message);
}


} // namespace haikurime
