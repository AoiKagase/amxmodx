// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#include "amxmodx.h"
#include "CTask.h"

/*********************** CTask ***********************/

void CTaskMngr::CTask::set(CPluginMngr::CPlugin *pPlugin, int iFunc, int iFlags, cell iId, float fBase, int iParamsLen, const cell *pParams, int iRepeat, float fCurrentTime)
{
	clear();
	m_bFree = false;

	m_pPlugin = pPlugin;
	m_iFunc = iFunc;
	m_iId = iId;
	m_fBase = fBase;
	m_bInExecute = false;

	if (iFlags & 2)
	{
		m_bLoop = true;
		m_iRepeat = -1;
	}
	else if (iFlags & 1)
	{
		m_bLoop = true;
		m_iRepeat = iRepeat;
	}
	
	m_bAfterStart =	(iFlags & 4) ? true : false;
	m_bBeforeEnd = (iFlags & 8) ? true : false;

	m_fNextExecTime = fCurrentTime + m_fBase;

	if (iParamsLen)
	{
		m_iParamLen = iParamsLen + 1;
		m_pParams = new cell[m_iParamLen];
		memcpy(m_pParams, pParams, sizeof(cell)*iParamsLen);
		m_pParams[iParamsLen] = 0;
	} else {
		m_iParamLen = 0;
		m_pParams = NULL;
	}
}

void CTaskMngr::CTask::clear()
{
	m_bFree = true;

	if (m_iFunc >= 0)
	{
		unregisterSPForward(m_iFunc);
		m_iFunc = -1;
	}

	if (m_pParams)
	{
		delete [] m_pParams;
		m_pParams = NULL;
	}

	m_pPlugin = NULL;
	m_iId = 0;
	m_fBase = 0.0f;

	m_iRepeat =	0;
	m_bLoop = false;
	m_bAfterStart =	false;
	m_bBeforeEnd = false;

	m_fNextExecTime = 0.0f;
}

bool CTaskMngr::CTask::isFree() const
{
	return m_bFree;
}

void CTaskMngr::CTask::changeBase(float fNewBase)
{
	m_fBase = fNewBase;
}

void CTaskMngr::CTask::resetNextExecTime(float fCurrentTime)
{
	// If we're here while we're executing we would add m_fBase twice
	if (!m_bInExecute)
		m_fNextExecTime = fCurrentTime + m_fBase;
}

void CTaskMngr::CTask::executeIfRequired(float fCurrentTime, float fTimeLimit, float fTimeLeft)
{
	bool execute = false;
	bool done = false;
	
	if (m_bAfterStart)
	{
		if (fCurrentTime - fTimeLeft + 1.0f >= m_fBase)
			execute = true;
	}
	else if (m_bBeforeEnd)
	{
		if (fTimeLimit != 0.0f && (fTimeLeft + fTimeLimit * 60.0f) - fCurrentTime - 1.0f <= m_fBase)
			execute = true;
	}
	else if (m_fNextExecTime <= fCurrentTime)
	{
		execute = true;
	}

	if (execute)
	{
		//only bother calling if we have something to call
		if (!(m_bLoop && !m_iRepeat))
		{
			m_bInExecute = true;
			if (m_iParamLen)	// call with parameters
			{
				cell arr = prepareCellArray(m_pParams, m_iParamLen);
				executeForwards(m_iFunc, arr, m_iId);
			} else {
				executeForwards(m_iFunc, m_iId);
			}
			m_bInExecute = false;
		}
	
		if (isFree())
			return;

		// set new exec time OR remove the task if needed
		if (m_bLoop)
		{
			if (m_iRepeat != -1 && --m_iRepeat <= 0)
				done = true;
		} else {
			done = true;
		}

		if (done)
		{
			clear();
		} else {
			m_fNextExecTime += m_fBase;
		}
	}
}

CTaskMngr::CTask::CTask()
{
	m_bFree = true;

	m_pPlugin = NULL;
	m_iFunc = -1;
	m_iId = 0;
	m_fBase = 0.0f;

	m_iRepeat =	0;
	m_bLoop = false;
	m_bAfterStart =	false;
	m_bBeforeEnd = false;
	m_bInExecute = false;

	m_fNextExecTime = 0.0f;

	m_iParamLen = 0;
	m_pParams = NULL;
}

CTaskMngr::CTask::~CTask()
{
	clear();
}

/*********************** CTaskMngr ***********************/

CTaskMngr::CTaskMngr()
{
	m_Tasks.reserve(128);
	m_Schedule.reserve(128);
	m_pTmr_CurrentTime = NULL;
	m_pTmr_TimeLimit = NULL;
	m_pTmr_TimeLeft = NULL;
}

