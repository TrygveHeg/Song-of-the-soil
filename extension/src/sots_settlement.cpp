#include "sots_settlement.h"

#include <cmath>
#include <cstring>

#include <godot_cpp/core/class_db.hpp>

namespace godot {

namespace {
std::string utf8(const String& s) { return s.utf8().get_data(); }
String gstr(const std::string& s) { return String::utf8(s.c_str()); }
const char* kStateNames[] = {"ledig", "venter på vei", "går", "arbeider"};
}  // namespace

void SotsSettlement::_bind_methods() {
    ClassDB::bind_method(D_METHOD("start", "valley", "x", "y", "data", "seed"), &SotsSettlement::start);
    ClassDB::bind_method(D_METHOD("step", "n"), &SotsSettlement::step);
    ClassDB::bind_method(D_METHOD("get_tick"), &SotsSettlement::get_tick);
    ClassDB::bind_method(D_METHOD("get_calendar"), &SotsSettlement::get_calendar);
    ClassDB::bind_method(D_METHOD("get_origin"), &SotsSettlement::get_origin);
    ClassDB::bind_method(D_METHOD("get_person_count"), &SotsSettlement::get_person_count);
    ClassDB::bind_method(D_METHOD("get_positions"), &SotsSettlement::get_positions);
    ClassDB::bind_method(D_METHOD("get_states"), &SotsSettlement::get_states);
    ClassDB::bind_method(D_METHOD("get_sexes"), &SotsSettlement::get_sexes);
    ClassDB::bind_method(D_METHOD("get_ages"), &SotsSettlement::get_ages);
    ClassDB::bind_method(D_METHOD("get_person", "id"), &SotsSettlement::get_person);
    ClassDB::bind_method(D_METHOD("get_person_at", "x", "y", "radius"), &SotsSettlement::get_person_at);
    ClassDB::bind_method(D_METHOD("get_path", "id"), &SotsSettlement::get_path);
    ClassDB::bind_method(D_METHOD("get_object_image"), &SotsSettlement::get_object_image);
    ClassDB::bind_method(D_METHOD("command_all_go", "x", "y"), &SotsSettlement::command_all_go);
    ClassDB::bind_method(D_METHOD("get_building_types"), &SotsSettlement::get_building_types);
    ClassDB::bind_method(D_METHOD("can_place", "type_id", "x", "y"), &SotsSettlement::can_place);
    ClassDB::bind_method(D_METHOD("place_building", "type_id", "x", "y"), &SotsSettlement::place_building);
    ClassDB::bind_method(D_METHOD("set_workers", "building_id", "n"), &SotsSettlement::set_workers);
    ClassDB::bind_method(D_METHOD("get_buildings"), &SotsSettlement::get_buildings);
    ClassDB::bind_method(D_METHOD("get_building_at", "x", "y"), &SotsSettlement::get_building_at);
    ClassDB::bind_method(D_METHOD("get_ground_items"), &SotsSettlement::get_ground_items);
    ClassDB::bind_method(D_METHOD("get_stock_total"), &SotsSettlement::get_stock_total);
    ClassDB::bind_method(D_METHOD("get_carrying"), &SotsSettlement::get_carrying);
    ClassDB::bind_method(D_METHOD("take_object_changes"), &SotsSettlement::take_object_changes);
}

bool SotsSettlement::start(const Ref<SotsValley>& valley, int x, int y, const Dictionary& data, int64_t seed) {
    ERR_FAIL_COND_V_MSG(valley.is_null(), false, "SotsSettlement: mangler dal");
    sots::PeopleData pd;
    Array male = data.get("male", Array());
    for (int i = 0; i < male.size(); ++i) {
        Dictionary m = male[i];
        pd.male.push_back({utf8(m.get("name", "")), utf8(m.get("genitive", ""))});
    }
    PackedStringArray female = data.get("female", PackedStringArray());
    for (int i = 0; i < female.size(); ++i) pd.female.push_back(utf8(female[i]));
    Array traits = data.get("traits", Array());
    trait_names_.clear();
    for (int i = 0; i < traits.size(); ++i) trait_names_.push_back(String(Dictionary(traits[i]).get("name", "")));
    pd.trait_count = static_cast<int>(trait_names_.size());
    Array genes = data.get("genes", Array());
    for (int i = 0; i < genes.size(); ++i)
        pd.gene_allele_counts.push_back(static_cast<int>(PackedStringArray(Dictionary(genes[i]).get("alleles", PackedStringArray())).size()));
    ERR_FAIL_COND_V_MSG(pd.male.empty() || pd.female.empty(), false, "SotsSettlement: navnelistene er tomme");

    std::vector<sots::BuildingType> types;
    Array bt = data.get("buildings", Array());
    for (int i = 0; i < bt.size(); ++i) {
        Dictionary b = bt[i];
        sots::BuildingType t;
        t.id = utf8(b.get("id", ""));
        t.name = utf8(b.get("name", ""));
        t.w = b.get("w", 1);
        t.h = b.get("h", 1);
        t.cost_timber = b.get("cost_timber", 0);
        t.work = b.get("work", 0);
        t.slots = b.get("slots", 0);
        t.walkable = b.get("walkable", false);
        t.radius = b.get("radius", 0);
        t.capacity_per_tile = b.get("capacity_per_tile", 0);
        t.housing = b.get("housing", 0);
        ERR_FAIL_COND_V_MSG(t.id.empty() || t.w < 1 || t.h < 1, false, "SotsSettlement: ugyldig byggtype");
        types.push_back(t);
    }
    if (types.empty()) types = sots::default_building_types();
    auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, std::move(types), static_cast<uint64_t>(seed));
    if (!sim->start(x, y)) return false;
    sim_ = std::move(sim);
    return true;
}

