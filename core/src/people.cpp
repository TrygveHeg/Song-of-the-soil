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

int trait_index(const PeopleData& data, const std::string& id) {
    for (size_t k = 0; k < data.trait_ids.size(); ++k)
        if (data.trait_ids[k] == id) return static_cast<int>(k);
    return -1;
}

bool gene_expressed(const Genome& g, int gene) {
    return gene >= 0 && gene < static_cast<int>(g.genes.size()) && g.genes[gene][0] > 0 && g.genes[gene][1] > 0;
}

bool gene_expressed(const PeopleData& d, const Genome& g, int gene) {
    if (gene < 0 || gene >= static_cast<int>(g.genes.size())) return false;
    const uint8_t dom = gene < static_cast<int>(d.gene_dominance.size()) ? d.gene_dominance[gene] : kGeneRecessive;
    if (dom == kGeneDominant) return g.genes[gene][0] > 0 || g.genes[gene][1] > 0;
    if (dom == kGeneRanked) return false;
    return gene_expressed(g, gene);
}

int gene_phenotype(const Genome& g, int gene) {
    if (gene < 0 || gene >= static_cast<int>(g.genes.size())) return 0;
    return std::min(g.genes[gene][0], g.genes[gene][1]);
}

int draw_allele(const PeopleData& d, int gene, Pcg32& rng) {
    const int a = d.gene_allele_counts[gene];
    const std::vector<float>* f = nullptr;
    if (d.region >= 0 && gene < static_cast<int>(d.gene_region_freq.size()) &&
        d.region < static_cast<int>(d.gene_region_freq[gene].size()) &&
        static_cast<int>(d.gene_region_freq[gene][d.region].size()) == a)
        f = &d.gene_region_freq[gene][d.region];
    else if (gene < static_cast<int>(d.gene_freq.size()) && static_cast<int>(d.gene_freq[gene].size()) == a)
        f = &d.gene_freq[gene];
    if (!f) return rng.integers(0, a);   // som før M32: like sannsynlige (samme trekk)
    double sum = 0;
    for (float x : *f) sum += std::max(0.f, x);
    if (sum <= 0) return rng.integers(0, a);
    double u = rng.uniform() * sum;
    for (int k = 0; k < a; ++k) {
        u -= std::max(0.f, (*f)[k]);
        if (u < 0) return k;
    }
    return a - 1;
}

void mutate_genome(const PeopleData& d, Genome& g, double rate, Pcg32& rng) {
    const size_t n = std::min(g.genes.size(), d.gene_allele_counts.size());
    for (size_t k = 0; k < n; ++k)
        for (uint8_t& al : g.genes[k])
            if (rng.uniform() < rate) al = static_cast<uint8_t>(rng.integers(0, d.gene_allele_counts[k]));
}

std::vector<int> traits_from_genome(const PeopleData& data, const Genome& g, Pcg32& rng) {
    std::vector<char> has(data.trait_count, 0), by_gene(data.trait_count, 0);
    for (size_t k = 0; k < data.gene_trait.size(); ++k) {
        int t = data.gene_trait[k];
        if (t < 0 || t >= data.trait_count) continue;
        by_gene[t] = 1;
        if (gene_expressed(data, g, static_cast<int>(k))) has[t] = 1;
    }
    for (int t = 0; t < data.trait_count; ++t)
        if (!by_gene[t] && rng.uniform() < 0.2) has[t] = 1;
    std::vector<int> out;
    for (int t = 0; t < data.trait_count; ++t)
        if (has[t]) out.push_back(t);
    return out;
}

Genome inherit_genome(const Genome& mother, const Genome& father, Pcg32& rng) {
    Genome c;
    const size_t n = std::min(mother.genes.size(), father.genes.size());
    for (size_t k = 0; k < n; ++k)
        c.genes.push_back({mother.genes[k][rng.integers(0, 2)], father.genes[k][rng.integers(0, 2)]});
    return c;
}

