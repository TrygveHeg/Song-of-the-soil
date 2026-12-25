// SotsSettlement – folket: personvinduet, livet, slekta, utseendet, hva de gjør og arbeidsprioriteringene
#include "settlement_shared.h"

namespace godot {

Array SotsSettlement::get_roster() const {
    Array out;
    if (!ready()) return out;
    const int64_t now = sim_->tick();
    for (const sots::Person& p : sim_->people()) {
        Dictionary d;
        d["id"] = p.id;
        d["name"] = gstr(p.first_name + " " + p.patronym);
        d["first_name"] = gstr(p.first_name);
        d["sex"] = p.sex == sots::Sex::Female ? "woman" : "man";
        const int64_t born = p.birth_tick;
        d["born_year"] = static_cast<int>(std::floor(static_cast<double>(born) / sots::kTicksPerYear)) + 1;
        d["founder"] = born < 0;
        const bool moved = p.dead && p.death_cause == sots::DeathCause::MovedAway;
        d["dead"] = p.dead && !moved;
        d["moved"] = moved;
        d["moved_to"] = place_name(p.moved_to);   // M72: "" når de dro ut av spillet
        d["came_from"] = place_name(p.came_from);
        const int64_t end = p.dead && p.death_tick >= 0 ? p.death_tick : now;
        d["age"] = static_cast<int>((end - born) / sots::kTicksPerLifeYear);
        d["missing"] = p.dead && sim_->missing(p.id);   // v1.05
        d["died_year"] = p.dead && p.death_tick >= 0 ? static_cast<int>(p.death_tick / sots::kTicksPerYear) + 1 : -1;
        d["cause"] = p.dead ? String(kDeathCauses[std::clamp(static_cast<int>(p.death_cause), 0, 11)]) : String();
        d["household"] = p.household;
        d["mother"] = p.mother;
        d["father"] = p.father;
        d["partner"] = p.partner;
        PackedInt32Array ch;
        for (int c : p.children) ch.push_back(c);
        d["children"] = ch;
        out.push_back(d);
    }
    return out;
}

Array SotsSettlement::get_work_priorities() const {
    Array out;
    if (!ready()) return out;
    for (int w = 0; w < sots::kWorkKinds; ++w) {
        Dictionary d;
        d["id"] = w;
        d["name"] = String::utf8(sots::work_kind_name(static_cast<sots::WorkKind>(w)));
        d["priority"] = sim_->work_priority(static_cast<sots::WorkKind>(w));
        out.push_back(d);
    }
    return out;
}

void SotsSettlement::set_heir_rule(int rule) {   // M54: 0 eldste barn, 1 eldste sønn
    if (ready()) sim_->set_heir_rule(rule);
}

int SotsSettlement::get_heir_rule() const { return ready() ? sim_->heir_rule() : 0; }

void SotsSettlement::set_work_priority(int kind, int priority) {
    if (ready() && kind >= 0 && kind < sots::kWorkKinds) sim_->command_set_priority(static_cast<sots::WorkKind>(kind), priority);
}

void SotsSettlement::debug_bond(int a, int b, int delta, int cause) {   // M75
    if (ready() && std::min(a, b) >= 0 && std::max(a, b) < get_person_count()) sim_->debug_bond(a, b, delta, static_cast<uint8_t>(cause));
}

bool SotsSettlement::debug_reconcile(int a, int b) {
    return ready() && std::min(a, b) >= 0 && std::max(a, b) < get_person_count() && sim_->debug_reconcile(a, b);
}

void SotsSettlement::debug_kill(int id) {
    if (ready() && id >= 0 && id < static_cast<int>(sim_->people().size()) && !sim_->people()[id].dead)
        sim_->kill(id, sots::DeathCause::OldAge);
}

// M23: {person, name, x, y, carried, rotting, rot} for lik som ligger ute eller bæres (bæreren holder liket)
Array SotsSettlement::get_corpses() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Corpse& c : sim_->corpses()) {
        if (c.state != sots::CorpseState::Lying && c.state != sots::CorpseState::Carried && c.state != sots::CorpseState::Missing) continue;
        const sots::Person& p = sim_->people()[c.person];
        Dictionary d;
        d["person"] = c.person;
        d["name"] = gstr(p.first_name + " " + p.patronym);
        const bool carried = c.state == sots::CorpseState::Carried && c.carrier >= 0;
        d["x"] = carried ? sim_->agents()[c.carrier].x : c.x;
        d["y"] = carried ? sim_->agents()[c.carrier].y : c.y;
        d["carried"] = carried;
        d["missing"] = c.state == sots::CorpseState::Missing;   // v1.05: restene av en savnet
        d["rotting"] = c.rot >= sim_->params().corpse_rot_days;
        d["rot"] = c.rot;
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_person_count() const { return ready() ? static_cast<int>(sim_->people().size()) : 0; }

PackedVector2Array SotsSettlement::get_positions() const {
    PackedVector2Array a;
    if (!ready()) return a;
    a.resize(static_cast<int64_t>(sim_->agents().size()));
    for (size_t i = 0; i < sim_->agents().size(); ++i) a.set(i, Vector2(sim_->agents()[i].x, sim_->agents()[i].y));
    return a;
}

// M41: jobbslaget per person (JobKind), for arbeidslydene
PackedByteArray SotsSettlement::get_job_kinds() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.job.kind));
    return a;
}