void SotsSettlement::step(int n) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    for (int i = 0; i < n; ++i) sim_->step();
}

int64_t SotsSettlement::get_tick() const { return ready() ? sim_->tick() : 0; }

Dictionary SotsSettlement::get_calendar() const {
    Dictionary d;
    sots::Calendar c = ready() ? sim_->calendar() : sots::Calendar{0, 0};
    d["day"] = c.day;
    d["year"] = c.year;
    return d;
}

Vector2i SotsSettlement::get_origin() const { return ready() ? Vector2i(sim_->origin_x(), sim_->origin_y()) : Vector2i(-1, -1); }

int SotsSettlement::get_person_count() const { return ready() ? static_cast<int>(sim_->people().size()) : 0; }

PackedVector2Array SotsSettlement::get_positions() const {
    PackedVector2Array a;
    if (!ready()) return a;
    a.resize(static_cast<int64_t>(sim_->agents().size()));
    for (size_t i = 0; i < sim_->agents().size(); ++i) a.set(i, Vector2(sim_->agents()[i].x, sim_->agents()[i].y));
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
        a.push_back(static_cast<float>(static_cast<double>(sim_->tick() - p.birth_tick) / sots::kTicksPerYear));
    return a;
}

Variant SotsSettlement::person_ref(int id) const {
    if (id < 0 || id >= get_person_count()) return Variant();
    const sots::Person& p = sim_->people()[id];
    Dictionary d;
    d["id"] = id;
    d["name"] = gstr(p.first_name + " " + p.patronym);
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
    d["sex"] = p.sex == sots::Sex::Male ? "mann" : "kvinne";
    d["age"] = static_cast<int>((sim_->tick() - p.birth_tick) / sots::kTicksPerYear);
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
    d["carrying"] = a.carry;
    d["target"] = Vector2i(a.tx, a.ty);
    return d;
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

Ref<Image> SotsSettlement::get_object_image() const {
    ERR_FAIL_COND_V_MSG(!ready(), Ref<Image>(), "SotsSettlement: kall start() først");
    const auto& g = sim_->objects();
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(g.size()));
    memcpy(bytes.ptrw(), g.d.data(), g.size());
    return Image::create_from_data(g.w, g.h, false, Image::FORMAT_R8, bytes);
}

void SotsSettlement::command_all_go(int x, int y) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_all_go(x, y);
}

String SotsSettlement::building_label(int id) const {
    if (id < 0 || id >= static_cast<int>(sim_->buildings().size())) return String();
    const sots::Building& b = sim_->buildings()[id];
    return gstr(sim_->building_types()[b.type].name) + " " + String::num_int64(id + 1);
}

String SotsSettlement::job_text(int id) const {
    int wp = sim_->workplace(id);
    if (wp >= 0) return String::utf8("tømmerhogger ved ") + building_label(wp);
    if (sim_->can_work(id)) return "arbeidsfolk";
    int64_t age = (sim_->tick() - sim_->people()[id].birth_tick) / sots::kTicksPerYear;
    return age < 15 ? "barn" : "eldre";
}

