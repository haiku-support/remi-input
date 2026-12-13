/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_UI_PREFERENCES_WINDOW_H
#define HAIKURIME_UI_PREFERENCES_WINDOW_H


#include <Messenger.h>
#include <StringView.h>
#include <Window.h>

class BButton;
class BPopUpMenu;


namespace haikurime {


extern const uint32 kMsgShowPreferences;
extern const uint32 kMsgPrefsRequestSchemas;
extern const uint32 kMsgPrefsSchemaList;
extern const uint32 kMsgPrefsSelectSchema;


/*! Native settings window owned by the engine process.

	It only sends schema requests to the serialized engine handler; it never
	touches librime or the user database itself.
*/
class PreferencesWindow : public BWindow {
public:
	explicit PreferencesWindow(const BMessenger& engine);
	~PreferencesWindow() override;

	void RequestSchemas();
	void MessageReceived(BMessage* message) override;
	bool QuitRequested() override;

private:
	BMessenger	fEngine;
	BButton*	fSchemaButton;
	BPopUpMenu*	fSchemaMenu;
	BStringView*	fStatus;
};


} // namespace haikurime


#endif // HAIKURIME_UI_PREFERENCES_WINDOW_H
