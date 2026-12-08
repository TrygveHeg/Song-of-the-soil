#include "sots/people.hpp"

#include <algorithm>

namespace sots {

std::string patronym(const MaleName& father, Sex child) {
    std::string g = father.genitive;
    if (g.empty()) {
        g = father.name;
        if (g.empty() || g.back() != 's') g += 's';
    }
    return g + (child == Sex::Male ? "son" : "dotter");
}

namespace {

enum class HouseType { Family, Single, Elders };

struct Builder {
    const PeopleData& d;
    int64_t now;
    Pcg32& rng;
    Founders f;

    int add_person(Sex sex, int age, int household) {
        Person p;
        p.id = static_cast<int>(f.people.size());
        p.sex = sex;
        if (sex == Sex::Male) p.first_name = d.male[rng.integers(0, static_cast<int>(d.male.size()))].name;
        else p.first_name = d.female[rng.integers(0, static_cast<int>(d.female.size()))];
        p.birth_tick = now - static_cast<int64_t>(age) * kTicksPerYear - rng.integers(0, static_cast<int>(kTicksPerYear));
        p.household = household;
        // Egenskaper: 2–3 ulike
        std::vector<int> all(d.trait_count);
        for (int k = 0; k < d.trait_count; ++k) all[k] = k;
        rng.shuffle(all);
        int n = std::min(rng.integers(2, 4), d.trait_count);
        p.traits.assign(all.begin(), all.begin() + n);
        // Genom: tilfeldige alleler for grunnleggerne
        for (int a : d.gene_allele_counts)
            p.genome.genes.push_back({static_cast<uint8_t>(rng.integers(0, a)), static_cast<uint8_t>(rng.integers(0, a))});
        f.people.push_back(p);
        f.households[household].members.push_back(p.id);
        return p.id;
    }

    // Patronym fra en tilfeldig «far» (grunnleggernes foreldre er ukjente)
    void random_patronym(int id) {
        Person& p = f.people[id];
        p.patronym = patronym(d.male[rng.integers(0, static_cast<int>(d.male.size()))], p.sex);
    }

    const MaleName& male_name(const std::string& first) const {
        for (auto& m : d.male)
            if (m.name == first) return m;
        return d.male.front();
    }
};

}  // namespace

Founders generate_founders(const PeopleData& data, int count, int64_t now_tick, Pcg32& rng) {
    Builder b{data, now_tick, rng, {}};
    if (data.male.empty() || data.female.empty() || count <= 0) return b.f;

    // Antall husholdninger og type for hver; deretter fordeles barna på familiene
    int H = std::min(rng.integers(10, 15), std::max(1, count / 2));
    std::vector<HouseType> types(H);
    for (auto& t : types) {
        int k = rng.weighted_index({0.7, 0.15, 0.15});
        t = k == 0 ? HouseType::Family : k == 1 ? HouseType::Single : HouseType::Elders;
    }
    types[0] = HouseType::Family;
    const int kMaxKids = 6;
    auto base_size = [&] {
        int s = 0;
        for (auto t : types) s += t == HouseType::Single ? 1 : 2;
        return s;
    };
    auto families = [&] { return static_cast<int>(std::count(types.begin(), types.end(), HouseType::Family)); };
    // Gjør enslige/eldre om til familier til barna får plass
    for (size_t k = 0; k < types.size() && count - base_size() > kMaxKids * families(); ++k)
        types[k] = HouseType::Family;
    // For få personer: kutt husholdninger bakfra
    while (base_size() > count && types.size() > 1) types.pop_back();
    H = static_cast<int>(types.size());

    std::vector<int> kids(H, 0);
    int to_place = std::max(0, count - base_size());
    while (to_place > 0) {
        int h = rng.integers(0, H);
        if (types[h] != HouseType::Family || kids[h] >= kMaxKids) continue;
        ++kids[h];
        --to_place;
    }

    for (int h = 0; h < H; ++h) {
        b.f.households.push_back({h, {}, 0, 0});
        if (types[h] == HouseType::Single) {
            int id = b.add_person(rng.uniform() < 0.5 ? Sex::Male : Sex::Female, rng.integers(18, 51), h);
            b.random_patronym(id);
            continue;
        }
        bool elders = types[h] == HouseType::Elders;
        int mother_age = elders ? rng.integers(55, 71) : (kids[h] > 0 ? rng.integers(25, 46) : rng.integers(18, 51));
        int max_kid_age = std::min(15, mother_age - 17);
        int father_age = elders ? rng.integers(55, 71)
                                : std::clamp(mother_age + rng.integers(-5, 9), 18, 50);
        if (!elders && kids[h] > 0) father_age = std::max(father_age, max_kid_age + 17);  // voksen ved fødselen
        int fa = b.add_person(Sex::Male, father_age, h);
        b.random_patronym(fa);
        int mo = b.add_person(Sex::Female, mother_age, h);
        b.random_patronym(mo);
        b.f.people[fa].partner = mo;
        b.f.people[mo].partner = fa;
        for (int k = 0; k < kids[h]; ++k) {
            Sex s = rng.uniform() < 0.5 ? Sex::Male : Sex::Female;
            int c = b.add_person(s, rng.integers(0, max_kid_age + 1), h);
            Person& ch = b.f.people[c];
            ch.father = fa;
            ch.mother = mo;
            ch.patronym = patronym(b.male_name(b.f.people[fa].first_name), s);
            b.f.people[fa].children.push_back(c);
            b.f.people[mo].children.push_back(c);
        }
    }
    return b.f;
}

}  // namespace sots
