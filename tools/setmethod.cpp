/* Development-only: ask input_server to activate methods by cookie. */
#include <Message.h>
#include <Messenger.h>
#include <OS.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main(int argc, char** argv) {
	BMessenger target("application/x-vnd.Be-input_server");
	if (!target.IsValid()) { fprintf(stderr, "no input_server\n"); return 1; }
	int first = argc > 1 ? atoi(argv[1]) : 1;
	int last = argc > 2 ? atoi(argv[2]) : first;
	for (int cookie = first; cookie <= last; cookie++) {
		BMessage msg('MRsm');
		msg.AddInt32("cookie", cookie);
		status_t s = target.SendMessage(&msg);
		printf("cookie %d -> %s\n", cookie, strerror(s));
		snooze(200000);
	}
	return 0;
}
