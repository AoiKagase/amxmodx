#include "ThreadWorker.h"
#include <cassert>
#include <cstdio>

struct Task : IThread
{
	int ran = 0, ended = 0, cancelled = 0;
	void RunThread(IThreadHandle *) override { ++ran; }
	void OnTerminate(IThreadHandle *, bool cancel) override
	{
		++ended;
		cancelled += cancel;
	}
};

int main()
{
#ifdef WIN32
	WinThreader threads;
#else
	PosixThreader threads;
#endif
	ThreadWorker worker(&threads, 0);
	for (int i = 0; i < 1000; ++i)
	{
		Task task;
		assert(worker.Start());
		worker.MakeThread(&task);
		assert(worker.Pause());
		if (i % 3 == 0)
			assert(worker.Unpause());
		assert(worker.Stop(i % 2 != 0));
		assert(!worker.Stop(true));
		assert(task.ended == 1 && task.ran + task.cancelled == 1);
		assert(i % 2 || task.ran == 1);
	}
	puts("PASS worker");
}
