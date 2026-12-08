#include "sots_settlement.h"

#include <cmath>
#include <cstring>

#include <godot_cpp/core/class_db.hpp>

namespace godot {

namespace {
std::string utf8(const String& s) { return s.utf8().get_data(); }
String gstr(const std::string& s) { return String::utf8(s.c_str()); }
const char* kStateNames[] = {"ledig", "venter på vei", "går"};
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

    auto sim = std::make_unique<sots::Settlement>(valley->get_shared(), pd, static_cast<uint64_t>(seed));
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

}  // namespace godot