PackedByteArray SotsSettlement::get_states() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.state));
    return a;
}

PackedByteArray SotsSettlement::get_sexes() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (auto& p : sim_->people()) a.push_back(static_cast<uint8_t>(p.sex));
    return a;
}

PackedFloat32Array SotsSettlement::get_ages() const {
    PackedFloat32Array a;
    if (!ready()) return a;
    for (auto& p : sim_->people())
        a.push_back(static_cast<float>(static_cast<double>(sim_->tick() - p.birth_tick) / sots::kTicksPerLifeYear));
    return a;
}

Variant SotsSettlement::person_ref(int id) const {
    if (id < 0 || id >= get_person_count()) return Variant();
    const sots::Person& p = sim_->people()[id];
    Dictionary d;
    d["id"] = id;
    d["name"] = gstr(p.first_name + " " + p.patronym);
    d["dead"] = p.dead;
    d["moved"] = p.death_cause == sots::DeathCause::MovedAway;   // M16
    d["moved_to"] = place_name(p.moved_to);   // M72
    return d;
}

// Livshistorie: arbeid som er gjort, varer båret, byggetimer, strekning og hendelser med dato (eldste først)
Dictionary SotsSettlement::get_life(int id) const {
    Dictionary d;
    if (!ready() || id < 0 || id >= get_person_count()) return d;
    const sots::PersonLog& lg = sim_->life_log(id);
    static const char* kWork[] = {
        "", "Loads delivered to store", "Logs picked up", "Trees felled", "Loads to building sites", "Building shifts",
        "Trees and boulders cleared", "Loads to store", "Meals", "Times warmed up", "Tiles sown", "Tiles harvested",
        "Loads from fields and stacks", "Logs fetched to the woodshed", "Times split firewood", "Loads of firewood to houses",
        "Times broke stone or ore", "Loads of hay to the cowshed", "Times milked and made cheese", "Loads of grass hung on the hesje",
        "Repairs", "Catching trips (fishing and hunting)", "Areas explored", "Graves dug", "Funerals attended",
        "Loads of manure to the fields", "Loads to mill, saw and loom", "Times milled, sawed, smelted or wove",
        "Loads of grain moved to the granary", "Window panes and stoves fitted",
        "Times fought a fire", "Loads of fish hung on the drying rack", "Loads of stockfish taken down",   // M47, M48
        "Logs put in the river",   // M56
        "Road tiles built", "Trade trips to town",   // M61, M62
        "Loads carried from the trading post", "Loads carried to the trading post",
        "Days of work on the road out of the valley",   // M73
        "Journeys to a new home", "Trips with help for a neighbour"};   // M72
    static_assert(sizeof(kWork) / sizeof(kWork[0]) == sots::kJobKindCount, "ett navn per JobKind");
    Array work;
    for (int k = 1; k < sots::kJobKindCount; ++k) {
        if (lg.done[k] <= 0) continue;
        Dictionary w;
        w["text"] = String::utf8(kWork[k]);
        w["n"] = lg.done[k];
        work.push_back(w);
    }
    d["work"] = work;
    Dictionary carried;
    for (int g = 0; g < sots::kGoodCount; ++g)
        if (lg.carried[g] > 0) carried[kGoodKeys[g]] = lg.carried[g];
    d["carried"] = carried;
    d["build_hours"] = lg.build_ticks * 24.0 / sim_->ticks_per_day();
    d["walked_tiles"] = lg.walked;
    static const char* kSeason[] = {"spring", "summer", "autumn", "winter"};
    Array events;
    for (const sots::LifeEvent& e : lg.events) {
        Dictionary ev;
        const int64_t in_year = e.tick % sots::kTicksPerYear;
        const int day = static_cast<int>(in_year * 365 / sots::kTicksPerYear);
        const int season = day < 60 ? 0 : day < 150 ? 1 : day < 210 ? 2 : 3;
        const int season_start[] = {0, 60, 150, 210};
        ev["tick"] = e.tick;
        ev["date"] = String::utf8((std::string("Year ") + std::to_string(e.tick / sots::kTicksPerYear + 1) + ", " +
                                   kSeason[season] + " day " + std::to_string(day - season_start[season] + 1)).c_str());
        auto name = [&](int p) -> String {
            if (p < 0 || p >= get_person_count()) return String("?");
            const sots::Person& q = sim_->people()[p];
            return gstr(q.first_name + " " + q.patronym);
        };
        String text;
        switch (e.kind) {
            case sots::LifeKind::Arrived: text = String::utf8("Came to the valley as a settler"); break;
            case sots::LifeKind::Born: text = String::utf8("Born, child of ") + name(e.a); break;
            case sots::LifeKind::Married: text = String::utf8("Married ") + name(e.a); break;
            case sots::LifeKind::Child: text = String::utf8("Had a child, ") + name(e.a); break;
            case sots::LifeKind::Workplace: text = String::utf8("Started work at ") + building_label(e.a); break;
            case sots::LifeKind::LostKin: text = String::utf8("Lost ") + name(e.a); break;
            case sots::LifeKind::Widowed: text = String::utf8("Widowed by the death of ") + name(e.a); break;
            case sots::LifeKind::Skilled: {   // M53
                static const char* kSkilled[] = {"woodcutter", "farmer", "builder", "craftsman", "hunter and fisher", "stockman"};
                text = String::utf8(e.a % 100 >= 80 ? "Became a master " : "Became a skilled ") +
                       String::utf8(kSkilled[std::clamp(e.a / 100, 0, 5)]);
                break;
            }
            case sots::LifeKind::TookFarm: text = String::utf8("Took over the farm ") + building_label(e.a); break;   // M54
            case sots::LifeKind::Retired:
                text = e.a >= 0 ? String::utf8("Handed over the farm and moved to ") + building_label(e.a)
                                : String::utf8("Handed over the farm and stayed on as a retired lodger");
                break;
            case sots::LifeKind::Marked:   // M58
                text = String::utf8(e.a == sots::kMarkScar ? "Escaped a slide with a scar on the cheek"
                                    : e.a == sots::kMarkBurn ? "Burned in a house fire"
                                    : e.a == sots::kMarkPox  ? "Survived the epidemic, but the pockmarks stayed"
                                                             : "Nearly froze to death; the nose was frostbitten");
                break;
            case sots::LifeKind::Died:
                if (sim_->missing(id)) { text = String::utf8("Never came home, and is missing"); break; }   // v1.05
                text = String::utf8("Died of ") + String::utf8(kDeathCauses[std::clamp(e.a, 0, static_cast<int>(sizeof(kDeathCauses) / sizeof(kDeathCauses[0])) - 1)]);
                break;
            case sots::LifeKind::Funeral:
                text = String::utf8("Buried, ") + String::num_int64(e.a) + String::utf8(" mourners");
                break;
            case sots::LifeKind::Emigrated: text = String::utf8("Moved away from the settlement"); break;
            case sots::LifeKind::Immigrated: text = String::utf8("Moved to the settlement"); break;
            case sots::LifeKind::Friend: text = String("Became friends with ") + name(e.a); break;   // M75
            case sots::LifeKind::Foe: text = String("Fell out with ") + name(e.a); break;
            case sots::LifeKind::MovedFrom: text = String("Moved here from ") + (e.a == sim_->place() ? String("this settlement") : place_name(e.a)); break;   // M72
            case sots::LifeKind::MovedTo: text = e.a == sim_->place() ? String("Moved to this settlement") : String("Moved to ") + place_name(e.a); break;
        }
        ev["text"] = text;
        events.push_back(ev);
    }
    d["events"] = events;
    return d;
}

