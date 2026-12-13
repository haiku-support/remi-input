/*
 * Development-only input_server device used for end-to-end automation.
 * It reads build/testkeys.txt and enqueues real B_KEY_DOWN/B_KEY_UP events,
 * which go through the normal method/filter pipeline. Never install in a
 * production HPKG.
 */
#include <InputServerDevice.h>
#include <OS.h>

#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

class TestKeyboard;

static const char* kKeysFile
	= "/boot/home/workspace/project/sofware/input/build/testkeys.txt";

static int32 KeyThread(void* cookie);

class TestKeyboard : public BInputServerDevice {
public:
	TestKeyboard() : fThread(-1) {}

	virtual status_t InitCheck()
	{
		static char name[] = "HaikuRime test keyboard";
		static input_device_ref device = { name, B_KEYBOARD_DEVICE, NULL };
		static input_device_ref* devices[] = { &device, NULL };
		return RegisterDevices(devices);
	}

	virtual status_t Start(const char*, void*)
	{
		fThread = spawn_thread(KeyThread, "Rime test keys",
			B_NORMAL_PRIORITY, this);
		if (fThread < 0)
			return fThread;
		resume_thread(fThread);
		return B_OK;
	}

	virtual status_t Stop(const char*, void*)
	{
		return B_OK;
	}

private:
	thread_id fThread;
};

static int32
KeyThread(void* cookie)
{
	TestKeyboard* keyboard = static_cast<TestKeyboard*>(cookie);
	for (;;) {
	usleep(1000000);
	int fd = open(kKeysFile, O_RDONLY);
	if (fd < 0)
		continue;
	char text[256];
	ssize_t size = read(fd, text, sizeof(text) - 1);
	close(fd);
	unlink(kKeysFile);
	if (size <= 0)
		continue;
	text[size] = '\0';

	for (ssize_t i = 0; i < size; i++) {
		const char c = text[i];
		if (c == '\n')
			continue;
		for (int down = 1; down >= 0; down--) {
			BMessage* message = new BMessage(down ? B_KEY_DOWN : B_KEY_UP);
			message->AddInt64("when", system_time());
			message->AddInt32("key", 0x04 + (i % 26));
			message->AddInt32("modifiers", 0);
			uint8 states[16] = {};
			message->AddData("states", B_UINT8_TYPE, states, sizeof(states));
			char bytes[2] = { c, 0 };
			if (down) {
				message->AddInt8("byte", static_cast<int8>(c));
				message->AddData("bytes", B_STRING_TYPE, bytes,
					sizeof(bytes));
				message->AddInt32("raw_char", static_cast<uint32>(
					static_cast<uint8>(c) & 0x7f));
			}
			if (keyboard->EnqueueMessage(message) != B_OK)
				delete message;
			usleep(60000);
		}
	}
	}
	return 0;
}


extern "C" BInputServerDevice*
instantiate_input_device()
{
	return new TestKeyboard();
}
