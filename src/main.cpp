// RiS Auto Patcher: at data load, puts back values from the Roleplaying in Skyrim plugins that a
// later plugin reverted. Nothing is written to disk and nothing goes into the save by this plugin.
#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <spdlog/sinks/basic_file_sink.h>

#ifndef RISP_LEGACY_COMMONLIB
#	include <REX/W32/KERNEL32.h>
#endif

#include "Core.h"

using namespace std::literals;
namespace logger = SKSE::log;

namespace
{
	struct Config
	{
		bool        enabled = true;
		bool        dryRun = false;
		bool        force = false;
		std::string prefix = "RoleRim";
		std::map<std::string, bool> types{ { "RACE", true }, { "ECZN", true }, { "GLOB", true }, { "GMST", true }, { "FACT", true }, { "NPC_", true } };
	};

	std::string trim(std::string s)
	{
		const auto a = s.find_first_not_of(" \t\r\n");
		const auto b = s.find_last_not_of(" \t\r\n");
		return a == std::string::npos ? ""s : s.substr(a, b - a + 1);
	}

	Config ReadConfig()
	{
		Config        c;
		std::ifstream f("Data/SKSE/Plugins/RiSPatcher.ini");
		for (std::string line; std::getline(f, line);) {
			const auto eq = line.find('=');
			if (eq == std::string::npos || trim(line).starts_with(';')) continue;
			const auto key = risp::lower(trim(line.substr(0, eq)));
			const auto value = trim(line.substr(eq + 1));
			const bool on = value == "1" || risp::lower(value) == "true";
			if (key == "benabled") c.enabled = on;
			else if (key == "bdryrun") c.dryRun = on;
			else if (key == "bforce") c.force = on;
			else if (key == "spluginprefix") c.prefix = value;
			else if (key == "braces") c.types["RACE"] = on;
			else if (key == "bencounterzones") c.types["ECZN"] = on;
			else if (key == "bglobals") c.types["GLOB"] = on;
			else if (key == "bgamesettings") c.types["GMST"] = on;
			else if (key == "bfactions") c.types["FACT"] = on;
			else if (key == "bplayer") c.types["NPC_"] = on;
		}
		return c;
	}

	template <class T>
	T As(const risp::Bytes& b)
	{
		T v{};
		std::memcpy(&v, b.data(), (std::min)(sizeof(T), b.size()));
		return v;
	}

	template <class T>
	T* Find(const risp::FormKey& k)
	{
		return RE::TESDataHandler::GetSingleton()->LookupForm<T>(k.local, k.plugin);
	}

	bool ApplyRace(RE::TESRace* race, const std::string& field, const risp::Bytes& v)
	{
		auto& d = race->data;
		if (field.starts_with("skill")) {
			const int i = std::stoi(field.substr(5));
			d.skillBoosts[i].skill = static_cast<RE::ActorValue>(v[0]);
			d.skillBoosts[i].bonus = v[1];
		} else if (field == "heightMale") d.height[RE::SEXES::kMale] = As<float>(v);
		else if (field == "heightFemale") d.height[RE::SEXES::kFemale] = As<float>(v);
		else if (field == "weightMale") d.weight[RE::SEXES::kMale] = As<float>(v);
		else if (field == "weightFemale") d.weight[RE::SEXES::kFemale] = As<float>(v);
		else if (field == "health") d.startingHealth = As<float>(v);
		else if (field == "magicka") d.startingMagicka = As<float>(v);
		else if (field == "stamina") d.startingStamina = As<float>(v);
		else if (field == "carryWeight") d.baseCarryWeight = As<float>(v);
		else if (field == "healthRegen") d.healthRegen = As<float>(v);
		else if (field == "magickaRegen") d.magickaRegen = As<float>(v);
		else if (field == "staminaRegen") d.staminaRegen = As<float>(v);
		else if (field == "unarmedDamage") d.unarmedDamage = As<float>(v);
		else if (field == "unarmedReach") d.unarmedReach = As<float>(v);
		else if (field == "spells") {
			auto* list = race->actorEffects;
			if (!list) return false;
			std::vector<RE::SpellItem*> wanted;
			std::string                 text(v.begin(), v.end());
			for (std::size_t pos = 0, end; (end = text.find('\n', pos)) != std::string::npos; pos = end + 1) {
				const auto line = text.substr(pos, end - pos);
				const auto bar = line.find('|');
				const risp::FormKey key{ line.substr(0, bar), static_cast<std::uint32_t>(std::stoul(line.substr(bar + 1))) };
				auto* spell = Find<RE::SpellItem>(key);
				if (!spell) {
					logger::warn("  spell {:X} from {} not found, race spells left alone", key.local, key.plugin);
					return false;
				}
				wanted.push_back(spell);
			}
			std::vector<RE::SpellItem*> current(list->spells, list->spells + list->numSpells);
			if (!current.empty()) list->RemoveSpells(current);
			if (!wanted.empty()) list->AddSpells(wanted);
		} else {
			return false;
		}
		return true;
	}

