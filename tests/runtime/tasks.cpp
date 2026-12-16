#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using cell = int;
struct AMX {};
struct CPluginMngr {
	struct CPlugin { AMX *getAMX() { return nullptr; } };
};
void unregisterSPForward(int) {}
int prepareCellArray(cell *, int) { return 0; }
void executeForwards(int, int, int = 0);
#include "CTask.cpp"

static CTaskMngr tasks;
static std::vector<int> calls;
static float now, limit, start;
static void add(int id, float delay, int flags = 0, int count = 0)
{
	tasks.registerTask(nullptr, id, flags, id, delay, 0, nullptr, count);
}

void executeForwards(int id, int, int)
{
	calls.push_back(id);
	if (id == 9)
	{
		assert(tasks.changeTasks(10, nullptr, 4) == 1);
		for (int i = 0; i < 256; ++i)
			add(100 + i, 20);
	}
	if (id == 4)
	{
		tasks.removeTasks(4, nullptr);
		tasks.removeTasks(5, nullptr);
		add(6, 1);
	}
}

int main()
{
	tasks.registerTimers(&now, &limit, &start);
	add(1, 2);
	add(2, 1, 1, 2);
	add(3, 9);
	assert(tasks.changeTasks(3, nullptr, 2) == 1);
	now = 1;
	tasks.startFrame();
	now = 2;
	tasks.startFrame();
	assert((calls == std::vector<int>{2, 1, 2, 3}));
	add(4, 1, 2);
	add(5, 1);
	now = 3;
	tasks.startFrame();
	assert(calls.back() == 4 && !tasks.taskExists(4, nullptr));
	now = 4;
	tasks.startFrame();
	assert(calls.back() == 6);
	add(7, 5, 4);
	add(8, 5, 8);
	tasks.startFrame();
	assert(calls.back() == 7);
	limit = 1;
	now = 54;
	tasks.startFrame();
	assert(calls.back() == 8);
	tasks.clear();
	add(9, 1);
	add(10, 1);
	now += 1;
	tasks.startFrame();
	assert(calls.back() == 9);
	now += 4;
	tasks.startFrame();
	assert(calls.back() == 10);
	tasks.clear();
	tasks.startFrame();
	assert(!tasks.taskExists(100, nullptr));
	puts("PASS tasks");

#ifndef BENCHMARK
	return 0;
#endif
	using Clock = std::chrono::steady_clock;
	for (int count : {100, 10000})
	{
		std::vector<double> registration, idle;
		for (int pass = 0; pass < 101; ++pass)
		{
			CTaskMngr manager;
			manager.registerTimers(&now, &limit, &start);
			auto begin = Clock::now();
			for (int i = 0; i < count; ++i)
				manager.registerTask(nullptr, i, 0, i, 100, 0, nullptr, 0);
			auto middle = Clock::now();
			for (int i = 0; i < 100; ++i)
				manager.startFrame();
			auto end = Clock::now();
			using Micros = std::chrono::duration<double, std::micro>;
			registration.push_back(Micros(middle - begin).count());
			idle.push_back(Micros(end - middle).count());
		}
		for (auto values : {&registration, &idle})
		{
			std::sort(values->begin(), values->end());
			printf("BENCH %d %s us median/p95/p99/max", count, values == &idle ? "idle100" : "register");
			for (int index : {50, 95, 99, 100})
				printf(" %.1f", values->at(index));
			puts("");
		}
	}
}
