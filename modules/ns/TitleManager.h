// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// Natural Selection Module
//

#ifndef TITLEMANAGER_H
#define TITLEMANAGER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <amtl/am-string.h>
#include <map>
#include <string>


class TitleManager
{
private:
	int						m_Loaded;

	// Map entries keep stable addresses for LocationManager.
	std::map<std::string, std::string> m_Hash;

public:

	TitleManager()
	{
		m_Loaded=0;
	};

	inline const char *Lookup(std::string &input)
	{
		auto it = m_Hash.find(input);
		return it == m_Hash.end() ? NULL : it->second.c_str();
	};
	void LoadTitles(void);
};

extern TitleManager TitleMan;

#endif // TITLEMANAGER_H
