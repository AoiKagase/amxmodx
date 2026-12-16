// Run in a fresh temporary directory.
#include "amxxmodule.h"
#include "NVault.h"
#include "SqliteDriver.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>

int main()
{
	namespace fs = std::filesystem;
	assert(fs::is_empty("data"));
	fs::current_path("data");
	NVault vault("test.vault");
	for (int i = 0; i < 1000; ++i)
	{
		assert(vault.Open());
		vault.SetValue("key", "original");
		assert(vault.Close());
	}
	assert(vault.Open());
	std::string key(255, 'k'), value(65535, 'v');
	assert(vault.TrySetValue(key.c_str(), value.c_str(), 1));
	assert(!vault.TrySetValue((key + "x").c_str(), "bad", 1));
	assert(!vault.TrySetValue(key.c_str(), (value + "x").c_str(), 1));
	assert(!vault.TryRemove((key + "x").c_str()));
	vault.SetValue("key", "recovered");
	vault.Touch("key", 123);
	vault.Touch("new", 456);
	fs::create_directory("test.vault.tmp");
	assert(!vault.Close());
	assert(fs::exists("test.journal"));
	fs::remove("test.vault.tmp");
	fs::copy_file("test.vault", "backup.vault");
	NVault backup("backup.vault");
	assert(backup.Open() && !strcmp(backup.GetValue("key"), "original"));
	assert(backup.Close());
	assert(vault.Open() && !strcmp(vault.GetValue("key"), "recovered"));
	assert(value == vault.GetValue(key.c_str()));
	time_t stamp;
	char buffer[32];
	assert(vault.GetValue("key", stamp, buffer, sizeof(buffer)) && stamp == 123);
	assert(vault.GetValue("new", stamp, buffer, sizeof(buffer)) && stamp == 456 && !buffer[0]);
	assert(vault.Close());
	std::ofstream("test.journal", std::ios::binary).put(Journal_Insert);
	assert(!vault.Open() && fs::file_size("test.journal") == 1);
	NVault bulk("bulk.vault");
	assert(bulk.Open());
	auto writeStart = std::chrono::steady_clock::now();
	for (int i = 0; i < 10000; ++i)
		bulk.SetValue("key", "value");
	auto writeEnd = std::chrono::steady_clock::now();
	assert(bulk.Close());
	printf("BENCH journal %.2f ms\n", std::chrono::duration<double, std::milli>(writeEnd - writeStart).count());
	puts("PASS vault");

	using namespace SourceMod;
	SqliteDriver driver;
	DatabaseInfo config;
	config.database = "test.db";
	char error[256];
	int code;
	auto db = driver.Connect(&config, &code, error, sizeof(error));
	assert(db);
	QueryInfo info = {};
	auto query = db->PrepareQuery("SELECT * FROM missing_table");
	assert(!query->Execute(&info, error, sizeof(error)));
	auto baseline = sqlite3_memory_used();
	for (int i = 0; i < 10000; ++i)
		assert(!query->Execute(&info, i % 2 ? error : nullptr, sizeof(error)));
	assert(sqlite3_memory_used() <= baseline + 4096);
	query->FreeHandle();
	sqlite3 *other;
	assert(sqlite3_open(config.database, &other) == SQLITE_OK);
	assert(sqlite3_exec(other, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
	query = db->PrepareQuery("CREATE TABLE example(id INTEGER)");
	auto start = std::chrono::steady_clock::now();
	assert(!query->Execute(&info, error, sizeof(error)) && info.errorcode == SQLITE_BUSY);
	auto elapsed = std::chrono::steady_clock::now() - start;
	printf("BENCH sync busy %.2f ms\n", std::chrono::duration<double, std::milli>(elapsed).count());
	assert(elapsed < std::chrono::seconds(1));
	query->FreeHandle();
	db->FreeHandle();
	db = driver.ConnectWorker(&config, &code, error, sizeof(error));
	assert(db);
	query = db->PrepareQuery("CREATE TABLE example(id INTEGER)");
	start = std::chrono::steady_clock::now();
	assert(!query->Execute(&info, error, sizeof(error)) && info.errorcode == SQLITE_BUSY);
	elapsed = std::chrono::steady_clock::now() - start;
	assert(elapsed >= std::chrono::seconds(4) && elapsed < std::chrono::seconds(10));
	sqlite3_close(other);
	query->FreeHandle();
	db->FreeHandle();
	puts("PASS SQLite");
}
