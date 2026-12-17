// M58: utseende fra gener – et eget lag i genomet med to flyttallsalleler per anlegg, arv og mutasjon med egen
// generator, og `look` (det portrettet får). Rent kosmetisk: ingenting her påvirker simuleringen ellers.
#include "sots/settlement.hpp"

#include <algorithm>
#include <cmath>
#include <string>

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

// Andelen av arbeidet som er gjort ute, ganget med alderen. Den som nettopp er kommet, regnes som halvt utendørs til
// arbeidet her teller mer. Tideler: portrettet skal ikke tegnes på nytt for hver økt.
float Settlement::weathered(int id, double age) const {
    if (id < 0 || id >= static_cast<int>(logs_.size())) return 0.f;
    const PersonLog& log = logs_[id];
    double out = 20, all = 40;
    for (int k = 0; k < kJobKindCount; ++k) {
        const JobKind j = static_cast<JobKind>(k);
        double n = log.done[k];
        switch (j) {
            case JobKind::None: case JobKind::Eat: case JobKind::WarmUp: case JobKind::Mourn: continue;
            case JobKind::Build: continue;   // telles i tick under
            case JobKind::Milk: case JobKind::Chop: case JobKind::Grind: case JobKind::Install: case JobKind::FetchToMill: break;
            case JobKind::Fish: case JobKind::Explore: out += 2 * n; n *= 2; break;   // vind, sjø og fjell
            default: out += n; break;
        }
        all += n;
    }
    const double built = log.build_ticks / 10.0;
    const double share = (out + built) / (all + built);
    return static_cast<float>(std::floor(share * std::clamp((age - 12.0) / 45.0, 0.0, 1.0) * 10.0 + 0.5) / 10.0);
}

void Settlement::mark(int id, PersonMark m) {
    Person& p = founders_.people[id];
    if (p.dead || (p.marks & m)) return;
    p.marks = static_cast<uint16_t>(p.marks | m);
    life(id, LifeKind::Marked, m);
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
    // Tilstand og klær: bare for bildet av personen nå
    const bool now = age < 0 && !p.dead && id < static_cast<int>(needs_.size());
    float gaunt = p.stunted ? 0.3f : 0.f, cold_now = 0.f, sick = 0.f;
    if (now) {
        const Needs& n = needs_[id];
        if (n.hunger > 0.6f) gaunt += 0.25f * std::floor((1.f - n.health) * 4.f + 0.5f);
        cold_now = n.warmth < p_.warm_up_at ? 1.f : 0.f;
        sick = sickness_of(id).kind != kSickNone ? 1.f : 0.f;
        out.mood = n.grief > 0.3f ? "grief" : n.health < 0.5f || sick > 0.f ? "weary" : n.mood >= 0.7f ? "glad" : n.mood <= 0.3f ? "grim" : "neutral";
    }
    add("gaunt", clamp01(gaunt));
    add("cold", cold_now);
    add("sick", sick);
    add("weathered", weathered(id, out.age));
    if (age < 0) out.marks = p.marks;
    out.farmer = household_class(p.household) == HouseholdClass::Farmer;
    out.winter = !p.dead && season() == Season::Winter;
    out.wool = clothes_on_ || sheep_total() > 0;
    out.leather = cows_total() + animals_total(Animal::Goat) > 0 || has_done(&BuildingType::hunt);
    return out;
}

namespace {

struct Feature { const char *id, *high, *low; int group; };   // group: bare ett trekk per del av ansiktet
constexpr Feature kFeatures[] = {
    {"face_width", "a broad face", "a narrow face", 0}, {"face_length", "a long face", "a short face", 0},
    {"jaw", "a wide jaw", "a narrow jaw", 1}, {"chin", "a strong chin", "a weak chin", 1},
    {"cheekbones", "high cheekbones", "flat cheeks", 2}, {"nose_length", "a long nose", "a short nose", 3},
    {"nose_width", "a wide nose", "a thin nose", 3}, {"nose_bridge", "a hooked nose", "a snub nose", 3},
    {"mouth_width", "a wide mouth", "a small mouth", 4}, {"lips", "full lips", "thin lips", 4},
    {"eye_spacing", "wide-set eyes", "close-set eyes", 5}, {"eye_size", "large eyes", "small eyes", 5},
    {"brow", "a heavy brow", "a light brow", 6}, {"ears", "large ears", "small ears", 7}};

struct Kinship { const char* name; std::vector<const char*> ids; };
const std::vector<Kinship>& kin_parts() {
    static const std::vector<Kinship> k = {{"nose", {"nose_length", "nose_width", "nose_bridge"}},
                                           {"eyes", {"eye_spacing", "eye_size", "eye_dark"}},
                                           {"jaw", {"jaw", "chin"}}, {"mouth", {"mouth_width", "lips"}},
                                           {"hair", {"hair_dark", "hair_red"}}};
    return k;
}

double part_distance(const Look& a, const Look& b, const Kinship& part) {
    double s = 0;
    for (const char* id : part.ids) s += std::pow(a.get(id) - b.get(id), 2.0);
    return std::sqrt(s / part.ids.size());
}

}  // namespace

