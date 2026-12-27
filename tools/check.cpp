// Offline run of the patcher's decisions against a real load order (nothing is written).
// check.exe <list.txt>   where each line is "<plugin name>\t<full path>", in load order
#include <cstdio>
#include <iostream>

#include "../src/Core.h"

int main(int argc, char** argv)
{
	if (argc < 2) return 2;
	std::ifstream                       list(argv[1]);
	std::vector<std::string>            names;
	std::map<std::string, std::string>  paths;
	for (std::string line; std::getline(list, line);) {
		const auto tab = line.find('\t');
		if (tab == std::string::npos) continue;
		names.push_back(line.substr(0, tab));
		paths[names.back()] = line.substr(tab + 1);
	}
	// same two passes as risp::load, with a path per plugin instead of one Data folder
	auto patched = [](const std::string& n) { return risp::lower(n).starts_with("rolerim"); };
	risp::Database keys, db;
	for (auto& n : names)
		if (patched(n)) risp::readPlugin(paths[n], n, true, false, keys);
	for (auto& [k, v] : keys) db[k];
	int unreadable = 0;
	for (auto& n : names)
		if (!risp::readPlugin(paths[n], n, patched(n), true, db)) ++unreadable;

	const auto changes = risp::decide(db);
	std::map<std::string, int> types;
	for (auto& [k, v] : db) ++types[k.type];
	for (auto& [t, c] : types) std::printf("records %s %d\n", t.c_str(), c);
	std::printf("plugins %zu unreadable %d inflate failures %d\n", names.size(), unreadable, risp::inflateFailures);
	for (auto& c : changes)
		std::printf("%s %s %s %s <- %s\n", c.verdict == risp::Verdict::kRestore ? "RESTORE" : "keep", c.key.type.c_str(),
			c.edid.c_str(), c.field.c_str(), c.winner.c_str());
}