	bool Apply(const risp::Change& c)
	{
		const auto& f = c.field;
		const auto& v = c.value;
		if (c.key.type == "RACE") {
			auto* race = Find<RE::TESRace>(c.key.form);
			return race && ApplyRace(race, f, v);
		}
		if (c.key.type == "ECZN") {
			auto* z = Find<RE::BGSEncounterZone>(c.key.form);
			if (!z) return false;
			if (f == "rank") z->data.ownerRank = As<std::int8_t>(v);
			else if (f == "minLevel") z->data.minLevel = As<std::int8_t>(v);
			else if (f == "maxLevel") z->data.maxLevel = As<std::int8_t>(v);
			else if (f == "flags") z->data.flags = static_cast<RE::ENCOUNTER_ZONE_DATA::Flag>(v[0]);
			else return false;
			return true;
		}
		if (c.key.type == "GLOB") {
			auto* g = Find<RE::TESGlobal>(c.key.form);
			if (!g) return false;
			g->value = As<float>(v);
			return true;
		}
		if (c.key.type == "GMST") {
			auto* s = RE::GameSettingCollection::GetSingleton()->GetSetting(c.edid.c_str());
			if (!s || c.edid.empty()) return false;
			switch (std::tolower(static_cast<unsigned char>(c.edid[0]))) {
			case 'f': s->data.f = As<float>(v); return true;
			case 'i': s->data.i = As<std::int32_t>(v); return true;
			case 'u': s->data.u = As<std::uint32_t>(v); return true;
			case 'b': s->data.b = As<std::uint32_t>(v) != 0; return true;
			default: return false;  // strings are left alone
			}
		}
		if (c.key.type == "FACT") {
			auto* faction = Find<RE::TESFaction>(c.key.form);
			if (!faction) return false;
			auto& x = faction->crimeData.crimevalues;
			if (f == "arrest") x.arrest = v[0] != 0;
			else if (f == "attackOnSight") x.attackOnSight = v[0] != 0;
			else if (f == "murder") x.murderCrimeGold = As<std::uint16_t>(v);
			else if (f == "assault") x.assaultCrimeGold = As<std::uint16_t>(v);
			else if (f == "trespass") x.trespassCrimeGold = As<std::uint16_t>(v);
			else if (f == "pickpocket") x.pickpocketCrimeGold = As<std::uint16_t>(v);
			else if (f == "stealMult") x.stealCrimeGoldMult = As<float>(v);
			else if (f == "escape") x.escapeCrimeGold = As<std::uint16_t>(v);
			else if (f == "werewolf") x.werewolfCrimeGold = As<std::uint16_t>(v);
			else return false;
			return true;
		}
		if (c.key.type == "NPC_" && f.starts_with("playerSkill")) {
			auto* npc = RE::TESForm::LookupByID<RE::TESNPC>(0x7);
			if (!npc) return false;
			npc->playerSkills.values[std::stoi(f.substr(11))] = v[0];
			return true;
		}
		return false;
	}

	std::filesystem::path DataDir()
	{
		wchar_t exe[1024]{};
		#ifdef RISP_LEGACY_COMMONLIB
#	undef GetModuleFileName
		SKSE::WinAPI::GetModuleFileName(nullptr, exe, 1024);
#else
		REX::W32::GetModuleFileNameW(nullptr, exe, 1024);
#endif
		return std::filesystem::path(exe).parent_path() / "Data";
	}

	std::vector<std::string> ActivePlugins()
	{
		std::vector<std::string> out;
		for (auto* file : RE::TESDataHandler::GetSingleton()->files)
			if (file && file->compileIndex != 0xFF) out.emplace_back(file->fileName);
		return out;
	}

	void Run()
	{
		const auto cfg = ReadConfig();
		if (!cfg.enabled) {
			logger::info("disabled in RiSPatcher.ini");
			return;
		}
		const auto plugins = ActivePlugins();
		std::vector<std::string> unreadable;
		const auto db = risp::load(DataDir(), plugins, { cfg.prefix }, unreadable);
		for (auto& p : unreadable) logger::warn("could not read {}", p);
		if (risp::inflateFailures) logger::warn("{} compressed records could not be unpacked", risp::inflateFailures);
		if (db.empty()) {
			logger::info("no {}* plugins active, nothing to do", cfg.prefix);
			return;
		}

		int restored = 0, kept = 0, failed = 0;
		for (auto& c : risp::decide(db)) {
			const auto on = cfg.types.find(c.key.type);
			if (on == cfg.types.end() || !on->second) continue;
			const auto what = c.edid + " (" + c.key.type + ") " + c.field;
			if (c.verdict == risp::Verdict::kKeep && !cfg.force) {
				++kept;
				logger::info("kept    {}: {} sets its own value", what, c.winner);
				continue;
			}
			if (cfg.dryRun) {
				++restored;
				logger::info("would restore {} over {}", what, c.winner);
			} else if (Apply(c)) {
				++restored;
				logger::info("restored {} over {}", what, c.winner);
			} else {
				++failed;
				logger::warn("could not restore {} over {}", what, c.winner);
			}
		}
		logger::info("done: {} plugins read, {} records watched, {} {}, {} left as a later plugin set them, {} failed",
			plugins.size(), db.size(), restored, cfg.dryRun ? "would be restored" : "restored", kept, failed);
	}

	void InitializeLog()
	{
		auto path = logger::log_directory();
		if (!path) return;
		*path /= "RiSPatcher.log"sv;
		auto log = std::make_shared<spdlog::logger>("global log"s, std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v"s);
	}

	void OnMessage(SKSE::MessagingInterface::Message* message)
	{
		if (message->type == SKSE::MessagingInterface::kDataLoaded) {
			Run();
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
	SKSE::Init(skse);
	InitializeLog();
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	logger::info("RiS Auto Patcher loaded");
	return true;
}
