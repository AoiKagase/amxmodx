#include <sql_completion_queue.h>
#include <sql_result_table.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <stack>

struct TestClock
{
	static std::chrono::milliseconds tick;
	static std::chrono::milliseconds now() { return tick; }
};
std::chrono::milliseconds TestClock::tick{0};

struct Mutex
{
	bool held = false;
	void Lock() { assert(!held); held = true; }
	void Unlock() { assert(held); held = false; }
} mutex;

static std::vector<int> order;
struct Task
{
	int id;
	bool done = false;
	void Execute()
	{
		assert(!mutex.held && !done);
		order.push_back(id);
		if (id == 67)
			TestClock::tick += std::chrono::milliseconds(2);
	}
	void Invalidate() { done = true; }
};

int main()
{
	SqlCompletionQueue<Task, TestClock> queue;
	std::stack<Task *> pool;
	Task tasks[101];
	for (int i = 0; i < 100; ++i)
	{
		tasks[i].id = i;
		queue.push(&tasks[i]);
	}
	queue.dispatch(&mutex, pool, false);
	assert(order.size() == 32);
	tasks[100].id = 100;
	queue.push(&tasks[100]);
	queue.dispatch(&mutex, pool, false);
	assert(order.size() == 33);
	queue.dispatch(&mutex, pool, true);
	assert(pool.size() == 101 && order.back() == 100 && !mutex.held);
	for (int i = 0; i < 100; ++i)
		assert(order[i] == 99 - i);
	SqlResultTable table;
	table.prepare(128);
	table.set(0, "first");
	auto cell = table[0];
	table.prepare(64);
	table.set(0, "second");
	assert(cell == table[0] && *cell == "second");
	table.set(0, nullptr);
	assert(!table[0]);
	table.prepare(16384);
	table.set(16383, "last");
	assert(table.allocated() == 16384);
	table.prepare(16);
	assert(table.allocated() == 16 && !table[16383]);
	// Measure dispatch overhead separately from real plugin execution.
	SqlCompletionQueue<Task> measured;
	using Clock = std::chrono::steady_clock;
	std::vector<double> samples;
	for (int pass = 0; pass < 101; ++pass)
	{
		order.clear();
		while (!pool.empty())
			pool.pop();
		for (int i = 0; i < 32; ++i)
		{
			tasks[i].done = false;
			measured.push(&tasks[i]);
		}
		auto start = Clock::now();
		measured.dispatch(&mutex, pool, false);
		samples.push_back(std::chrono::duration<double, std::micro>(Clock::now() - start).count());
		measured.dispatch(&mutex, pool, true);
		assert(pool.size() == 32);
	}
	std::sort(samples.begin(), samples.end());
	printf("BENCH dispatch us median/p95/p99/max %.1f %.1f %.1f %.1f\n",
		samples[50], samples[95], samples[99], samples[100]);
	puts("PASS completions");
}
