/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_TOOLBAR_WINDOW_H
#define HAIKURIME_TOOLBAR_WINDOW_H


#include <Menu.h>
#include <MenuField.h>
#include <Messenger.h>
#include <StringView.h>
#include <Window.h>

#include "../common/Types.h"


namespace haikurime {


extern const uint32 kMsgToolbarStatus;
extern const uint32 kMsgToolbarToggleAscii;
extern const uint32 kMsgToolbarToggleSimplified;
extern const uint32 kMsgToolbarRequestSchemas;
extern const uint32 kMsgToolbarSchemaList;
extern const uint32 kMsgToolbarSelectSchema;


/*! Small native status toolbar. It is owned by the background engine app,
	never takes focus and only sends option requests to the serialized engine
	handler. */
class ToolbarWindow : public BWindow {
public:
	explicit ToolbarWindow(const BMessenger& engine);
	~ToolbarWindow() override;

	void PostStatus(const SchemaStatus& status);
	static void PostStatus(const BMessenger& target,
		const SchemaStatus& status);

	void MessageReceived(BMessage* message) override;

private:
	void _Update(const SchemaStatus& status);

	BMessenger	fEngine;
	BStringView*	fMode;
	BStringView*	fSchema;
	BMenuField*	fSchemaField;
	BMenu*			fSchemaMenu;
	SchemaStatus	fStatus;
};


} // namespace haikurime


#endif