Dictionary SotsSettlement::get_family_tree(int id) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const auto& people = sim_->people();
    auto refs = [&](const std::vector<int>& ids) {
        Array a;
        for (int i : ids)
            if (i >= 0) a.push_back(person_ref(i));
        return a;
    };
    const sots::Person& p = people[id];
    std::vector<int> parents{p.father, p.mother}, grand, grandkids;
    for (int par : parents)
        if (par >= 0) { grand.push_back(people[par].father); grand.push_back(people[par].mother); }
    for (int c : p.children)
        for (int g : people[c].children) grandkids.push_back(g);
    d["grandparents"] = refs(grand);
    d["parents"] = refs(parents);
    d["self"] = refs({id});
    d["partner"] = refs({p.partner});
    d["siblings"] = refs(sim_->siblings(id));
    d["children"] = refs(p.children);
    d["grandchildren"] = refs(grandkids);
    return d;
}

Dictionary SotsSettlement::get_look(int id) const { return get_look_at_age(id, -1.0); }

String SotsSettlement::describe_look(int id) const {
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), String(), "SotsSettlement: ukjent person");
    return String::utf8(sim_->describe_look(id).c_str());
}

Dictionary SotsSettlement::get_look_at_age(int id, double age) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const sots::Look l = sim_->build_look(id, age);
    Dictionary look;
    for (const auto& [k, v] : l.values) look[String::utf8(k.c_str())] = v;
    d["id"] = id;
    d["sex"] = l.sex == sots::Sex::Male ? "male" : "female";
    d["age"] = l.age;
    d["region"] = l.region >= 0 ? String::utf8(sots::region_names()[l.region].c_str()) : String();
    d["look"] = look;
    d["mood"] = String(l.mood);
    Dictionary dress;
    PackedStringArray marks;   // fase 2
    if (l.marks & sots::kMarkScar) marks.push_back("scar");
    if (l.marks & sots::kMarkBurn) marks.push_back("burn");
    if (l.marks & sots::kMarkPox) marks.push_back("pox");
    if (l.marks & sots::kMarkFrost) marks.push_back("frost");
    d["marks"] = marks;
    dress["farmer"] = l.farmer;
    dress["winter"] = l.winter;
    dress["wool"] = l.wool;
    dress["leather"] = l.leather;
    d["dress"] = dress;
    d["key"] = static_cast<int64_t>(sots::look_key(l));
    return d;
}

