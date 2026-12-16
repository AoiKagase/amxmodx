#pragma once

#include <chrono>
#include <vector>

// The producer holds the queue lock when pushing. Only the main thread
// consumes ready batches, preserving the old stack order within each batch.
template <typename Task, typename Clock = std::chrono::steady_clock>
class SqlCompletionQueue
{
	std::vector<Task *> pending_;
	std::vector<Task *> ready_;

public:
	void push(Task *task) { pending_.push_back(task); }

	// Called after the worker has stopped.
	void discard()
	{
		for (auto task : ready_)
			delete task;
		for (auto task : pending_)
			delete task;
		ready_.clear();
		pending_.clear();
	}

	template <typename Lock, typename Pool>
	void dispatch(Lock *lock, Pool &pool, bool draining)
	{
		const auto deadline = Clock::now() + std::chrono::milliseconds(2);
		unsigned count = 0;
		do
		{
			if (ready_.empty())
			{
				lock->Lock();
				ready_.swap(pending_);
				lock->Unlock();
				if (ready_.empty())
					return;
			}

			auto task = ready_.back();
			ready_.pop_back();
			task->Execute();
			task->Invalidate();
			lock->Lock();
			pool.push(task);
			lock->Unlock();
		} while (draining || (++count < 32 && Clock::now() < deadline));
	}
};
