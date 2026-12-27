#pragma once
// Game-independent half of the patcher: reads the plugin files and decides what to restore.
// The DLL (main.cpp) and the offline check (tools/check.cpp) both use this file.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace risp
{
	using u8 = std::uint8_t;
	using u32 = std::uint32_t;
	using Bytes = std::vector<u8>;

	// ------------------------------------------------------------------ inflate (compressed records)
	// Small DEFLATE decoder after Mark Adler's puff.c (zlib licence).
	struct Inflate
	{
		const u8*   in;
		std::size_t inLen, inPos = 0;
		u32         bitBuf = 0;
		int         bitCnt = 0;
		Bytes       out;
		bool        bad = false;

		int bits(int need)
		{
			long val = bitBuf;
			while (bitCnt < need) {
				if (inPos >= inLen) {
					bad = true;
					return 0;
				}
				val |= static_cast<long>(in[inPos++]) << bitCnt;
				bitCnt += 8;
			}
			bitBuf = static_cast<u32>(val >> need);
			bitCnt -= need;
			return static_cast<int>(val & ((1L << need) - 1));
		}

		struct Huff
		{
			short count[16]{};
			short symbol[320]{};
		};

		static void build(Huff& h, const short* lengths, int n)
		{
			std::memset(h.count, 0, sizeof(h.count));
			for (int i = 0; i < n; ++i) ++h.count[lengths[i]];
			short offs[16]{};
			for (int len = 1; len < 15; ++len) offs[len + 1] = static_cast<short>(offs[len] + h.count[len]);
			for (int i = 0; i < n; ++i)
				if (lengths[i]) h.symbol[offs[lengths[i]]++] = static_cast<short>(i);
		}

		int decode(const Huff& h)
		{
			int code = 0, first = 0, index = 0;
			for (int len = 1; len <= 15; ++len) {
				code |= bits(1);
				const int count = h.count[len];
				if (code - count < first) return h.symbol[index + (code - first)];
				index += count;
				first = (first + count) << 1;
				code <<= 1;
			}
			bad = true;
			return 0;
		}

		void codes(const Huff& lit, const Huff& dist)
		{
			static constexpr short lens[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
			static constexpr short lext[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
			static constexpr int   dists[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
			static constexpr short dext[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
			while (!bad) {
				int sym = decode(lit);
				if (sym == 256) return;
				if (sym < 256) {
					out.push_back(static_cast<u8>(sym));
					continue;
				}
				sym -= 257;
				if (sym >= 29) {
					bad = true;
					return;
				}
				const int len = lens[sym] + bits(lext[sym]);
				const int d = decode(dist);
				const std::size_t back = static_cast<std::size_t>(dists[d]) + bits(dext[d]);
				if (back > out.size()) {
					bad = true;
					return;
				}
				for (int i = 0; i < len; ++i) out.push_back(out[out.size() - back]);
			}
		}

		bool run()
		{
			int last = 0;
			while (!last && !bad) {
				last = bits(1);
				const int type = bits(2);
				if (type == 0) {
					bitBuf = 0;
					bitCnt = 0;
					if (inPos + 4 > inLen) return false;
					const std::size_t n = in[inPos] | (in[inPos + 1] << 8);
					inPos += 4;
					if (inPos + n > inLen) return false;
					out.insert(out.end(), in + inPos, in + inPos + n);
					inPos += n;
				} else if (type == 1) {
					short lengths[320];
					int   i = 0;
					for (; i < 144; ++i) lengths[i] = 8;
					for (; i < 256; ++i) lengths[i] = 9;
					for (; i < 280; ++i) lengths[i] = 7;
					for (; i < 288; ++i) lengths[i] = 8;
					Huff lit, dist;
					build(lit, lengths, 288);
					for (i = 0; i < 30; ++i) lengths[i] = 5;
					build(dist, lengths, 30);
					codes(lit, dist);
				} else if (type == 2) {
					static constexpr short order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
					short     lengths[320]{};
					const int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
					for (int i = 0; i < ncode; ++i) lengths[order[i]] = static_cast<short>(bits(3));
					Huff code;
					build(code, lengths, 19);
					int index = 0;
					while (index < nlen + ndist && !bad) {
						int sym = decode(code);
						if (sym < 16) {
							lengths[index++] = static_cast<short>(sym);
							continue;
						}
						short value = 0;
						int   repeat;
						if (sym == 16) {
							if (!index) return false;
							value = lengths[index - 1];
							repeat = 3 + bits(2);
						} else if (sym == 17) {
							repeat = 3 + bits(3);
						} else {
							repeat = 11 + bits(7);
						}
						if (index + repeat > nlen + ndist) return false;
						while (repeat--) lengths[index++] = value;
					}
					Huff lit, dist;
					build(lit, lengths, nlen);
					build(dist, lengths + nlen, ndist);
					codes(lit, dist);
				} else {
					return false;
				}
			}
			return !bad;
		}
	};

	inline int inflateFailures = 0;

	// ------------------------------------------------------------------ plugin reading
	struct FormKey
	{
		std::string plugin;  // lower case, the plugin that defines the record
		u32         local = 0;
		auto        operator<=>(const FormKey&) const = default;
	};

	inline std::string lower(std::string_view s)
	{
		std::string r(s);
		for (auto& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return r;
	}

	// Record identity: type + FormKey, or type + editor id for game settings.
	struct RecKey
	{
		std::string type;
		FormKey     form;
		std::string edid;
		auto        operator<=>(const RecKey&) const = default;
	};

	using Fields = std::map<std::string, Bytes>;

	struct Version
	{
		std::string plugin;
		bool        patched = false;  // from one of the mods whose values are being protected
		std::string edid;
		Fields      fields;
	};

	using Database = std::map<RecKey, std::vector<Version>>;

	inline u32 rd32(const u8* p)
	{
		u32 v;
		std::memcpy(&v, p, 4);
		return v;
	}

	inline FormKey resolve(u32 raw, const std::vector<std::string>& masters, const std::string& self)
	{
		const u32 hi = raw >> 24;
		return { hi < masters.size() ? masters[hi] : self, raw & 0xFFFFFF };
	}

	inline std::string keyText(const FormKey& k)
	{
		return k.plugin + "|" + std::to_string(k.local);
	}

	// Splits one record into the named values the patcher understands.
	inline void readFields(const std::string& type, const Bytes& body, const std::vector<std::string>& masters,
		const std::string& self, Version& v)
	{
		std::size_t i = 0;
		u32         big = 0;
		std::set<std::string> spells;
		bool        hasSpells = false;
		auto take = [&](const char* name, const u8* p, std::size_t n) { v.fields[name] = Bytes(p, p + n); };
		while (i + 6 <= body.size()) {
			const std::string_view sig(reinterpret_cast<const char*>(&body[i]), 4);
			std::size_t            n = body[i + 4] | (body[i + 5] << 8);
			i += 6;
			if (sig == "XXXX" && i + 4 <= body.size()) {
				big = rd32(&body[i]);
				i += n;
				continue;
			}
			if (big) {
				n = big;
				big = 0;
			}
			if (i + n > body.size()) break;
			const u8* d = body.data() + i;
			i += n;
			if (sig == "EDID" && n) {
				v.edid.assign(reinterpret_cast<const char*>(d), n - 1);
			} else if (type == "RACE" && sig == "DATA" && n >= 108) {
				for (int s = 0; s < 7; ++s) v.fields["skill" + std::to_string(s)] = Bytes(d + s * 2, d + s * 2 + 2);
				take("heightMale", d + 16, 4);
				take("heightFemale", d + 20, 4);
				take("weightMale", d + 24, 4);
				take("weightFemale", d + 28, 4);
				take("health", d + 36, 4);
				take("magicka", d + 40, 4);
				take("stamina", d + 44, 4);
				take("carryWeight", d + 48, 4);
				take("healthRegen", d + 84, 4);
				take("magickaRegen", d + 88, 4);
				take("staminaRegen", d + 92, 4);
				take("unarmedDamage", d + 96, 4);
				take("unarmedReach", d + 100, 4);
			} else if (type == "RACE" && sig == "SPCT") {
				hasSpells = true;
			} else if (type == "RACE" && sig == "SPLO" && n == 4) {
				hasSpells = true;
				spells.insert(keyText(resolve(rd32(d), masters, self)));
			} else if (type == "ECZN" && sig == "DATA" && n >= 12) {
				take("rank", d + 8, 1);
				take("minLevel", d + 9, 1);
				take("flags", d + 10, 1);
				take("maxLevel", d + 11, 1);
			} else if (type == "GLOB" && sig == "FLTV" && n == 4) {
				take("value", d, 4);
			} else if (type == "GMST" && sig == "DATA" && n == 4) {
				take("value", d, 4);
			} else if (type == "FACT" && sig == "CRVA" && n >= 20) {
				take("arrest", d, 1);
				take("attackOnSight", d + 1, 1);
				take("murder", d + 2, 2);
				take("assault", d + 4, 2);
				take("trespass", d + 6, 2);
				take("pickpocket", d + 8, 2);
				take("stealMult", d + 12, 4);
				take("escape", d + 16, 2);
				take("werewolf", d + 18, 2);
			} else if (type == "NPC_" && sig == "DNAM" && n >= 18) {
				for (int s = 0; s < 18; ++s) v.fields["playerSkill" + std::to_string(s)] = Bytes(d + s, d + s + 1);
			}
		}
		if (type == "RACE" || hasSpells) {
			Bytes b;
			for (auto& s : spells) {
				b.insert(b.end(), s.begin(), s.end());
				b.push_back('\n');
			}
			if (type == "RACE") v.fields["spells"] = std::move(b);
		}
	}

	inline bool wantedType(std::string_view t)
	{
		return t == "RACE" || t == "ECZN" || t == "GLOB" || t == "GMST" || t == "FACT" || t == "NPC_";
	}

	// Reads one plugin. Whole top-level groups of other record types are skipped without being read.
	// only == nullptr: collect every record of the wanted types (used for the protected mods).
	// only != nullptr: collect just the records already in the database.
	inline bool readPlugin(const std::filesystem::path& path, const std::string& name, bool patched, bool onlyKnown, Database& db)
	{
		std::ifstream f(path, std::ios::binary);
		if (!f) return false;
		const std::string self = lower(name);
		u8                head[24];
		if (!f.read(reinterpret_cast<char*>(head), 24) || std::memcmp(head, "TES4", 4) != 0) return false;

		std::vector<std::string> masters;
		Bytes                    hdr(rd32(head + 4));
		if (!f.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()))) return false;
		for (std::size_t i = 0; i + 6 <= hdr.size();) {
			const std::size_t n = hdr[i + 4] | (hdr[i + 5] << 8);
			if (std::memcmp(&hdr[i], "MAST", 4) == 0 && n && i + 6 + n <= hdr.size())
				masters.push_back(lower(std::string_view(reinterpret_cast<const char*>(&hdr[i + 6]), n - 1)));
			i += 6 + n;
		}

		while (f.read(reinterpret_cast<char*>(head), 24)) {
			const u32 size = rd32(head + 4);
			if (std::memcmp(head, "GRUP", 4) == 0) {
				const u32 groupType = rd32(head + 12);
				const std::string_view label(reinterpret_cast<const char*>(head + 8), 4);
				if (groupType == 0 && !wantedType(label)) f.seekg(static_cast<std::streamoff>(size) - 24, std::ios::cur);
				continue;
			}
			const std::string type(reinterpret_cast<const char*>(head), 4);
			const u32         flags = rd32(head + 8);
			const FormKey     form = resolve(rd32(head + 12), masters, self);
			const bool        skip = !wantedType(type) || (type == "NPC_" && !(form.plugin == "skyrim.esm" && form.local == 7));
			if (skip) {
				f.seekg(size, std::ios::cur);
				continue;
			}
			Bytes body(size);
			if (size && !f.read(reinterpret_cast<char*>(body.data()), size)) return false;
			if (flags & 0x40000) {
				if (body.size() < 7) continue;
				Inflate z{ body.data() + 6, body.size() - 6 };  // 4 bytes size + 2 bytes zlib header
				if (!z.run()) {
					++inflateFailures;
					continue;
				}
				body = std::move(z.out);
			}
			Version v;
			v.plugin = name;
			v.patched = patched;
			readFields(type, body, masters, self, v);
			RecKey key{ type, form, {} };
			if (type == "GMST") key = { type, {}, lower(v.edid) };
			if (onlyKnown) {
				auto it = db.find(key);
				if (it != db.end()) it->second.push_back(std::move(v));
			} else {
				db[key].push_back(std::move(v));
			}
		}
		return true;
	}

	// plugins: every active plugin, in load order.
	inline Database load(const std::filesystem::path& dataDir, const std::vector<std::string>& plugins,
		const std::vector<std::string>& prefixes, std::vector<std::string>& unreadable)
	{
		auto isPatched = [&](const std::string& n) {
			const auto l = lower(n);
			return std::any_of(prefixes.begin(), prefixes.end(), [&](const std::string& p) { return !p.empty() && l.starts_with(lower(p)); });
		};
		Database keys;
		for (auto& p : plugins)
			if (isPatched(p)) readPlugin(dataDir / p, p, true, false, keys);
		Database db;
		for (auto& [k, v] : keys) db[k];
		for (auto& p : plugins)
			if (!readPlugin(dataDir / p, p, isPatched(p), true, db)) unreadable.push_back(p);
		return db;
	}

	// ------------------------------------------------------------------ decision
	enum class Verdict
	{
		kRestore,  // a later plugin put back a value from before the mod
		kKeep      // a later plugin set its own value
	};

	struct Change
	{
		RecKey      key;
		std::string edid;
		std::string field;
		Bytes       value;    // the mod's value
		Bytes       current;  // what the load order ends up with
		std::string winner;
		Verdict     verdict;
	};

	inline std::vector<Change> decide(const Database& db)
	{
		std::vector<Change> out;
		for (auto& [key, versions] : db) {
			std::size_t first = versions.size(), last = 0;
			for (std::size_t i = 0; i < versions.size(); ++i)
				if (versions[i].patched) {
					first = std::min(first, i);
					last = i;
				}
			if (first == versions.size() || first == 0) continue;  // not touched, or the mod's own record
			const auto& mod = versions[last];
			const auto& win = versions.back();
			if (win.patched) continue;
			for (auto& [field, value] : mod.fields) {
				std::set<Bytes> before;
				for (std::size_t i = 0; i < first; ++i) {
					auto it = versions[i].fields.find(field);
					if (it != versions[i].fields.end()) before.insert(it->second);
				}
				if (before.empty()) continue;
				// unchanged by the mod: it matches the version the mod was built over
				auto base = versions[first - 1].fields.find(field);
				auto orig = versions.front().fields.find(field);
				if (orig != versions.front().fields.end() && orig->second == value &&
					base != versions[first - 1].fields.end() && base->second == value) continue;
				auto now = win.fields.find(field);
				if (now == win.fields.end() || now->second == value) continue;
				out.push_back({ key, mod.edid, field, value, now->second, win.plugin,
					before.contains(now->second) ? Verdict::kRestore : Verdict::kKeep });
			}
		}
		return out;
	}
}