Dictionary SotsSettlement::get_person(int id) const {
    Dictionary d;
    ERR_FAIL_COND_V_MSG(!ready() || id < 0 || id >= get_person_count(), d, "SotsSettlement: ukjent person");
    const sots::Person& p = sim_->people()[id];
    const sots::Agent& a = sim_->agents()[id];
    d["id"] = id;
    d["name"] = gstr(p.first_name + " " + p.patronym);
    d["first_name"] = gstr(p.first_name);
    d["patronym"] = gstr(p.patronym);
    d["sex"] = p.sex == sots::Sex::Male ? "man" : "woman";
    d["age"] = sim_->life_age(id);
    d["pregnant"] = sim_->pregnant(id);
    d["look_key"] = static_cast<int64_t>(sots::look_key(sim_->build_look(id)));   // M58
    {   // M53: ferdighetene (0–100) i rekkefølgen hogst, jordbruk, bygging, håndverk, fangst, stell
        PackedInt32Array sk;
        for (int k = 0; k < sots::kSkillCount; ++k) sk.push_back(p.skills[k]);
        d["skills"] = sk;
    }
    {   // M51: sykdom
        static const char* kSick[] = {"", "a cold", "pneumonia", "dysentery", "the epidemic"};
        const sots::Sickness& k = sim_->sickness_of(id);
        d["sick"] = String::utf8(kSick[std::min<int>(k.kind, 4)]);
        d["sick_day"] = static_cast<int>(k.progress) + 1;
        d["sick_days"] = static_cast<int>(k.length + 0.5f);
        d["sick_severity"] = k.severity;
        d["healer_near"] = k.kind != 0 && sim_->healer_near(id);
    }
    d["stunted"] = p.stunted;
    Array genes;
    for (size_t g = 0; g < p.genome.genes.size(); ++g) {
        Dictionary gd;
        gd["name"] = g < static_cast<size_t>(gene_names_.size()) ? gene_names_[g] : String::num_int64(g);
        String al;
        for (uint8_t a : p.genome.genes[g]) {
            const bool known = g < gene_alleles_.size() && a < gene_alleles_[g].size();
            al += known ? gene_alleles_[g][a] : String::num_int64(a);
        }
        gd["alleles"] = al;
        gd["expressed"] = sots::gene_expressed(sim_->people_data(), p.genome, static_cast<int>(g));   // M32: dominans
        const int ph = sots::gene_phenotype(p.genome, static_cast<int>(g));
        gd["phenotype"] = g < gene_phenotypes_.size() && ph < gene_phenotypes_[g].size() ? gene_phenotypes_[g][ph] : String();
        genes.push_back(gd);
    }
    d["genes"] = genes;
    Array sibs;
    for (int s : sim_->siblings(id)) sibs.push_back(person_ref(s));
    d["siblings"] = sibs;
    PackedStringArray traits;
    for (int t : p.traits) traits.push_back(t < trait_names_.size() ? trait_names_[t] : String::num_int64(t));
    d["traits"] = traits;
    d["household"] = p.household;
    d["mother"] = person_ref(p.mother);
    d["father"] = person_ref(p.father);
    d["partner"] = person_ref(p.partner);
    Array children;
    for (int c : p.children) children.push_back(person_ref(c));
    d["children"] = children;
    d["state"] = String::utf8(kStateNames[static_cast<int>(a.state)]);
    d["job"] = job_text(id);
    d["task"] = task_text(id);
    d["class"] = String::utf8(sim_->household_class(p.household) == sots::HouseholdClass::Farmer ? "farmer" : "cottar");   // M40
    d["retired"] = p.kaar;   // M54: kårfolk
    d["carrying"] = a.carry;
    d["carrying_good"] = a.carry > 0 ? good_name(static_cast<int>(a.carry_good)) : String();
    d["target"] = Vector2i(a.tx, a.ty);
    const sots::Needs& n = sim_->needs()[id];
    d["hunger"] = n.hunger;
    d["packed"] = n.packed;   // v0.93: niste
    d["warmth"] = n.warmth;
    d["health"] = n.health;
    d["dead"] = p.dead;
    d["missing"] = p.dead && sim_->missing(id);   // v1.05
    d["death_cause"] = String::utf8(kDeathCauses[static_cast<int>(p.death_cause)]);
    // M16: flyttet, og hvor lenge husstanden har vært misfornøyd (dager igjen = leave_days − unhappy_days)
    d["moved"] = p.death_cause == sots::DeathCause::MovedAway;
    d["moved_to"] = place_name(p.moved_to);   // M72
    d["came_from"] = place_name(p.came_from);
    d["came_year"] = 0;
    for (const sots::LifeEvent& e : sim_->life_log(id).events)
        if (e.kind == sots::LifeKind::MovedFrom) d["came_year"] = static_cast<int>(e.tick / sots::kTicksPerYear) + 1;
    d["leaving"] = sim_->departing(id);
    static const char* const kBondWhy[] = {"", "work together", "neighbours", "put out the fire", "came to the funeral", "the inheritance",
                                           "the fire that spread", "the assembly", "a quarrel"};   // M75, BondCause
    Array friends, foes;   // {id, name, value, why}, sterkest først
    std::vector<sots::Bond> bonds = p.dead ? std::vector<sots::Bond>{} : p.bonds;
    std::stable_sort(bonds.begin(), bonds.end(), [](const sots::Bond& a, const sots::Bond& b) { return std::abs(a.value) > std::abs(b.value); });
    for (const sots::Bond& b : bonds) {
        const bool friendly = b.value >= sim_->params().bond_friend;
        if (!friendly && b.value > sim_->params().bond_foe) continue;
        const sots::Person& o = sim_->people()[b.other];
        Dictionary k;
        k["id"] = b.other;
        k["name"] = gstr(o.first_name + " " + o.patronym);
        k["value"] = static_cast<int>(b.value);
        k["why"] = String(kBondWhy[std::min<size_t>(b.cause, std::size(kBondWhy) - 1)]);
        (friendly ? friends : foes).push_back(k);
    }
    d["friends"] = friends;
    d["foes"] = foes;
    const int hh = p.household;
    const int unhappy = hh >= 0 && hh < static_cast<int>(sim_->households().size()) ? sim_->households()[hh].unhappy_days : 0;
    d["unhappy_days"] = unhappy;
    d["leave_in_days"] = unhappy > 0 ? sim_->params().leave_days - unhappy : -1;
    // M15: humør og sorg; grunnene hentes med get_mood_reasons (bare for personpanelet, avklaring 9)
    d["mood"] = n.mood;
    d["grief"] = n.grief;
    String grief_for;
    if (n.grief_for >= 0 && n.grief_for < get_person_count()) {
        const sots::Person& g = sim_->people()[n.grief_for];
        grief_for = gstr(g.first_name + " " + g.patronym);
    }
    d["grief_for"] = grief_for;
    return d;
}

