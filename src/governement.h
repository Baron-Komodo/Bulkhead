#pragma once

// The region commission and the cabinet.
//
// A game is played between theatres, not nations: every power enters the war by claiming one
// country inside one region, and no two powers may claim the same region. The country is the
// power's flag and its starting harbour; the region is its cause. A government is drawn only
// from people of that region, and the state's advantages reward holding ports and hulls that
// belong to it.
//
// Regions are deliberately coarser than continents: nine theatres, each a basin a navy can
// actually operate in. The mapping from ISO2 country codes to a theatre lives here rather than
// in the port data, so the catalogue can grow without the government having to be retaught the
// world map.

#include <string>
#include <unordered_map>
#include <vector>

#include "data.h"

namespace sea {

/// The theatres a power can commission. `Count` is a sentinel, never a real region.
enum class Region : int {
  Europe = 0,
  NorthAmerica,
  LatinAmerica,
  Africa,
  MiddleEast,
  SouthAsia,
  EastAsia,
  SoutheastAsia,
  Oceania,
  Count,
};

constexpr int kRegionCount = static_cast<int>(Region::Count);

/// The region's display name ("Europe", "Southeast Asia").
const char* regionName(Region region);
/// A three-letter mark for tables and small chips ("EUR", "SEA").
const char* regionTag(Region region);
/// One line describing the waters the theatre is fought over.
const char* regionWaters(Region region);
/// The region a country belongs to. Unknown codes fall back to Europe so a stray territory can
/// never leave a cabinet member region-less.
Region regionForCountryIso2(const std::string& iso2);
/// The region a country name belongs to. Handles the catalogue's names ("United States") and
/// the naval catalogue's historical operators ("Ex-USSR").
Region regionForCountryName(const Catalog& catalog, const std::string& name);
/// The nations a theatre would naturally field first, most prominent first. Used to seed the
/// rival powers; empty entries are skipped when the catalogue has no ports for them.
const std::vector<std::string>& preferredNations(Region region);

// --- Cabinet -----------------------------------------------------------------

/// The four seats of a government. A cabinet is one holder per office.
enum class Office : int { Leader = 0, Economy, Navy, Interior, Count };
constexpr int kOfficeCount = static_cast<int>(Office::Count);

const char* officeName(Office office);
/// The portfolio title the holder carries ("First Minister", "Minister of the Economy").
const char* officeTitle(Office office);
/// What the office is responsible for, in one line.
const char* officeDuty(Office office);

/// What a trait moves, per point of its strength.
enum class TraitEffect { Trade, Damage, Defence, Research, Solidarity };

struct TraitInfo {
  const char* id;
  const char* label;
  const char* effect;
  TraitEffect kind;
  double perPoint;
};

const std::vector<TraitInfo>& governmentTraits();
const TraitInfo* traitInfo(const std::string& id);
/// The contribution a trait makes as a fraction (0.02 = +2%), given its strength.
double traitMultiplier(const std::string& id, int points);

struct GovernmentMember {
  int id = 0;
  std::string name;
  std::string surname;
  std::string countryIso2;
  std::string nationality;
  Region region = Region::Europe;
  Office office = Office::Leader;
  int competence = 50;       // 0..100, the holder's grip on the portfolio
  int salary = 100;          // monthly stipend, shown on the card
  int appointmentCost = 900; // what replacing them costs
  std::unordered_map<std::string, int> traits;

  std::string fullName() const { return name + " " + surname; }
  int traitValue(const std::string& id) const;
};

/// A commissioned government: the region and flag nation the power plays for, and the four
/// people drawn from that region who run it. The bonuses are read by the economy and the navy,
/// not just printed: trade revenue, naval damage, hull defence, research and the solidarity
/// multiplier on home-region assets all come from here.
class Government {
 public:
  Region region() const { return region_; }
  const std::string& countryIso2() const { return countryIso2_; }
  const std::string& countryName() const { return countryName_; }
  const std::vector<GovernmentMember>& members() const { return members_; }
  const GovernmentMember* memberFor(Office office) const;

  /// Trade revenue from finished crossings, as a fraction. Clamped.
  double tradeBonus() const;
  /// Naval gunnery, as a fraction. Clamped.
  double damageBonus() const;
  /// Hull defence, as a fraction. Clamped.
  double defenceBonus() const;
  /// Research points, as a fraction. Clamped.
  double researchBonus() const;
  /// The multiplier applied to the home-region asset bonus: a competent, popular cabinet makes
  /// the theatre's own ports and hulls count for more. 0.75 .. 1.35.
  double solidarity() const;

  void setRegion(Region region, const std::string& countryIso2, const std::string& countryName);
  void setMembers(std::vector<GovernmentMember> members);
  void setMember(GovernmentMember member);

 private:
  Region region_ = Region::Europe;
  std::string countryIso2_ = "FR";
  std::string countryName_ = "France";
  std::vector<GovernmentMember> members_;
};

/// Draws a fresh cabinet for a commission. Every member is a citizen of the region - usually
/// of the flag nation, sometimes of a neighbouring country in the same theatre - and carries
/// one to three traits. `seed` makes the draw reproducible for a scripted run.
Government formGovernment(Region region, const std::string& countryIso2, const Catalog& catalog,
                          unsigned seed);

/// One line naming what a single member contributes ("Trade +4.4%  ·  Research +2.0%").
std::string memberEffect(const GovernmentMember& member);

}  // namespace sea
