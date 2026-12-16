// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// NVault Module
//

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "amxxmodule.h"
#include "NVault.h"
#include "Binary.h"
#include <amtl/am-string.h>

NVault::NVault(const char *file)
{
	m_File = file;
	m_Open = false;

	FILE *fp = fopen(m_File.c_str(), "rb");
	if (!fp)
	{
		fp = fopen(m_File.c_str(), "ab");
		if (!fp)
		{
			this->m_Valid = false;
			return;
		}
	}

	this->m_Valid = true;
	fclose(fp);
}

NVault::~NVault()
{
	Close();
}

VaultError NVault::_ReadFromFile()
{
	FILE *fp = fopen(m_File.c_str(), "rb");

	if (!fp)
	{
		return Vault_NoFile;
	}
	//this is a little more optimized than the other version in the journal <_<
	//I could optimize this more by embedding the position in the hash table but...
	// the hash function can be changed.  this could be fixed by storing a string and its
	// resulting hash, and the entries could be ignored therein, but not right now.
	//Also the string class could have embedded binary reading (like it does for text files)
	if (fgetc(fp) == EOF)
	{
		bool empty = feof(fp) && !ferror(fp);
		fclose(fp);
		return empty ? Vault_Ok : Vault_Read;
	}
	rewind(fp);
	BinaryReader br(fp);

	uint8_t oldkeylen=0;
	uint16_t oldvallen=0;
	uint8_t keylen;
	uint16_t vallen;
	time_t stamp;
	char *key = NULL;
	char *val = NULL;

//	try
//	{
		uint32_t magic;
		if (!br.ReadUInt32(magic)) goto fail;
			
		if (magic != VAULT_MAGIC)
			{ fclose(fp); return Vault_BadFile; }
			
			
		uint16_t version;
		if (!br.ReadUInt16(version)) goto fail;
		
		if (version != VAULT_VERSION)
			{ fclose(fp); return Vault_OldFile; }
			
		int32_t entries;

		if (!br.ReadInt32(entries) || entries < 0) goto fail;
		
		
		int32_t temp;
		for (int32_t i=0; i<entries; i++)
		{
			if (!br.ReadInt32(temp)) goto fail;
			
			stamp = static_cast<time_t>(temp);
			
			if (!br.ReadUInt8(keylen)) goto fail;
			if (!br.ReadUInt16(vallen)) goto fail;

			if (!keylen || keylen > oldkeylen)
			{
				if (key)
					delete [] key;
				key = new char[keylen + 1];
				oldkeylen = keylen;
			}
			if (!vallen || vallen > oldvallen)
			{
				if (val)
					delete [] val;
				val = new char[vallen + 1];
				oldvallen = vallen;
			}
			
			if (!br.ReadChars(key, keylen)) goto fail;
			if (!br.ReadChars(val, vallen)) goto fail;
			
			key[keylen] = '\0';
			val[vallen] = '\0';

			ArrayInfo info; info.value = val; info.stamp = stamp;
			m_Hash.replace(key, info);
		}

//	} catch (...) {

	goto success;
fail:
	if (key)
	{
		delete [] key;
		key = NULL;
	}
	if (val)
	{
		delete [] val;
		val = NULL;
	}
	fclose(fp);
	return Vault_Read;
//	}

success:
	delete [] key;
	delete [] val;
	fclose(fp);

	return Vault_Ok;
}

bool NVault::_SaveToFile()
{
	const std::string temp = m_File + ".tmp";
	FILE *fp = fopen(temp.c_str(), "wb");

	if (!fp)
	{
		return false;
	}

	BinaryWriter bw(fp);

//	try
//	{
	uint32_t magic = VAULT_MAGIC;
	uint16_t version = VAULT_VERSION;

	time_t stamp;

	StringHashMap<ArrayInfo>::iterator iter = m_Hash.iter();

	if (!bw.WriteUInt32(magic)) goto fail;
	if (!bw.WriteUInt16(version)) goto fail;

	if (!bw.WriteUInt32( m_Hash.elements() )) goto fail;
	
	while (!iter.empty())
	{
		const auto &key = iter->key;
		const auto &val = iter->value.value;
		stamp = (*iter).value.stamp;
		
		if (key.size() > 255 || val.size() > 65535) goto fail;
		if (!bw.WriteInt32(static_cast<int32_t>(stamp))) goto fail;
		if (!bw.WriteUInt8( key.size() )) goto fail;
		if (!bw.WriteUInt16( val.size() )) goto fail;
		if (!bw.WriteChars( key.c_str(), key.size() )) goto fail;
		if (!bw.WriteChars( val.c_str(), val.size() )) goto fail;

		iter.next();
	}
		
	goto success;
//	} catch (...) {

fail:
	fclose(fp);
	remove(temp.c_str());
	return false;

success:
	bool ok = fflush(fp) == 0 && !ferror(fp);
	if (fclose(fp) != 0)
		ok = false;
#ifdef _WIN32
	if (ok && MoveFileExA(temp.c_str(), m_File.c_str(), MOVEFILE_REPLACE_EXISTING))
#else
	if (ok && rename(temp.c_str(), m_File.c_str()) == 0)
#endif
		return true;

	remove(temp.c_str());
	return false;
}