// M15: grunnene til humørmålet som norske tekster, i kjernens faste rekkefølge (hus, sult, kulde, kost, sorg)
PackedStringArray SotsSettlement::get_mood_reasons(int id) const {
    if (!ready() || id < 0 || id >= get_person_count() || sim_->people()[id].dead) return PackedStringArray();
    const sots::Needs& n = sim_->needs()[id];
    String grief_for;
    if (n.grief_for >= 0 && n.grief_for < get_person_count()) {
        const sots::Person& g = sim_->people()[n.grief_for];
        grief_for = gstr(g.first_name + " " + g.patronym);
    }
    PackedStringArray reasons;
    for (const sots::MoodPart& m : sim_->mood_parts(id)) {
        switch (m.reason) {
            case sots::MoodReason::House: reasons.push_back(String::utf8("has a house")); break;
            case sots::MoodReason::NoHouse: reasons.push_back(String::utf8("no house")); break;
            case sots::MoodReason::Hungry: reasons.push_back(String::utf8("hungry")); break;
            case sots::MoodReason::Cold: reasons.push_back(String::utf8("cold")); break;
            case sots::MoodReason::Variety: reasons.push_back(String::utf8("varied food")); break;
            case sots::MoodReason::Grief:
                reasons.push_back(grief_for.is_empty() ? String::utf8("grieving") : String::utf8("grieving for ") + grief_for);
                break;
            case sots::MoodReason::Corpses: reasons.push_back(String::utf8("bodies rotting in the settlement")); break;   // M23
            case sots::MoodReason::Church:   // M40
                reasons.push_back(String::utf8(m.value > 0 ? "church nearby" : "long way to church (church duty)"));
                break;
            case sots::MoodReason::Windows: reasons.push_back(String::utf8("bright windows")); break;   // M42
            case sots::MoodReason::Smoke: reasons.push_back(String::utf8("smoke in the house (open hearth)")); break;
            case sots::MoodReason::FineHouse: reasons.push_back(String::utf8("fine house")); break;
            case sots::MoodReason::Gallery: reasons.push_back(String("the gallery")); break;   // M45
            case sots::MoodReason::Privy: reasons.push_back(String("the privy")); break;
            case sots::MoodReason::Decor: reasons.push_back(String::utf8("decoration and rose painting nearby")); break;
            case sots::MoodReason::Fire: reasons.push_back(String::utf8("the house burned down")); break;   // M47
            case sots::MoodReason::Sickness: reasons.push_back(String::utf8("someone at home is sick")); break;   // M51
            case sots::MoodReason::News: reasons.push_back(String::utf8("letters and news from town")); break;   // M62
            case sots::MoodReason::Case: reasons.push_back(String("what the assembly decided")); break;   // M76
            case sots::MoodReason::Friends: reasons.push_back(String("good friends")); break;   // M75
            case sots::MoodReason::Feud: reasons.push_back(String("an enemy close by")); break;
            case sots::MoodReason::Holiday:   // M55
                reasons.push_back(String::utf8(m.value > 0 ? "the holiday" : "a poor Yule"));
                break;
            case sots::MoodReason::Kaar:   // M54
                reasons.push_back(String::utf8(m.value > 0 ? "a good retirement in their own cottage"
                                                               : "retired without a cottage of their own"));
                break;
            case sots::MoodReason::Policy:
                reasons.push_back(String::utf8("settlement law: ") + String::utf8(sots::policy_name(sim_->policy())) +
                                  (sim_->policy2() == sots::Policy::None ? String() : String(" and ") + String::utf8(sots::policy_name(sim_->policy2()))) +
                                  String::utf8(m.value > 0 ? " (gains from it)" : " (loses from it)"));
                break;
        }
    }
    return reasons;
}

