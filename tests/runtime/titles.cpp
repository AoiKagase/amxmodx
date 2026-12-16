#include "TitleManager.h"
#include <cassert>
#include <fstream>

int main()
{
	std::string key(511, 'k'), data(2047, 'd');
	std::ofstream file("titles.txt");
	file << "\n\t\n" << key << "\n{\n" << data << "\n}\n";
	file << "discard\n{\n" << std::string(5000, 'x') << "\n}\n";
	file << "MiXeD\n{\nvalid\n}";
	file.close();
	TitleManager titles;
	titles.LoadTitles();
	std::string discard = "discard", mixed = "mixed";
	assert(titles.Lookup(key) && data == titles.Lookup(key));
	assert(!titles.Lookup(discard));
	assert(titles.Lookup(mixed) && !strcmp(titles.Lookup(mixed), "valid"));
	puts("PASS titles");
}
