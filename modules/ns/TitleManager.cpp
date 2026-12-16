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

#include "amxxmodule.h"
#include "TitleManager.h"

void TitleManager::LoadTitles(void)
{
	if (m_Loaded!=0) // already loaded?
	{
		return;
	}

	m_Loaded=1;

	char FileName[128];

	ke::SafeSprintf(FileName, sizeof(FileName), "%s/titles.txt", MF_GetModname());

	FILE *fp=fopen(FileName,"r");

	if (!fp)
	{
		MF_Log("Unable to load \"%s\": TitleManager will not work!",FileName);
		return;
	};

	std::string key, data;
	bool inBlock = false;
	bool skip = false;
	char buffer[2050];
	unsigned line = 0;
	while (fgets(buffer, sizeof(buffer), fp))
	{
		++line;
		size_t length = strcspn(buffer, "\r\n");
		if (length > 2047 || (!inBlock && length > 511))
		{
			if (!strchr(buffer, '\n'))
			{
				int ch;
				do { ch = fgetc(fp); } while (ch != EOF && ch != '\n');
			}
			MF_Log("TitleManager: skipping oversized line %u", line);
			if (inBlock)
				skip = true;
			else
				key.clear();
			continue;
		}
		while (length && (buffer[length - 1] == ' ' || buffer[length - 1] == '\t'))
			--length;
		buffer[length] = '\0';
		const char *start = buffer + strspn(buffer, " \t");
		if (!*start || *start == '/')
			continue;

		if (!inBlock && *start == '{')
		{
			inBlock = true;
			skip = key.empty();
			data.clear();
		}
		else if (!inBlock)
		{
			key = buffer;
			for (char &c : key)
				if (c >= 'A' && c <= 'Z')
					c += 'a' - 'A';
		}
		else if (*start == '}')
		{
			if (!skip)
				m_Hash.emplace(key, data);
			inBlock = false;
			key.clear();
		}
		else
		{
			data = buffer;
		}
	}
	fclose(fp);
}