int SotsSettlement::get_person_at(double x, double y, double radius) const {
    return ready() ? sim_->person_at(static_cast<float>(x), static_cast<float>(y), static_cast<float>(radius)) : -1;
}

PackedVector2Array SotsSettlement::get_path(int id) const {
    PackedVector2Array a;
    if (!ready() || id < 0 || id >= get_person_count()) return a;
    const sots::Agent& ag = sim_->agents()[id];
    const int w = sim_->cost().w;
    a.push_back(Vector2(ag.x, ag.y));
    for (size_t k = ag.path_i; k < ag.path.size(); ++k)
        a.push_back(Vector2(ag.path[k] % w + 0.5f, ag.path[k] / w + 0.5f));
    return a;
}

void SotsSettlement::command_all_go(int x, int y) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_all_go(x, y);
}

String SotsSettlement::good_name(int g) const {
    if (g < 0 || g >= static_cast<int>(sim_->goods().size())) return String();
    return gstr(sim_->goods()[g].name).to_lower();
}

String SotsSettlement::job_text(int id) const {
    if (sim_->people()[id].dead) return String::utf8("dead");
    int wp = sim_->workplace(id);
    if (wp >= 0) {
        const sots::BuildingType& t = sim_->building_types()[sim_->buildings()[wp].type];
        if (t.meadow) return String::utf8("mower at ") + building_label(wp);
        if (t.field) return String::utf8("field worker at ") + building_label(wp);
        if (t.firewood_per_timber > 0) return String::utf8("woodcutter at ") + building_label(wp);
        if (t.quarry) return String::utf8("stonecutter at ") + building_label(wp);
        if (t.fishery) return String::utf8("fisher at ") + building_label(wp);   // M14
        if (t.mill) return String::utf8("miller at ") + building_label(wp);   // M26
        if (t.explorer) return String::utf8("explorer at ") + building_label(wp);   // M22
        if (t.seter) return String::utf8("dairymaid at ") + building_label(wp);   // M12
        if (t.cows_capacity > 0) return String::utf8("cowhand at ") + building_label(wp);
        return String::utf8("lumberjack at ") + building_label(wp);
    }
    if (sim_->can_work(id)) return "worker";
    return sim_->life_age(id) < 15 ? "child" : "elder";
}

