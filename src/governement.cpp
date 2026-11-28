#include "governement.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <random>
#include <sstream>

namespace sea {
namespace {

// The theatre map. Codes are grouped instead of listed one per line so the whole world fits on
// a screen: each string is an ISO2 roster, parsed once into a lookup table.
struct RegionGroup {
  const char* codes;
  Region region;
};

const RegionGroup kCountryGroups[] = {
    {"AL AD AT BA BE BG BY CH CY CZ DE DK EE ES FI FO FR GB GG GI GR HR HU IE IM IS IT JE LI "
     "LT LU LV MC MD ME MK MT NL NO PL PT RO RS RU SE SI SK SM UA VA XR",
     Region::Europe},
    {"BM CA GL PM US", Region::NorthAmerica},
    {"AG AR AW BB BQ BR BS BZ CL CO CR CU CW DM DO EC FK GD GF GP GS GT GY HN HT JM KN KY LC MQ "
     "MX NI PA PE PR PY SR SV SX TC TT UY VC VE VG VI",
     Region::LatinAmerica},
    {"AO BF BI BJ BW CD CF CG CI CM CV DJ DZ EG EH ER ET GA GH GM GN GQ GW KE KM LR LS LY MA MG "
     "ML MR MU MW MZ NA NE NG RE RW SC SD SH SL SN SO SS ST SZ TD TG TN TZ UG YT ZA ZM ZW",
     Region::Africa},
    {"AE AM AZ BH GE IL IQ IR JO KW LB OM PS QA SA SY TR YE", Region::MiddleEast},
    {"AF BD BT IN LK MV NP PK", Region::SouthAsia},
    {"CN HK JP KP KR MN MO TW", Region::EastAsia},
    {"BN ID KH LA MM MY PH SG TH TL VN", Region::SoutheastAsia},
    {"AQ AS AU CC CK CX FJ FM GU KI MH MP NC NF NR NU NZ PF PG PN PW QM QW SB TO TV VU WF WS XU",
     Region::Oceania},
};

const std::unordered_map<std::string, Region>& countryRegionTable() {
  static const std::unordered_map<std::string, Region> table = [] {
    std::unordered_map<std::string, Region> out;
    for (const RegionGroup& group : kCountryGroups) {
      std::istringstream stream(group.codes);
      std::string code;
      while (stream >> code) out.emplace(code, group.region);
    }
    return out;
  }();
  return table;
}

std::string upper(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return text;
}

/// Country names in the naval catalogue that are not the flag nation's own name.
struct CountryAlias {
  const char* name;
  const char* iso2;
};

const CountryAlias kAliases[] = {
    {"EX-USSR", "RU"},      {"EX-YUGOSLAVIA", "RS"}, {"EX-EAST GERMANY", "DE"},
    {"SOUTH KOREA", "KR"},  {"NORTH KOREA", "KP"},   {"UNITED STATES OF AMERICA", "US"},
    {"UNITED KINGDOM", "GB"}, {"RUSSIA", "RU"},      {"TURKEY", "TR"},
    {"IRAN", "IR"},         {"TAIWAN", "TW"},        {"HONG KONG", "HK"},
    {"VIET NAM", "VN"},     {"BRUNEI DARUSSALAM", "BN"}, {"UNITED ARAB EMIRATES", "AE"},
};

Region defaultRegion() { return Region::Europe; }

// --- Name pools ---------------------------------------------------------------
// A cabinet is drawn from one theatre, so the names are drawn from that theatre too. They are
// deliberately short lists: the point is that a minister reads as belonging to the region, not
// that the game contains a census.

struct NamePool {
  std::vector<const char*> given;
  std::vector<const char*> family;
};

NamePool poolFor(Region region) {
  switch (region) {
    case Region::NorthAmerica:
      return {{"Marcus", "Diane", "Cole", "Harper", "Ruth", "Dean", "Sylvia", "Grant"},
              {"Whitfield", "Calloway", "Brennan", "Hale", "Sinclair", "Mercer", "Ashford",
               "Keller"}};
    case Region::LatinAmerica:
      return {{"Rafael", "Camila", "Tomas", "Isabel", "Diego", "Lucia", "Mateo", "Valentina"},
              {"Carvallo", "Ferreira", "Montenegro", "Salazar", "Ibarra", "Duarte", "Vargas",
               "Peralta"}};
    case Region::Africa:
      return {{"Kwame", "Naledi", "Ibrahim", "Amara", "Sipho", "Fatima", "Chidi", "Zanele"},
              {"Mensah", "Dlamini", "Okafor", "Abadi", "Moussa", "Nkosi", "Traore", "Bekele"}};
    case Region::MiddleEast:
      return {{"Rashid", "Leila", "Yusuf", "Nadia", "Omar", "Sana", "Karim", "Dalia"},
              {"al-Haddad", "Nasser", "Farouk", "Khalil", "Rahimi", "Hakim", "Saleh", "Aziz"}};
    case Region::SouthAsia:
      return {{"Arjun", "Priya", "Rohan", "Meera", "Farhan", "Ananya", "Vikram", "Noor"},
              {"Raghavan", "Chandran", "Iyer", "Malik", "Sen", "Bose", "Qureshi", "Nair"}};
    case Region::EastAsia:
      return {{"Wei", "Mei", "Haruto", "Aiko", "Min-jun", "Seo-yeon", "Jian", "Lin"},
              {"Chen", "Watanabe", "Kim", "Nakamura", "Zhao", "Park", "Tanaka", "Liu"}};
    case Region::SoutheastAsia:
      return {{"Andi", "Mai", "Rizal", "Siti", "Thanh", "Ayu", "Bao", "Linh"},
              {"Santos", "Nguyen", "Rahman", "Tan", "Pham", "Wirawan", "Lim", "Chai"}};
    case Region::Oceania:
      return {{"Jack", "Aroha", "Tane", "Ellie", "Wiremu", "Moana", "Lachlan", "Sienna"},
              {"Hughes", "Taufa", "Ngata", "Barlow", "Sefton", "Rangi", "Marshall",
               "Kelekolio"}};
    case Region::Europe:
    default:
      return {{"Edouard", "Ingrid", "Matteo", "Anneke", "Karl", "Sofia", "Lukas", "Marta"},
              {"Delacroix", "Lindqvist", "Rossi", "van Dijk", "Brandt", "Kovac", "Navarro",
               "Bauer"}};
  }
}

// --- Trait roster -------------------------------------------------------------

const std::vector<TraitInfo> kTraits = {
    {"mercantile", "Mercantile", "Trade revenue", TraitEffect::Trade, 0.012},
    {"economist", "Economist", "Trade revenue", TraitEffect::Trade, 0.015},
    {"corrupt", "Corrupt", "Trade revenue", TraitEffect::Trade, -0.010},
    {"gunnery", "Gunnery", "Naval damage", TraitEffect::Damage, 0.010},
    {"veteran", "Veteran", "Naval damage", TraitEffect::Damage, 0.014},
    {"shipwright", "Shipwright", "Naval defence", TraitEffect::Defence, 0.012},
    {"cautious", "Cautious", "Naval defence", TraitEffect::Defence, 0.009},
    {"reformer", "Reformer", "Research", TraitEffect::Research, 0.020},
    {"orator", "Orator", "Solidarity", TraitEffect::Solidarity, 0.010},
    {"zealot", "Zealot", "Solidarity", TraitEffect::Solidarity, 0.014},
};

double clampFraction(double value, double low, double high) {
  return std::max(low, std::min(high, value));
}

/// The competence a portfolio holder brings to their own brief. 50 is an ordinary minister;
/// the swing is a few points either way, never a transformation.
double officeBase(Office office, int competence, double scale) {
  return (static_cast<double>(competence) - 50.0) / 50.0 * scale;
}

double memberTraitBonus(const GovernmentMember& member, TraitEffect kind) {
  double total = 0.0;
  for (const auto& entry : member.traits) {
    const TraitInfo* info = traitInfo(entry.first);
    if (info == nullptr || info->kind != kind) continue;
    total += traitMultiplier(entry.first, entry.second);
  }
  return total;
}

GovernmentMember makeMember(Office office, int id, Region region, const std::string& flagIso2,
                            const Catalog& catalog, const std::vector<std::string>& regionCodes,
                            std::mt19937& rng) {
  GovernmentMember member;
  member.id = id;
  member.office = office;
  member.region = region;

  // Most ministers come from the flag nation; a minority from a neighbour in the same theatre,
  // which is what keeps the cabinet unmistakably regional rather than national.
  std::string country = flagIso2;
  if (!regionCodes.empty() && (rng() % 100) < 35) {
    country = regionCodes[rng() % regionCodes.size()];
  }
  member.countryIso2 = country;
  member.nationality = catalog.countryNameFor(country);
  if (member.nationality.empty()) member.nationality = catalog.countryNameFor(flagIso2);
  if (member.nationality.empty()) member.nationality = regionName(region);

  const NamePool pool = poolFor(region);
  member.name = pool.given[rng() % pool.given.size()];
  member.surname = pool.family[rng() % pool.family.size()];

  // The head of government is drawn from the more capable half of the pool, so the cabinet
  // reads as a government rather than a random draw of four equals.
  member.competence = 42 + static_cast<int>(rng() % 44);
  if (office == Office::Leader) member.competence = std::max(member.competence, 55);

  const int traitCount = 1 + static_cast<int>(rng() % 3);
  std::vector<size_t> order(kTraits.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::shuffle(order.begin(), order.end(), rng);
  for (int i = 0; i < traitCount; ++i) {
    const TraitInfo& info = kTraits[order[static_cast<size_t>(i)]];
    member.traits[info.id] = 1 + static_cast<int>(rng() % 5);
  }

  member.salary = 70 + member.competence;
  member.appointmentCost = 600 + member.competence * 8;
  return member;
}

}  // namespace

const char* regionName(Region region) {
  switch (region) {
    case Region::Europe:
      return "Europe";
    case Region::NorthAmerica:
      return "North America";
    case Region::LatinAmerica:
      return "Latin America";
    case Region::Africa:
      return "Africa";
    case Region::MiddleEast:
      return "Middle East";
    case Region::SouthAsia:
      return "South Asia";
    case Region::EastAsia:
      return "East Asia";
    case Region::SoutheastAsia:
      return "Southeast Asia";
    case Region::Oceania:
      return "Oceania";
    case Region::Count:
      break;
  }
  return "Unknown";
}

const char* regionTag(Region region) {
  switch (region) {
    case Region::Europe:
      return "EUR";
    case Region::NorthAmerica:
      return "NAM";
    case Region::LatinAmerica:
      return "LAM";
    case Region::Africa:
      return "AFR";
    case Region::MiddleEast:
      return "MEA";
    case Region::SouthAsia:
      return "SAS";
    case Region::EastAsia:
      return "EAS";
    case Region::SoutheastAsia:
      return "SEA";
    case Region::Oceania:
      return "OCE";
    case Region::Count:
      break;
  }
  return "---";
}

const char* regionWaters(Region region) {
  switch (region) {
    case Region::Europe:
      return "North Atlantic, Mediterranean and Baltic approaches";
    case Region::NorthAmerica:
      return "The Atlantic seaboard, the Gulf and the Great Lakes";
    case Region::LatinAmerica:
      return "The Caribbean, the Plate and the South Pacific rim";
    case Region::Africa:
      return "The Cape route, the Gulf of Guinea and the Red Sea";
    case Region::MiddleEast:
      return "Suez, the Gulf and the Arabian Sea";
    case Region::SouthAsia:
      return "The Indian Ocean rim, from Karachi to Colombo";
    case Region::EastAsia:
      return "The Yellow Sea, the Japanese chain and the China coast";
    case Region::SoutheastAsia:
      return "Malacca, the Java Sea and the western Pacific";
    case Region::Oceania:
      return "The Coral, Tasman and central Pacific basins";
    case Region::Count:
      break;
  }
  return "";
}

Region regionForCountryIso2(const std::string& iso2) {
  if (iso2.empty()) return defaultRegion();
  const auto& table = countryRegionTable();
  const auto found = table.find(upper(iso2));
  return found == table.end() ? defaultRegion() : found->second;
}

Region regionForCountryName(const Catalog& catalog, const std::string& name) {
  const std::string key = upper(name);
  for (const CountryAlias& alias : kAliases) {
    if (key == alias.name) return regionForCountryIso2(alias.iso2);
  }
  const std::string iso2 = catalog.iso2ForCountryName(name);
  if (!iso2.empty()) return regionForCountryIso2(iso2);

  // The catalogue's names and the naval catalogue's names do not always agree ("United States"
  // against "United States of America"), so a partial match is the last attempt before the
  // default. It is only reached for names the alias table missed.
  for (const auto& entry : catalog.countryNames()) {
    if (upper(entry.second).find(key) != std::string::npos) {
      return regionForCountryIso2(entry.first);
    }
  }
  return defaultRegion();
}

const std::vector<std::string>& preferredNations(Region region) {
  static const std::vector<std::string> kEurope{"GB", "FR", "ES", "NL", "DE", "IT", "RU", "NO"};
  static const std::vector<std::string> kNorthAmerica{"US", "CA"};
  static const std::vector<std::string> kLatinAmerica{"BR", "AR", "CL", "MX", "CO", "PE", "VE"};
  static const std::vector<std::string> kAfrica{"ZA", "NG", "EG", "MA", "DZ", "KE", "AO"};
  static const std::vector<std::string> kMiddleEast{"TR", "SA", "AE", "IR", "IL", "QA", "OM"};
  static const std::vector<std::string> kSouthAsia{"IN", "PK", "BD", "LK"};
  static const std::vector<std::string> kEastAsia{"CN", "JP", "KR", "TW"};
  static const std::vector<std::string> kSoutheastAsia{"ID", "SG", "MY", "PH", "TH", "VN"};
  static const std::vector<std::string> kOceania{"AU", "NZ", "PG", "FJ"};
  static const std::vector<std::string> kNone;

  switch (region) {
    case Region::Europe:
      return kEurope;
    case Region::NorthAmerica:
      return kNorthAmerica;
    case Region::LatinAmerica:
      return kLatinAmerica;
    case Region::Africa:
      return kAfrica;
    case Region::MiddleEast:
      return kMiddleEast;
    case Region::SouthAsia:
      return kSouthAsia;
    case Region::EastAsia:
      return kEastAsia;
    case Region::SoutheastAsia:
      return kSoutheastAsia;
    case Region::Oceania:
      return kOceania;
    case Region::Count:
      break;
  }
  return kNone;
}

const char* officeName(Office office) {
  switch (office) {
    case Office::Leader:
      return "Head of Government";
    case Office::Economy:
      return "Economy";
    case Office::Navy:
      return "Navy";
    case Office::Interior:
      return "Interior";
    case Office::Count:
      break;
  }
  return "Office";
}

const char* officeTitle(Office office) {
  switch (office) {
    case Office::Leader:
      return "First Minister";
    case Office::Economy:
      return "Minister of the Economy";
    case Office::Navy:
      return "Minister of the Navy";
    case Office::Interior:
      return "Minister of the Interior";
    case Office::Count:
      break;
  }
  return "Minister";
}

const char* officeDuty(Office office) {
  switch (office) {
    case Office::Leader:
      return "Holds the coalition together and raises home-region solidarity.";
    case Office::Economy:
      return "Reads the freight books; sets the trade revenue of every crossing.";
    case Office::Navy:
      return "Signs the gunnery and armour programmes of the fleet.";
    case Office::Interior:
      return "Runs the research stations and the ports' own administration.";
    case Office::Count:
      break;
  }
  return "";
}

const std::vector<TraitInfo>& governmentTraits() { return kTraits; }

const TraitInfo* traitInfo(const std::string& id) {
  for (const TraitInfo& info : kTraits) {
    if (id == info.id) return &info;
  }
  return nullptr;
}

double traitMultiplier(const std::string& id, int points) {
  const TraitInfo* info = traitInfo(id);
  if (info == nullptr) return 0.0;
  return info->perPoint * static_cast<double>(std::max(0, points));
}

int GovernmentMember::traitValue(const std::string& id) const {
  const auto found = traits.find(id);
  return found == traits.end() ? 0 : found->second;
}

const GovernmentMember* Government::memberFor(Office office) const {
  for (const GovernmentMember& member : members_) {
    if (member.office == office) return &member;
  }
  return nullptr;
}

double Government::tradeBonus() const {
  double total = 0.0;
  for (const GovernmentMember& member : members_) {
    if (member.office == Office::Economy) total += officeBase(member.office, member.competence, 0.04);
    total += memberTraitBonus(member, TraitEffect::Trade);
  }
  return clampFraction(total, -0.20, 0.45);
}

double Government::damageBonus() const {
  double total = 0.0;
  for (const GovernmentMember& member : members_) {
    if (member.office == Office::Navy) total += officeBase(member.office, member.competence, 0.03);
    total += memberTraitBonus(member, TraitEffect::Damage);
  }
  return clampFraction(total, -0.10, 0.30);
}

double Government::defenceBonus() const {
  double total = 0.0;
  for (const GovernmentMember& member : members_) {
    if (member.office == Office::Navy) total += officeBase(member.office, member.competence, 0.02);
    total += memberTraitBonus(member, TraitEffect::Defence);
  }
  return clampFraction(total, -0.10, 0.30);
}

double Government::researchBonus() const {
  double total = 0.0;
  for (const GovernmentMember& member : members_) {
    if (member.office == Office::Interior) total += officeBase(member.office, member.competence, 0.04);
    total += memberTraitBonus(member, TraitEffect::Research);
  }
  return clampFraction(total, -0.20, 0.60);
}

double Government::solidarity() const {
  double total = 1.0;
  for (const GovernmentMember& member : members_) {
    if (member.office == Office::Leader) total += officeBase(member.office, member.competence, 0.06);
    total += memberTraitBonus(member, TraitEffect::Solidarity);
  }
  return clampFraction(total, 0.75, 1.35);
}

void Government::setRegion(Region region, const std::string& countryIso2,
                           const std::string& countryName) {
  region_ = region;
  countryIso2_ = upper(countryIso2);
  countryName_ = countryName;
}

void Government::setMembers(std::vector<GovernmentMember> members) {
  members_ = std::move(members);
}

void Government::setMember(GovernmentMember member) {
  for (GovernmentMember& existing : members_) {
    if (existing.office != member.office) continue;
    existing = std::move(member);
    return;
  }
  members_.push_back(std::move(member));
}

Government formGovernment(Region region, const std::string& countryIso2, const Catalog& catalog,
                          unsigned seed) {
  Government government;
  std::string iso2 = upper(countryIso2);
  if (iso2.empty()) {
    const std::vector<std::string>& preferred = preferredNations(region);
    for (const std::string& candidate : preferred) {
      if (!catalog.countryNameFor(candidate).empty()) {
        iso2 = candidate;
        break;
      }
    }
  }
  if (iso2.empty()) iso2 = "FR";
  std::string countryName = catalog.countryNameFor(iso2);
  if (countryName.empty()) countryName = regionName(region);
  government.setRegion(region, iso2, countryName);

  // Every country the catalogue knows inside the theatre, so a minister can be a neighbour.
  std::vector<std::string> regionCodes;
  for (const auto& entry : catalog.countryNames()) {
    if (regionForCountryIso2(entry.first) == region) regionCodes.push_back(entry.first);
  }
  std::sort(regionCodes.begin(), regionCodes.end());

  std::mt19937 rng(seed);
  std::vector<GovernmentMember> members;
  members.reserve(kOfficeCount);
  for (int i = 0; i < kOfficeCount; ++i) {
    members.push_back(makeMember(static_cast<Office>(i), i + 1, region, iso2, catalog, regionCodes,
                                 rng));
  }
  government.setMembers(std::move(members));
  return government;
}

std::string memberEffect(const GovernmentMember& member) {
  const double trade =
      (member.office == Office::Economy ? officeBase(member.office, member.competence, 0.04) : 0.0) +
      memberTraitBonus(member, TraitEffect::Trade);
  const double damage =
      (member.office == Office::Navy ? officeBase(member.office, member.competence, 0.03) : 0.0) +
      memberTraitBonus(member, TraitEffect::Damage);
  const double defence =
      (member.office == Office::Navy ? officeBase(member.office, member.competence, 0.02) : 0.0) +
      memberTraitBonus(member, TraitEffect::Defence);
  const double research =
      (member.office == Office::Interior ? officeBase(member.office, member.competence, 0.04)
                                         : 0.0) +
      memberTraitBonus(member, TraitEffect::Research);
  const double solidarity =
      (member.office == Office::Leader ? officeBase(member.office, member.competence, 0.06) : 0.0) +
      memberTraitBonus(member, TraitEffect::Solidarity);

  auto append = [](std::string& out, const char* label, double value) {
    if (std::fabs(value) < 0.0005) return;
    if (!out.empty()) out += "  |  ";
    out += label;
    out += value >= 0.0 ? " +" : " ";
    const int percent = static_cast<int>(std::lround(value * 1000.0));
    out += std::to_string(percent / 10);
    out += ".";
    out += std::to_string(std::abs(percent % 10));
    out += "%";
  };

  std::string out;
  append(out, "Trade", trade);
  append(out, "Damage", damage);
  append(out, "Defence", defence);
  append(out, "Research", research);
  append(out, "Solidarity", solidarity);
  return out;
}

}  // namespace sea