const char *NVault::GetValue(const char *key)
{
	StringHashMap<ArrayInfo>::Result r = m_Hash.find(key);
	if (!r.found())
	{
		return "";
	}

	return r->value.value.c_str();
}

bool NVault::Open()
{
	if (m_Open) return true;
	m_Hash.clear();
	if (!m_Valid || _ReadFromFile() != Vault_Ok)
		return false;

	std::string name = m_File;
	if (name.size() >= 6 && name.compare(name.size() - 6, 6, ".vault") == 0)
		name.resize(name.size() - 6);
	m_Journal.reset(new Journal((name + ".journal").c_str()));
	if (m_Journal->Replay(&m_Hash) < 0 || !m_Journal->Begin())
	{
		MF_Log("nVault could not recover or open the journal");
		m_Journal.reset();
		return false;
	}
	m_WriteFailed = false;
	m_Open = true;

	return true;
}

bool NVault::Close()
{
	if (!m_Open)
		return false;

	m_Open = false;
	bool flushed = m_Journal->End() && !m_WriteFailed;
	bool saved = _SaveToFile();
	bool ok = saved && m_Journal->Erase();
	if (!flushed || !ok)
		MF_Log("nVault close failed (journal flush %d, snapshot %d, cleanup %d)", flushed, saved, ok);
	m_Journal.reset();
	return flushed && ok;
}

bool NVault::CommitRecord(bool written)
{
	if (written && m_Journal->Flush())
		return true;

	// Never append another record after a potentially partial write.
	m_WriteFailed = true;
	MF_Log("nVault journal write failed. Reopen the vault before writing again.");
	return false;
}

bool NVault::TrySetValue(const char *key, const char *val, time_t stamp)
{
	if (strlen(key) > UINT8_MAX || strlen(val) > UINT16_MAX)
	{
		MF_Log("nVault key or value exceeds the storage limit");
		return false;
	}
	if (m_WriteFailed || (m_Journal && !CommitRecord(m_Journal->Write_Insert(key, val, stamp))))
		return false;

	ArrayInfo info;
	info.value = val;
	info.stamp = stamp;
	return m_Hash.replace(key, info);
}

void NVault::SetValue(const char *key, const char *val)
{
	TrySetValue(key, val, time(nullptr));
}

void NVault::SetValue(const char *key, const char *val, time_t stamp)
{
	TrySetValue(key, val, stamp);
}

bool NVault::TryRemove(const char *key)
{
	if (strlen(key) > UINT8_MAX || m_WriteFailed)
		return false;
	if (m_Journal && !CommitRecord(m_Journal->Write_Remove(key)))
		return false;
	m_Hash.remove(key);
	return true;
}

void NVault::Remove(const char *key)
{
	TryRemove(key);
}

void NVault::Clear()
{
	if (m_WriteFailed || (m_Journal && !CommitRecord(m_Journal->Write_Clear())))
		return;

	m_Hash.clear();
}

size_t NVault::Items()
{
	return m_Hash.elements();
}

size_t NVault::Prune(time_t start, time_t end)
{
	if (m_WriteFailed || (m_Journal && !CommitRecord(m_Journal->Write_Prune(start, end))))
		return 0;

	size_t removed = 0;

	for (StringHashMap<ArrayInfo>::iterator iter = m_Hash.iter(); !iter.empty(); iter.next())
	{
		time_t stamp = iter->value.stamp;
		bool remove = false;

		if (stamp != 0)
		{
			if (start == 0 && end == 0)
				remove = true;
			else if (start == 0 && stamp < end)
				remove = true;
			else if (end == 0 && stamp > start)
				remove = true;
			else if (stamp > start && stamp < end)
				remove = true;

			if (remove)
			{
				iter.erase();
				removed++;
			}
		}
	}

	return removed;
}

void NVault::Touch(const char *key, time_t stamp)
{
	TrySetValue(key, GetValue(key), stamp);
}

bool NVault::GetValue(const char *key, time_t &stamp, char buffer[], size_t len)
{
	ArrayInfo result;

	if (!m_Hash.retrieve(key, &result))
	{
		buffer[0] = '\0';
		return false;
	}

	stamp = result.stamp;
	ke::SafeSprintf(buffer, len, "%s", result.value.c_str());

	return true;
}

IVault *VaultMngr::OpenVault(const char *file)
{
	NVault *pVault;
	//try
	//{
	pVault = new NVault(file);
	
//	} catch (...) {
	if (!pVault->isValid())
	{
		delete pVault;
		pVault = NULL;
	}

	return static_cast<IVault *>(pVault);
}