namespace {

enum class HouseType { Family, Single, Elders };

// Ingen i samme husstand får samme fornavn: den siste av to like får neste navn i lista (uten trekk, så resten
// av grunnleggerne blir som før). Foreldrene står først i husstanden, så det er barnet som får nytt navn.
void unique_names(std::vector<Person>& people, const std::vector<int>& members, const PeopleData& d) {
    for (size_t a = 0; a < members.size(); ++a) {
        Person& p = people[members[a]];
        auto taken = [&](const std::string& n) {
            for (size_t b = 0; b < a; ++b)
                if (people[members[b]].first_name == n) return true;
            return false;
        };
        if (!taken(p.first_name)) continue;
        const int n = static_cast<int>(p.sex == Sex::Male ? d.male.size() : d.female.size());
        int at = 0;
        for (int i = 0; i < n; ++i)
            if ((p.sex == Sex::Male ? d.male[i].name : d.female[i]) == p.first_name) at = i;
        for (int k = 1; k < n; ++k) {
            const std::string& cand = p.sex == Sex::Male ? d.male[(at + k) % n].name : d.female[(at + k) % n];
            if (!taken(cand)) { p.first_name = cand; break; }
        }
    }
}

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
        p.birth_tick = now - static_cast<int64_t>(age) * kTicksPerLifeYear - rng.integers(0, static_cast<int>(kTicksPerLifeYear));
        p.household = household;
        // Genom: tilfeldige alleler for grunnleggerne; egenskapene følger av genomet (M6)
        for (int k = 0; k < static_cast<int>(d.gene_allele_counts.size()); ++k) {   // M32: etter regionens frekvenser
            const uint8_t a0 = static_cast<uint8_t>(draw_allele(d, k, rng));
            p.genome.genes.push_back({a0, static_cast<uint8_t>(draw_allele(d, k, rng))});
        }
        p.traits = traits_from_genome(d, p.genome, rng);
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

std::vector<Person> generate_newcomers(const PeopleData& data, int64_t now_tick, Pcg32& rng) {
    std::vector<Person> out;
    if (data.male.empty() || data.female.empty()) return out;
    auto add = [&](Sex sex, int age) {
        Person p;
        p.id = static_cast<int>(out.size());
        p.sex = sex;
        if (sex == Sex::Male) p.first_name = data.male[rng.integers(0, static_cast<int>(data.male.size()))].name;
        else p.first_name = data.female[rng.integers(0, static_cast<int>(data.female.size()))];
        p.birth_tick = now_tick - static_cast<int64_t>(age) * kTicksPerLifeYear -
                       rng.integers(0, static_cast<int>(kTicksPerLifeYear));
        for (int k = 0; k < static_cast<int>(data.gene_allele_counts.size()); ++k) {   // M32
            const uint8_t a0 = static_cast<uint8_t>(draw_allele(data, k, rng));
            p.genome.genes.push_back({a0, static_cast<uint8_t>(draw_allele(data, k, rng))});
        }
        p.traits = traits_from_genome(data, p.genome, rng);
        out.push_back(p);
        return p.id;
    };
    auto random_patronym = [&](int id) {
        out[id].patronym = patronym(data.male[rng.integers(0, static_cast<int>(data.male.size()))], out[id].sex);
    };
    if (rng.uniform() >= 0.65) {   // enslig
        const int id = add(rng.uniform() < 0.5 ? Sex::Male : Sex::Female, rng.integers(18, 36));
        random_patronym(id);
        return out;
    }
    const int mother_age = rng.integers(18, 41);
    const int father_age = std::clamp(mother_age + rng.integers(-3, 9), 18, 50);
    const int fa = add(Sex::Male, father_age);
    random_patronym(fa);
    const int mo = add(Sex::Female, mother_age);
    random_patronym(mo);
    out[fa].partner = mo;
    out[mo].partner = fa;
    const int kids = mother_age >= 20 ? rng.integers(0, 4) : 0;
    const int max_kid_age = std::min(14, mother_age - 18);
    MaleName father_name{out[fa].first_name, ""};
    for (const MaleName& m : data.male)
        if (m.name == out[fa].first_name) { father_name = m; break; }
    for (int k = 0; k < kids; ++k) {
        const Sex s = rng.uniform() < 0.5 ? Sex::Male : Sex::Female;
        const int c = add(s, rng.integers(0, max_kid_age + 1));
        out[c].mother = mo;
        out[c].father = fa;
        out[c].patronym = patronym(father_name, s);
        out[fa].children.push_back(c);
        out[mo].children.push_back(c);
    }
    std::vector<int> all(out.size());
    for (size_t i = 0; i < out.size(); ++i) all[i] = static_cast<int>(i);
    unique_names(out, all, data);
    return out;
}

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
    // Fortsatt for mange barn (store bosettinger): flere familier (M7, ellers hang fordelingen under)
    while (count - base_size() > kMaxKids * families()) types.push_back(HouseType::Family);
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
    for (auto& hh : b.f.households) unique_names(b.f.people, hh.members, data);
    return b.f;
}

bool close_kin(const std::vector<Person>& people, int a, int b) {
    if (a == b) return true;
    const Person& x = people[a];
    const Person& y = people[b];
    auto parent_of = [](const Person& child, int p) { return p >= 0 && (child.mother == p || child.father == p); };
    auto share_parent = [](const Person& u, const Person& v) {
        return (u.mother >= 0 && u.mother == v.mother) || (u.father >= 0 && u.father == v.father);
    };
    if (parent_of(x, b) || parent_of(y, a) || share_parent(x, y)) return true;
    for (int g : {x.mother, x.father}) {   // y er besteforelder til x, eller søsken av en forelder (onkel/tante)
        if (g < 0) continue;
        if (parent_of(people[g], b) || (g != b && share_parent(people[g], y))) return true;
    }
    for (int g : {y.mother, y.father}) {
        if (g < 0) continue;
        if (parent_of(people[g], a) || (g != a && share_parent(people[g], x))) return true;
    }
    return false;
}

bool close_kin(const Lineage& a, const Lineage& b) {
    auto same = [](uint64_t x, uint64_t y) { return x != 0 && x == y; };
    if (same(a.self, b.self)) return true;
    for (uint64_t p : a.parent) {
        if (same(p, b.self)) return true;                          // b er forelder
        for (uint64_t q : b.parent) if (same(p, q)) return true;   // felles forelder
        for (uint64_t q : b.grand) if (same(p, q)) return true;    // a er onkel eller tante
    }
    for (uint64_t g : a.grand) {
        if (same(g, b.self)) return true;                          // b er besteforelder
        for (uint64_t q : b.parent) if (same(g, q)) return true;   // b er onkel eller tante
    }
    for (uint64_t q : b.parent) if (same(q, a.self)) return true;
    for (uint64_t q : b.grand) if (same(q, a.self)) return true;
    return false;
}

}  // namespace sots