String SotsSettlement::task_text(int id) const {
    const sots::Agent& a = sim_->agents()[id];
    const sots::Job& j = a.job;
    switch (j.kind) {
        case sots::JobKind::Deliver: return String::utf8("bærer tømmer til lager");
        case sots::JobKind::PickupGround: return "henter stokk";
        case sots::JobKind::Fell: return "feller tre";
        case sots::JobKind::Clear: return String("rydder tomta til ") + building_label(j.dest_building);
        case sots::JobKind::HaulToSite:
            return j.stage == 0 ? String::utf8("henter tømmer til ") + building_label(j.dest_building)
                                : String::utf8("bærer tømmer til ") + building_label(j.dest_building);
        case sots::JobKind::Build: return String("bygger ") + building_label(j.dest_building);
        default: break;
    }
    if (a.carry > 0) return String::utf8("bærer tømmer");
    return a.state == sots::AgentState::Idle ? "ledig" : String::utf8("går");
}

Array SotsSettlement::get_building_types() const {
    Array out;
    if (!ready()) return out;
    for (const sots::BuildingType& t : sim_->building_types()) {
        Dictionary d;
        d["id"] = gstr(t.id);
        d["name"] = gstr(t.name);
        d["w"] = t.w;
        d["h"] = t.h;
        d["cost_timber"] = t.cost_timber;
        out.push_back(d);
    }
    return out;
}

bool SotsSettlement::can_place(const String& type_id, int x, int y) const {
    if (!ready()) return false;
    int t = sim_->type_index(utf8(type_id));
    return t >= 0 && sim_->can_place(t, x, y);
}

void SotsSettlement::place_building(const String& type_id, int x, int y) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    int t = sim_->type_index(utf8(type_id));
    ERR_FAIL_COND_MSG(t < 0, "SotsSettlement: ukjent byggtype");
    sim_->command_place(t, x, y);
}

void SotsSettlement::set_workers(int building_id, int n) {
    ERR_FAIL_COND_MSG(!ready(), "SotsSettlement: kall start() først");
    sim_->command_set_workers(building_id, n);
}

Array SotsSettlement::get_buildings() const {
    Array out;
    if (!ready()) return out;
    for (const sots::Building& b : sim_->buildings()) {
        const sots::BuildingType& t = sim_->building_types()[b.type];
        Dictionary d;
        d["id"] = b.id;
        d["type"] = gstr(t.id);
        d["name"] = building_label(b.id);
        d["x"] = b.x;
        d["y"] = b.y;
        d["w"] = t.w;
        d["h"] = t.h;
        d["state"] = b.state == sots::BuildingState::Done ? "ferdig" : "tomt";
        d["timber_delivered"] = b.timber_delivered;
        d["timber_cost"] = t.cost_timber;
        d["work_done"] = b.work_done;
        d["work_total"] = t.work;
        Array workers;
        for (int w : b.workers) workers.push_back(person_ref(w));
        d["workers"] = workers;
        d["workers_wanted"] = b.workers_wanted;
        d["slots"] = t.slots;
        d["stock"] = b.stock;
        d["capacity"] = t.w * t.h * t.capacity_per_tile;
        d["household"] = b.household;
        d["unreachable"] = sim_->unreachable(b);
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_building_at(int x, int y) const { return ready() ? sim_->building_at(x, y) : -1; }

Array SotsSettlement::get_ground_items() const {
    Array out;
    if (!ready()) return out;
    const int w = sim_->cost().w;
    for (auto& [i, c] : sim_->ground_items()) {
        Dictionary d;
        d["x"] = i % w;
        d["y"] = i / w;
        d["count"] = c;
        out.push_back(d);
    }
    return out;
}

int SotsSettlement::get_stock_total() const { return ready() ? sim_->stock_total() : 0; }

PackedByteArray SotsSettlement::get_carrying() const {
    PackedByteArray a;
    if (!ready()) return a;
    for (const sots::Agent& ag : sim_->agents()) a.push_back(static_cast<uint8_t>(ag.carry));
    return a;
}

PackedInt32Array SotsSettlement::take_object_changes() {
    PackedInt32Array a;
    if (!ready()) return a;
    for (int i : sim_->take_object_changes()) a.push_back(i);
    return a;
}

}  // namespace godot
