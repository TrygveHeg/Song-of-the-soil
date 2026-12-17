// M58: utseende fra gener – et eget lag i genomet med to flyttallsalleler per anlegg, arv og mutasjon med egen
// generator, og `look` (det portrettet får). Rent kosmetisk: ingenting her påvirker simuleringen ellers.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>

namespace sots {

namespace {

float clamp01(float v) { return std::clamp(v, 0.f, 1.f); }

std::array<float, 2> draw_look(const PeopleData& d, const LookLocus& l, Pcg32& rng) {
    const bool by_region = d.region >= 0 && d.region < static_cast<int>(l.region_mean.size()) && l.region_mean[d.region] >= 0.f;
    const double mean = by_region ? l.region_mean[d.region] : l.mean;
    const float a = clamp01(static_cast<float>(rng.normal(mean, l.std)));
    return {a, clamp01(static_cast<float>(rng.normal(mean, l.std)))};
}

}  // namespace

float look_value(const LookLocus& l, const std::array<float, 2>& a) {
    const float lo = std::min(a[0], a[1]), hi = std::max(a[0], a[1]), mean = (lo + hi) * 0.5f;
    switch (l.mode) {
        case LookMode::DominantHigh: return hi * l.weight + lo * (1.f - l.weight);
        case LookMode::DominantLow: return lo * l.weight + hi * (1.f - l.weight);
        case LookMode::Extreme: return mean * (1.f - l.weight) + (mean > 0.5f ? hi : lo) * l.weight;
        default: return mean;
    }
}

void draw_looks(const PeopleData& d, Genome& g, Pcg32& rng) {
    g.looks.clear();
    for (const LookLocus& l : d.looks) g.looks.push_back(draw_look(d, l, rng));
}

void inherit_looks(Genome& c, const Genome& mother, const Genome& father, double mutation, Pcg32& rng) {
    c.looks.clear();
    const size_t n = std::min(mother.looks.size(), father.looks.size());
    for (size_t k = 0; k < n; ++k) {
        std::array<float, 2> a{};
        a[0] = mother.looks[k][rng.integers(0, 2)];
        a[1] = father.looks[k][rng.integers(0, 2)];
        for (float& v : a)
            if (rng.uniform() < mutation) v = std::clamp(v + (rng.uniform() < 0.5 ? -0.25f : 0.25f), -0.5f, 1.5f);
        c.looks.push_back(a);
    }
}

// Utseendet til alle som mangler det. Barn med kjente foreldre arver (foreldrene først), andre trekkes fra regionens
// snitt. fixed: eldre lagringer – en fast generator per person, så de ser like ut hver gang lagringen lastes.
void Settlement::fill_looks(bool fixed) {
    const size_t loci = data_.looks.size();
    if (loci == 0) return;
    std::vector<Person>& ps = founders_.people;
    std::vector<size_t> missing;
    for (size_t k = 0; k < ps.size(); ++k)
        if (ps[k].genome.looks.size() != loci) { ps[k].genome.looks.clear(); missing.push_back(k); }
    auto known = [&](int id) { return id >= 0 && id < static_cast<int>(ps.size()); };
    while (!missing.empty()) {
        std::vector<size_t> later;
        for (size_t k : missing) {
            Person& p = ps[k];
            const bool family = known(p.mother) && known(p.father);
            if (family && (ps[p.mother].genome.looks.empty() || ps[p.father].genome.looks.empty())) {
                later.push_back(k);
                continue;
            }
            Pcg32 own(static_cast<uint64_t>(p.birth_tick) * 0x9e3779b97f4a7c15ULL + k, kLookSeq);
            Pcg32& rng = fixed ? own : look_rng_;
            if (!family) {
                draw_looks(data_, p.genome, rng);
                continue;
            }
            const Genome &m = ps[p.mother].genome, &f = ps[p.father].genome;
            inherit_looks(p.genome, m, f, 0.0, rng);
            if (fixed) continue;
            // Hår- og øyefarge (rangerte gener uten egenskap) til barn som kom med foreldrene sine
            for (size_t g = 0; g < p.genome.genes.size() && g < data_.gene_dominance.size(); ++g)
                if (data_.gene_dominance[g] == kGeneRanked && g < m.genes.size() && g < f.genes.size())
                    p.genome.genes[g] = {m.genes[g][rng.integers(0, 2)], f.genes[g][rng.integers(0, 2)]};
        }
        if (later.size() == missing.size()) {   // ring i slekta (ødelagt lagring): trekk resten
            for (size_t k : later) draw_looks(data_, ps[k].genome, look_rng_);
            break;
        }
        missing.swap(later);
    }
}

float Look::get(const std::string& id, float missing) const {
    for (const auto& [k, v] : values)
        if (k == id) return v;
    return missing;
}

double Settlement::look_age(int id) const {
    const Person& p = founders_.people[id];
    const int64_t now = p.dead && p.death_tick >= 0 ? p.death_tick : tick_;
    return std::max(0.0, static_cast<double>(now - p.birth_tick) / kTicksPerLifeYear);
}

Look Settlement::build_look(int id, double age) const {
    const Person& p = founders_.people[id];
    Look out;
    out.sex = p.sex;
    out.age = age >= 0 ? age : look_age(id);
    out.region = data_.region;
    if (p.genome.looks.size() != data_.looks.size()) return out;
    for (size_t k = 0; k < data_.looks.size(); ++k) {
        const LookLocus& l = data_.looks[k];
        out.values.emplace_back(l.id, l.male_only && p.sex != Sex::Male ? 0.f : look_value(l, p.genome.looks[k]));
    }
    const float shade = out.get("hair_shade"), eye = out.get("eye_shade");
    // Grunntonen fra de diskrete genene: hår mørkt/lyst/rødt, øyne brune/blå
    const int hair = data_.hair_gene >= 0 ? gene_phenotype(p.genome, data_.hair_gene) : 1;
    const bool blue = data_.eye_gene < 0 || gene_phenotype(p.genome, data_.eye_gene) > 0;
    const float red = hair == 2 ? 0.9f : 0.05f + 0.1f * clamp01(shade);
    auto add = [&](const char* k, float v) { out.values.emplace_back(k, v); };
    add("hair_dark", clamp01((hair == 0 ? 0.78f : hair == 2 ? 0.40f : 0.22f) + (shade - 0.5f)));
    add("hair_red", red);
    add("eye_dark", clamp01((blue ? 0.15f : 0.8f) + (eye - 0.5f) * 0.6f));
    add("eye_green", blue ? clamp01((eye - 0.6f) * 2.f) : 0.f);
    // Fregner: anlegget, mer hos rødhårede; kommer i løpet av de første årene
    add("freckles", clamp01(1.4f * (out.get("freckling") - 0.3f) + 0.35f * red) * clamp01(static_cast<float>(out.age - 2.0) / 4.f));
    add("grey", clamp01(static_cast<float>(out.age - 40.0 + 15.0 * (out.get("greying") - 0.5f)) / 30.f));
    return out;
}

// Nøkkel for mellomlageret: endres bare når bildet gjør det (verdier i hundredeler, alder i kvarte år)
uint64_t look_key(const Look& l) {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&](int64_t v) {
        for (int k = 0; k < 8; ++k) { h ^= static_cast<uint8_t>(static_cast<uint64_t>(v) >> (8 * k)); h *= 1099511628211ULL; }
    };
    mix(static_cast<int>(l.sex));
    mix(l.region);
    mix(static_cast<int64_t>(std::floor(l.age * 4.0)));
    for (const auto& [k, v] : l.values) mix(std::lround(v * 100.f));
    return h;
}

}  // namespace sots