// «A tall woman with red hair, blue eyes and freckles. She has a hooked nose and full lips – and her father's chin.»
std::string Settlement::describe_look(int id) const {
    const Person& p = founders_.people[id];
    const Look l = build_look(id);
    if (l.values.empty()) return {};
    const bool male = p.sex == Sex::Male;
    auto join = [](const std::vector<std::string>& v) {
        std::string s;
        for (size_t k = 0; k < v.size(); ++k) s += (k == 0 ? "" : k + 1 == v.size() ? " and " : ", ") + v[k];
        return s;
    };
    // Grunnsetningen: høyde eller bygning, alder, hår, øyne, fregner
    auto spread = [&](const char* locus) {
        for (const LookLocus& q : data_.looks)
            if (q.id == locus) return std::max(0.05, static_cast<double>(q.std) / std::sqrt(2.0));
        return 0.15;
    };
    std::vector<std::string> first;
    if (l.age >= 14) {
        const double tall = (l.get("height") - 0.5) / spread("height"), broad = (l.get("build") - 0.5) / spread("build");
        if (std::abs(tall) >= 0.9) first.push_back(tall > 0 ? "tall" : "short");
        if (std::abs(broad) >= 0.9) first.push_back(broad > 0 ? "sturdy" : "slender");
        if (l.age >= 60) first.push_back("old");
    }
    std::string head;
    for (size_t k = 0; k < first.size(); ++k) head += (k ? ", " : "") + first[k];
    if (!head.empty()) head += " ";
    head += l.age < 2 ? "baby" : l.age < 14 ? (male ? "boy" : "girl") : (male ? "man" : "woman");
    const float grey = l.get("grey"), red = l.get("hair_red"), dark = l.get("hair_dark");
    std::vector<std::string> with;
    with.push_back(grey > 0.85f ? "white hair" : grey > 0.4f ? "greying hair" : red > 0.5f ? "red hair"
                   : dark > 0.62f ? "dark hair" : dark < 0.32f ? "fair hair" : "brown hair");
    with.push_back(l.get("eye_green") > 0.3f ? "green eyes" : l.get("eye_dark") > 0.5f ? "brown eyes" : "blue eyes");
    if (l.get("freckles") > 0.45f) with.push_back("freckles");
    std::string out = std::string(head.compare(0, 3, "old") == 0 ? "An " : "A ") + head + " with " + join(with) + ".";
    // De to trekkene som skiller seg mest fra dem som lever i bygda
    std::vector<Look> others;
    for (const Person& q : founders_.people)
        if (!q.dead && q.id != id) others.push_back(build_look(q.id));
    struct Found { double z; const Feature* f; };
    std::vector<Found> found;
    for (const Feature& f : kFeatures) {
        double mean = 0.5;
        if (others.size() >= 5) {
            mean = 0;
            for (const Look& o : others) mean += o.get(f.id);
            mean /= static_cast<double>(others.size());
        }
        found.push_back({(l.get(f.id) - mean) / spread(f.id), &f});
    }
    std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return std::abs(a.z) > std::abs(b.z); });
    std::vector<std::string> traits;
    std::vector<int> used;
    for (const Found& f : found) {
        if (std::abs(f.z) < 1.0 || traits.size() >= 2) break;
        if (std::find(used.begin(), used.end(), f.f->group) != used.end()) continue;
        used.push_back(f.f->group);
        traits.push_back(f.z > 0 ? f.f->high : f.f->low);
    }
    // Hvem ligner han eller hun på? En del av ansiktet som er nær den ene i slekta og tydelig fra den andre
    auto known = [&](int q) { return q >= 0 && q < static_cast<int>(founders_.people.size()); };
    const char* his = male ? "his" : "her";
    std::vector<std::string> kin;
    auto compare = [&](int a, int b, const char* name_a, const char* name_b) {
        if (!known(a) || !known(b)) return;
        const Look la = build_look(a, 25), lb = build_look(b, 25), me = build_look(id, 25);
        const Kinship* best[2] = {nullptr, nullptr};
        double gap[2] = {0.12, 0.12};
        for (const Kinship& k : kin_parts()) {
            const double da = part_distance(me, la, k), db = part_distance(me, lb, k);
            if (da < 0.1 && db - da > gap[0]) { gap[0] = db - da; best[0] = &k; }
            if (db < 0.1 && da - db > gap[1]) { gap[1] = da - db; best[1] = &k; }
        }
        if (best[0]) kin.push_back(std::string(his) + " " + name_a + " " + best[0]->name);
        if (best[1]) kin.push_back(std::string(his) + " " + name_b + " " + best[1]->name);
    };
    compare(p.father, p.mother, "father's", "mother's");
    if (kin.empty() && known(p.father))
        compare(founders_.people[p.father].father, founders_.people[p.father].mother, "grandfather's", "grandmother's");
    if (kin.empty() && known(p.mother))
        compare(founders_.people[p.mother].father, founders_.people[p.mother].mother, "grandfather's", "grandmother's");
    const std::string who = male ? "He" : "She";
    if (!traits.empty()) out += " " + who + " has " + join(traits) + ".";
    if (!kin.empty()) out += " " + who + " has " + join(kin) + ".";
    // Det livet har satt igjen
    std::vector<std::string> left;
    if (l.marks & kMarkScar) left.push_back("a scar on the cheek");
    if (l.marks & kMarkBurn) left.push_back("a burn scar on the temple");
    if (l.marks & kMarkPox) left.push_back("pockmarks");
    if (l.marks & kMarkFrost) left.push_back("a frostbitten nose");
    if (left.empty() && l.get("weathered", 0.f) >= 0.6f) out += " The face is weathered by years of work outdoors.";
    if (!left.empty()) out += " Life has left " + join(left) + ".";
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
    for (const char* c = l.mood; *c; ++c) mix(*c);
    mix(l.farmer | l.winter << 1 | l.wool << 2 | l.leather << 3);
    mix(l.marks);
    for (const auto& [k, v] : l.values) mix(std::lround(v * 100.f));
    return h;
}

}  // namespace sots