CTaskMngr::~CTaskMngr()
{
	clear();
}

void CTaskMngr::registerTimers(float *pCurrentTime, float *pTimeLimit, float *pTimeLeft)
{
	m_pTmr_CurrentTime = pCurrentTime;
	m_pTmr_TimeLimit = pTimeLimit;
	m_pTmr_TimeLeft = pTimeLeft;
}

void CTaskMngr::registerTask(CPluginMngr::CPlugin *pPlugin, int iFunc, int iFlags, cell iId, float fBase, int iParamsLen, const cell *pParams, int iRepeat)
{
	size_t slot;
	if (m_Free.empty())
	{
		slot = m_Tasks.size();
		m_Tasks.emplace_back(new CTask);
	}
	else
	{
		slot = m_Free.top();
		m_Free.pop();
	}
	auto &task = *m_Tasks[slot];
	task.set(pPlugin, iFunc, iFlags, iId, fBase, iParamsLen, pParams, iRepeat, *m_pTmr_CurrentTime);
	if (m_InFrame && task.deadline() <= *m_pTmr_CurrentTime)
		m_Rebuild = true;
	if (!m_Rebuild)
		schedule(slot);
}

void CTaskMngr::schedule(size_t slot)
{
	m_Schedule.emplace_back(m_Tasks[slot]->deadline(), slot);
	std::push_heap(m_Schedule.begin(), m_Schedule.end(), std::greater<Deadline>());
}

void CTaskMngr::rebuildSchedule()
{
	m_Schedule.clear();
	for (size_t slot = 0; slot < m_Tasks.size(); ++slot)
	{
		if (!m_Tasks[slot]->isFree())
			m_Schedule.emplace_back(m_Tasks[slot]->deadline(), slot);
	}
	std::make_heap(m_Schedule.begin(), m_Schedule.end(), std::greater<Deadline>());
	m_Rebuild = false;
}

int CTaskMngr::removeTasks(int iId, AMX *pAmx)
{
	int i = 0;
	
	for (size_t slot = 0; slot < m_Tasks.size(); ++slot)
	{
		auto &task = m_Tasks[slot];
		if (task->match(iId, pAmx))
		{
			if (!task->inExecute())
			{
				m_Rebuild = true;
				m_Free.push(slot);
			}
			task->clear();
			++i;
		}
	}
	
	return i;
}

int CTaskMngr::changeTasks(int iId, AMX *pAmx, float fNewBase)
{
	int i = 0;
	
	for (size_t slot = 0; slot < m_Tasks.size(); ++slot)
	{
		auto &task = m_Tasks[slot];
		if (task->match(iId, pAmx))
		{
			task->changeBase(fNewBase);
			task->resetNextExecTime(*m_pTmr_CurrentTime);
			if (!task->inExecute())
				m_Rebuild = true;
			++i;
		}
	}
	
	return i;
}

bool CTaskMngr::taskExists(int iId, AMX *pAmx)
{
	for (auto &task : m_Tasks)
	{
		if (task->match(iId, pAmx))
		{
			return true;
		}
	}
	return false;
}

void CTaskMngr::startFrame()
{
	if (m_Rebuild)
		rebuildSchedule();

	m_Ready.clear();
	while (!m_Schedule.empty() && m_Schedule.front().first <= *m_pTmr_CurrentTime)
	{
		std::pop_heap(m_Schedule.begin(), m_Schedule.end(), std::greater<Deadline>());
		m_Ready.push_back(m_Schedule.back().second);
		m_Schedule.pop_back();
	}

	// Deadlines determine eligibility, but the original slot order determines
	// which callback runs first when several deadlines fall in one frame.
	std::sort(m_Ready.begin(), m_Ready.end());
	const size_t limit = m_Tasks.size();
	m_InFrame = true;
	size_t next = 0;
	for (size_t i = 0; m_Rebuild ? next < limit : i < m_Ready.size(); ++i)
	{
		// When a callback changes the due set, check the remaining original
		// slots once, including reused slots, and rebuild before the next frame.
		size_t slot = m_Rebuild ? next : m_Ready[i];
		next = slot + 1;
		auto &task = *m_Tasks[slot];
		if (task.isFree())
			continue;
		task.executeIfRequired(*m_pTmr_CurrentTime, *m_pTmr_TimeLimit, *m_pTmr_TimeLeft);
		if (task.isFree())
			m_Free.push(slot);
		else if (!m_Rebuild)
			schedule(slot);
	}
	m_InFrame = false;
}

void CTaskMngr::clear()
{
	m_Rebuild = false;
	m_Schedule.clear();
	m_Ready.clear();
	m_Free = {};
	m_Tasks.clear();
}
