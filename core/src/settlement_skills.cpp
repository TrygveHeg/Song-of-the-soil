// M53: ferdigheter som øves. Seks ferdigheter per person (0–100) vokser med arbeidet (avtakende), gjør arbeidet raskere
// og går delvis i arv når ungdommen blir voksen. Ingen tilfeldighet: grunnleggere og innflyttere får nivåer fra en hash.
#include "sots/settlement.hpp"

#include <algorithm>

namespace sots {

namespace {
uint32_t skill_hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
}  // namespace

int skill_of_job(JobKind k) {
    switch (k) {
        case JobKind::Fell: case JobKind::Chop: case JobKind::Clear: return kSkillWood;
        case JobKind::Sow: case JobKind::Harvest: case JobKind::HangHay: return kSkillFarm;
        case JobKind::Build: case JobKind::Repair: return kSkillBuild;
        case JobKind::Grind: return kSkillCraft;
        case JobKind::Fish: return kSkillCatch;
        case JobKind::Milk: case JobKind::FetchHay: return kSkillHusbandry;
        default: return -1;
    }
}

int Settlement::skill_of_building(const BuildingType& t) const {
    if (t.field || t.meadow) return kSkillFarm;
    if (t.mill) return kSkillCraft;
    if (t.fishery) return kSkillCatch;
    if (t.cows_capacity > 0) return kSkillHusbandry;
    if (t.radius > 0) return kSkillWood;   // tømmerhogst
    return -1;
}

// Ekstra arbeid fra ferdigheten: hver n-te tick teller dobbelt, n ≈ 1 / (skill_speed × nivå / 100)
bool Settlement::skill_extra(int id, JobKind k) const {
    const int s = skill_of_job(k);
    if (s < 0) return false;
    const int lvl = founders_.people[id].skills[s];
    if (lvl < 3) return false;
    const int every = std::max(2, static_cast<int>(100.f / (p_.skill_speed * lvl) + 0.5f));
    return (tick_ + id + 11) % every == 0;
}

void Settlement::practice(int id, int skill) {
    if (skill < 0) return;
    Person& p = founders_.people[id];
    if (p.skills[skill] >= 100) return;
    if (++p.skill_xp[skill] < 10 + p.skills[skill]) return;
    p.skill_xp[skill] = 0;
    ++p.skills[skill];
    if (p.skills[skill] == 50 || p.skills[skill] == 80) life(id, LifeKind::Skilled, skill * 100 + p.skills[skill]);
}

// Dag for dag: den som blir voksen, får arv fra den flinkeste forelderen (og skolestua); voksne uten foreldre i bygda
// (grunnleggere, innflyttere) får nivåer etter alderen
void Settlement::skills_day() {
    const int need = static_cast<int>(p_.school_years * kTicksPerYear / ticks_per_day());
    for (Person& p : founders_.people) {
        if (p.dead || p.came_of_age || life_age(p.id) < p_.work_age_min) continue;
        p.came_of_age = true;
        // Arv når en forelder har fått sine (grunnleggernes voksne barn får grunnlag etter alderen som foreldrene)
        bool parents = false;
        for (int par : {p.mother, p.father}) parents |= par >= 0 && founders_.people[par].came_of_age;
        for (int k = 0; k < kSkillCount; ++k) {
            int lvl = 0;
            if (parents) {
                int best = 0;
                for (int par : {p.mother, p.father})
                    if (par >= 0) best = std::max<int>(best, founders_.people[par].skills[k]);
                lvl = best * p_.skill_inherit / 100;
                if ((k == kSkillCraft || k == kSkillBuild) && p.school_days >= need) lvl += p_.skill_school;
            } else {
                const int years = std::max(0, life_age(p.id) - p_.work_age_min);
                const uint32_t h = skill_hash(static_cast<uint32_t>(p.id) * 7919U + static_cast<uint32_t>(k) * 104729U);
                lvl = std::min(60, static_cast<int>(h % 15) + years / 2);
            }
            p.skills[k] = static_cast<uint8_t>(std::clamp(lvl, 0, 100));
        }
    }
}

}  // namespace sots
