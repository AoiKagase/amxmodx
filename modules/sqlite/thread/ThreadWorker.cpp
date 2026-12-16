// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#include "ThreadWorker.h"

#include <chrono>

ThreadWorker::ThreadWorker() : ThreadWorker(nullptr)
{
}

ThreadWorker::ThreadWorker(IThreader *threader, unsigned int thinktime) :
	m_Threader(threader), me(nullptr), m_think_time(thinktime)
{
	m_state = threader ? Worker_Stopped : Worker_Invalid;
}

ThreadWorker::~ThreadWorker()
{
	Stop(true);
}

void ThreadWorker::OnTerminate(IThreadHandle *, bool)
{
}

void ThreadWorker::RunThread(IThreadHandle *)
{
	std::unique_lock<std::mutex> lock(m_Lock);
	for (;;)
	{
		m_Changed.wait(lock, [this] {
			return m_state == Worker_Stopped ||
				(m_state == Worker_Running && m_ThreadQueue.size());
		});
		if (m_state == Worker_Stopped)
		{
			bool cancel = m_Cancel;
			lock.unlock();
			if (!cancel)
				Flush(false);
			return;
		}

		// SQL and completion callbacks must run outside the queue lock.
		lock.unlock();
		RunFrame();
		lock.lock();
		if (m_think_time)
			m_Changed.wait_for(lock, std::chrono::milliseconds(m_think_time),
				[this] { return m_state != Worker_Running; });
	}
}

SWThreadHandle *ThreadWorker::PopThreadFromQueue()
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state == Worker_Paused || (m_state == Worker_Stopped && m_Cancel))
		return nullptr;
	return BaseWorker::PopThreadFromQueue();
}

IThreadHandle *ThreadWorker::MakeThread(IThread *thread, const ThreadParams *params)
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state != Worker_Running)
		return nullptr;
	auto handle = new SWThreadHandle(this, params, thread);
	BaseWorker::AddThreadToQueue(handle);
	m_Changed.notify_one();
	return handle;
}

void ThreadWorker::AddThreadToQueue(SWThreadHandle *handle)
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state == Worker_Running || m_state == Worker_Paused)
	{
		BaseWorker::AddThreadToQueue(handle);
		m_Changed.notify_one();
	}
}

WorkerState ThreadWorker::GetStatus(unsigned int *threads)
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (threads)
		*threads = static_cast<unsigned int>(m_ThreadQueue.size());
	return m_state;
}

bool ThreadWorker::Start()
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state != Worker_Stopped || me)
		return false;
	ThreadParams params;
	params.flags = Thread_Default;
	params.prio = ThreadPrio_Normal;
	m_Cancel = false;
	m_state = Worker_Running;
	me = m_Threader->MakeThread(this, &params);
	if (!me)
		m_state = Worker_Stopped;
	return me != nullptr;
}

bool ThreadWorker::Stop(bool cancel)
{
	std::unique_lock<std::mutex> lock(m_Lock);
	if (!me || m_state == Worker_Stopped)
		return false;
	m_state = Worker_Stopped;
	m_Cancel = cancel;
	m_Changed.notify_all();
	lock.unlock();

	me->WaitForThread();
	// Only the shutdown thread can consume the cancelled queue after join.
	lock.lock();
	m_Cancel = false;
	lock.unlock();
	Flush(true);
	lock.lock();
	me->DestroyThis();
	me = nullptr;
	return true;
}

bool ThreadWorker::Pause()
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state != Worker_Running)
		return false;
	m_state = Worker_Paused;
	m_Changed.notify_one();
	return true;
}

bool ThreadWorker::Unpause()
{
	std::lock_guard<std::mutex> lock(m_Lock);
	if (m_state != Worker_Paused)
		return false;
	m_state = Worker_Running;
	m_Changed.notify_one();
	return true;
}