String SotsSettlement::task_text(int id) const {
    const sots::Agent& a = sim_->agents()[id];
    const sots::Job& j = a.job;
    if (a.state == sots::AgentState::Dead) return String::utf8("dead");
    if (const int dir = sim_->expedition_dir(id); dir >= 0)   // M37
        return String::utf8(sim_->away(id) ? "on a long trip in the neighbouring valley to the " : "setting out on a long trip to the ") + String::utf8(kDirNames[dir]);
    switch (j.kind) {
        case sots::JobKind::Deliver: return String::utf8("carrying ") + good_name(static_cast<int>(a.carry_good)) + " to store";
        case sots::JobKind::Eat: return "eating";
        case sots::JobKind::WarmUp: return "warming up";
        case sots::JobKind::Sow: return String::utf8("sowing at ") + building_label(j.building);
        case sots::JobKind::Harvest:
            return String::utf8(sim_->building_types()[sim_->buildings()[j.building].type].meadow ? "mowing grass at " : "harvesting at ") +
                   building_label(j.building);
        case sots::JobKind::HaulFromStack: {
            const sots::BuildingType& st = sim_->building_types()[sim_->buildings()[j.building].type];
            return String::utf8("fetching ") + good_name(static_cast<int>(st.hay_rack ? sots::Good::Hay
                                                                           : st.field ? sim_->buildings()[j.building].stack_good   // M74
                                                                           : st.quarry ? st.quarry_good
                                                                           : st.fishery ? st.catch_good()
                                                                           : st.mill ? sim_->buildings()[j.building].mill_out_good
                                                                           : st.cows_capacity > 0 ? st.stack_good()
                                                                                                  : sots::Good::Firewood)).to_lower() +
                   " from " + building_label(j.building);
        }
        case sots::JobKind::Quarry:   // M28: malmgropa graver myrmalm
            return sim_->building_types()[sim_->buildings()[j.building].type].quarry_good == sots::Good::Ore ? "digging bog ore"
                                                                                                            : "breaking stone";
        case sots::JobKind::Fish:   // M14, M29
            return sim_->building_types()[sim_->buildings()[j.building].type].hunt ? "hunting" : "fishing";
        case sots::JobKind::Grind:   // M26, M27
        {
            const sots::Good out = sim_->buildings()[j.building].mill_out_good;
            return String::utf8(out == sots::Good::Planks ? "sawing planks" : out == sots::Good::Iron ? "smelting iron"
                                : out == sots::Good::Clothes ? "weaving clothes" : out == sots::Good::HandTools ? "forging tools"
                                : out == sots::Good::Horseshoes ? "forging horseshoes" : out == sots::Good::Cart ? "building a cart"
                                : out == sots::Good::PackSaddle ? "making a pack saddle" : out == sots::Good::Charcoal ? "burning charcoal"
                                : out == sots::Good::Tar ? "burning tar" : "milling grain");
        }
        case sots::JobKind::FetchToMill: {
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return j.stage == 0 ? String::utf8("fetching ") + g + " for " + building_label(j.dest_building)
                                : String::utf8("carrying ") + g + " to " + building_label(j.dest_building);
        }
        case sots::JobKind::Install:   // M42
            return j.stage == 0 ? String::utf8("fetching ") + good_name(static_cast<int>(j.good)).to_lower() + " for " +
                                      building_label(j.dest_building)
                                : String::utf8(j.good == sots::Good::Glass ? "fitting glass in " : "fitting a stove in ") +
                                      building_label(j.dest_building);
        case sots::JobKind::CargoIn: {   // M73
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return j.building >= 0 ? String::utf8("fetching ") + g + String::utf8(" at ") + building_label(j.building)
                                   : String::utf8("fetching ") + g + String::utf8(" that was left behind");
        }
        case sots::JobKind::CargoOut: {
            const String g = good_name(static_cast<int>(j.good)).to_lower();
            return (j.stage == 0 ? String::utf8("fetching ") : String::utf8("carrying ")) + g +
                   (j.stage == 0 ? String::utf8(" for ") : String::utf8(" to ")) + building_label(j.dest_building);
        }
        case sots::JobKind::Restock:   // spilletest: korn til kornlåven
            return String::utf8("fetching ") + good_name(static_cast<int>(j.good)).to_lower() + " for " +
                   building_label(j.dest_building);
        case sots::JobKind::Milk: return "making cheese";
        case sots::JobKind::HangHay:   // M10
            return j.stage == 0 ? String::utf8("fetching grass at ") + building_label(j.building)
                                : String::utf8("hanging grass on ") + building_label(j.dest_building);
        case sots::JobKind::FetchHay:
            return j.stage == 0 ? String::utf8("fetching hay for ") + building_label(j.dest_building)
                                : String::utf8("carrying hay to ") + building_label(j.dest_building);
        case sots::JobKind::Repair:   // M11
            return j.stage == 0 ? String::utf8("fetching timber for ") + building_label(j.dest_building)
                                : String::utf8("repairing ") + building_label(j.dest_building);
        case sots::JobKind::FetchTimber:
            return j.stage == 0 ? String::utf8("fetching timber for ") + building_label(j.dest_building)
                                : String::utf8("carrying timber to ") + building_label(j.dest_building);
        case sots::JobKind::Chop: return "splitting firewood";
        case sots::JobKind::HaulFirewood:
            return j.stage == 0 ? String::utf8("fetching firewood for ") + building_label(j.dest_building)
                                : String::utf8("carrying firewood to ") + building_label(j.dest_building);
        case sots::JobKind::PickupGround: return "fetching a log";
        case sots::JobKind::Fell: return "felling a tree";
        case sots::JobKind::Clear: return String("clearing the site for ") + building_label(j.dest_building);
        case sots::JobKind::HaulToSite:
            return (j.stage == 0 ? String::utf8("fetching ") : String::utf8("carrying ")) + good_name(static_cast<int>(j.good)) +
                   " to " + building_label(j.dest_building);
        case sots::JobKind::Build: return String("building ") + building_label(j.dest_building);
        case sots::JobKind::Bury: {   // M23
            const sots::Person& p = sim_->people()[sim_->corpses()[j.dest_building].person];
            const String who = gstr(p.first_name + " " + p.patronym);
            return j.stage == 0 ? String::utf8("fetching the body of ") + who
                 : j.stage == 1 ? String::utf8("carrying ") + who + String::utf8(" to the graveyard")
                                : String::utf8("digging a grave for ") + who;
        }
        case sots::JobKind::FetchManure:   // M25
            return j.stage == 0 ? String::utf8("fetching manure at ") + building_label(j.building)
                                : String::utf8("spreading manure on ") + building_label(j.dest_building);
        case sots::JobKind::BuildRoad:   // M61
            return String::utf8("building the road");
        case sots::JobKind::Depart:   // M72
            return j.stage == 0 ? String("leaving for a new home") : String("waiting for the others at the edge of the valley");
        case sots::JobKind::Aid: {
            const String to = place_name(j.dest_building);
            return j.stage == 0 ? String("fetching help for ") + to : j.stage == 1 ? String("setting out with help for ") + to
                 : j.stage == 2 ? String("away with help for ") + to : String("coming home from ") + to;
        }
        case sots::JobKind::RoadOut: {   // M73
            const String to = String::utf8("the road to ") + town_name_of(*sim_, sim_->road_out().town);
            return j.stage == 0 ? String::utf8("leaving to build ") + to
                 : j.stage == 1 ? String::utf8("away building ") + to
                                : String::utf8("coming home from the road work");
        }
        case sots::JobKind::Market: {   // M62
            const int k = sim_->trade_partner(false);
            const String town = k >= 0 ? gstr(sim_->town_links()[k].info.name) : String("town");
            return j.stage == 0 ? String::utf8("loading goods at the trading post for the trip to ") + town
                 : j.stage == 1 ? String::utf8("travelling to ") + town + String::utf8(" with goods")
                 : j.stage == 2 ? String::utf8("away trading in ") + town
                                : String::utf8("coming home from ") + town;
        }
        case sots::JobKind::DropLogs:   // M56
            return String::utf8("carrying a log to the river for log driving");
        case sots::JobKind::Mourn: {
            const sots::Person& p = sim_->people()[sim_->corpses()[j.dest_building].person];
            return String::utf8("following ") + gstr(p.first_name) + String::utf8(" to the grave");
        }
        default: break;
    }
    if (a.carry > 0) return String::utf8("carrying ") + good_name(static_cast<int>(a.carry_good));
    return a.state == sots::AgentState::Idle ? "idle" : String::utf8("walking");
}

PackedByteArray SotsSettlement::get_carrying() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (const sots::Agent& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.carry));
    return a;
}

PackedByteArray SotsSettlement::get_carrying_goods() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (const sots::Agent& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.carry_good));
    return a;
}

PackedByteArray SotsSettlement::get_needs() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (size_t k = 0; k < sim_->people().size(); ++k) {
        const sots::Needs& n = sim_->needs()[k];
        uint8_t bits = 0;
        if (sim_->people()[k].dead) bits |= 4;
        else if (sim_->away(static_cast<int>(k))) bits |= 8;   // M37: på langtur – vises ikke
        else {
            if (n.hunger >= kHungryAt) bits |= 1;
            if (n.warmth <= kFreezingAt) bits |= 2;
            if (sim_->sick(static_cast<int>(k))) bits |= 16;   // M51: syk – blek figur
        }
        a.push_back(bits);
    }
    return a;
}

void SotsSettlement::debug_mark(int id, int marks) {
    if (!ready() || id < 0 || id >= get_person_count()) return;
    for (int k = 1; k <= sots::kMarkFrost; k <<= 1)
        if (marks & k) sim_->mark(id, static_cast<sots::PersonMark>(k));
}

int SotsSettlement::get_alive_count() const { return ready() ? sim_->alive_count() : 0; }

}  // namespace godot
