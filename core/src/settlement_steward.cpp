// M63: bygdestyreren. Ser over bygda hver steward_every-te dag og gjør det en spiller ville gjort: bygger det bygda
// trenger, bemanner etter årstid og lager, setter prioriteringer, legger vei mot tettstedet og handler. Bruker de samme
// kommandoene som spilleren (utføres neste tick) og ingen tilfeldighet. Avledet av balansebot-en (game/tests/balance_bot.gd).
// Her ligger også bygda som handelspartner for andre bygder: hva den har til overs og hva den mangler.
#include <algorithm>
#include <cmath>
#include <map>

#include "sots/objects.hpp"
#include "sots/settlement.hpp"

namespace sots {

namespace {

struct Rect { int x, y, w, h; };

bool touches(const Rect& a, const Rect& b) {   // med en rutes gangvei mellom
    return a.x - 1 < b.x + b.w && b.x < a.x + a.w + 1 && a.y - 1 < b.y + b.h && b.y < a.y + a.h + 1;
}

float max_risk(const Settlement::Hazard& h) { return std::max({h.flood, h.avalanche, h.surge, h.slide, h.rock}); }

}  // namespace

const char* steward_profile_name(int p) {
    static const char* kNames[] = {"farming", "fishing", "forestry", "livestock"};
    return kNames[std::clamp(p, 0, 3)];
}

// Stedene i dalen en bygd kan grunnlegges, best først: god jord, skog i nærheten, ingen naturfare, ikke for langt fra midten
std::vector<std::pair<int, int>> village_origins(const Valley& v) {
    struct S { float score; int x, y; };
    std::vector<S> out;
    const int W = v.w, H = v.h;
    const GridF* risks[] = {&v.flood_risk, &v.avalanche_risk, &v.surge_risk, &v.slide_risk, &v.rock_risk};
    auto cx = [&](int x) { return std::clamp(x, 0, W - 1); };
    auto cy = [&](int y) { return std::clamp(y, 0, H - 1); };
    for (int y = H / 5; y < H * 4 / 5; y += 25)
        for (int x = W / 5; x < W * 4 / 5; x += 25) {
            if (v.ocean(x, y) || v.lake(x, y) || v.river(x, y)) continue;
            bool risky = false;
            for (const GridF* r : risks) {
                if (r->size() == 0) continue;
                for (int dy = -8; dy <= 8 && !risky; dy += 4)
                    for (int dx = -8; dx <= 8; dx += 4) risky = risky || (*r)(cx(x + dx), cy(y + dy)) > 0.05f;
            }
            if (risky) continue;
            float f = 0, t = 0;
            int nf = 0, nt = 0;
            for (int dy = -45; dy <= 45; dy += 9)
                for (int dx = -45; dx <= 45; dx += 9) {
                    t += v.tree_density(cx(x + dx), cy(y + dy));
                    ++nt;
                    if (std::abs(dx) <= 27 && std::abs(dy) <= 27) { f += v.fertility(cx(x + dx), cy(y + dy)); ++nf; }
                }
            const float dx = static_cast<float>(x - W / 2), dy = static_cast<float>(y - H / 2);
            out.push_back({f / nf + 0.7f * std::min(t / nt, 0.5f) - std::sqrt(dx * dx + dy * dy) * 0.0005f, x, y});
        }
    std::stable_sort(out.begin(), out.end(), [](const S& a, const S& b) { return a.score > b.score; });
    std::vector<std::pair<int, int>> r;
    for (const S& s : out) r.push_back({s.x, s.y});
    r.push_back({W / 2, H / 2});
    return r;
}

void Settlement::set_steward(int mode) {
    steward_ = static_cast<uint8_t>(std::clamp(mode, 0, 2));
    if (steward_ != kStewardOff) steward_profile_ = static_cast<uint8_t>(find_profile());
}

// Særpreget etter dalen rundt opphavet: hav med fisk, god jord, mye skog, ellers husdyr
int Settlement::find_profile() const {
    int sea = 0, n = 0;
    float farm = 0, trees = 0;
    for (int dy = -100; dy <= 100; dy += 10)
        for (int dx = -100; dx <= 100; dx += 10) {
            const int x = ox_ + dx, y = oy_ + dy;
            if (!v_->ocean.inside(x, y)) continue;
            ++n;
            if (v_->ocean(x, y)) { ++sea; continue; }
            farm += v_->fertility(x, y);
            trees += v_->tree_density(x, y);
        }
    if (n == 0) return kProfileFarming;
    if (sea * 12 > n) return kProfileFishing;
    if (trees / n > 0.42f && trees > farm) return kProfileForestry;
    if (farm / n > 0.38f) return kProfileFarming;
    return kProfileLivestock;
}

void Settlement::steward_day() {
    if (steward_ == kStewardOff || day_number() % p_.steward_every != 0 || alive_count() == 0) return;
    steward_plan();
}

void Settlement::steward_plan() {
    const Overview ov = overview();
    const int year = calendar().year, day = day_of_year(), today = day_number(), pop = alive_count();
    const Goods stock = stock_totals();
    std::map<std::string, int> have;
    std::vector<Rect> planned;   // det som bestilles nå, før kommandoene er utført
    int open = 0, good_camps = 0;
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed || b.merged) continue;
        ++have[types_[b.type].id];
        if (b.state != BuildingState::Done) ++open;
        else if (types_[b.type].id == "tommerhogst" && trees_in_reach(b) >= 15) ++good_camps;
    }
    // Tomter ingen kan nå (elva, eller isen som gikk) rives, ellers venter styreren på dem for alltid
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Site && !b.merged && !steward_reach(b.x, b.y, b.w, b.h) && demolish_block_reason(b.id).empty()) {
            command_demolish(b.id);
            --have[types_[b.type].id];
            --open;
        }
    steward_staff(ov, stock, day);

    // Uthogd hogst rives, og en ny legges i skogen – men aldri den siste når lageret er tomt for tømmer
    for (const Building& b : buildings_) {
        if (b.state != BuildingState::Done || types_[b.type].id != "tommerhogst") continue;
        const int left = trees_in_reach(b);
        if (left < 0 || left >= 15 || young_trees_in_reach(b) >= 200) continue;
        if ((good_camps > 0 || stock[gi(Good::Timber)] >= 20) && demolish_block_reason(b.id).empty()) {
            command_demolish(b.id);
            --have["tommerhogst"];
        }
    }

    const float wood_days = ov.firewood_days < 0 && ov.houses > 0 ? 1000.f : ov.firewood_days, food_days = ov.food_days;
    int shortage = wood_days >= 250 ? 0 : wood_days >= 150 ? 1 : 2;
    const float winter = day < 120 ? 0.f : day >= 210 ? 365.f - day : 170.f;
    const bool wood_low = wood_days >= 0 && wood_days < winter;
    if (wood_low) shortage += 2;
    if (pop < p_.steward_small) shortage = std::min(shortage, 1);   // M73: flere hogster hjelper ikke når ingen kan stå i dem
    auto priority = [&](WorkKind k, int p) { if (work_priority(k) != p) command_set_priority(k, p); };
    priority(WorkKind::Firewood, wood_low ? kPriorityHigh : kPriorityNormal);
    priority(WorkKind::Supply, wood_low ? kPriorityLow : kPriorityNormal);
    priority(WorkKind::Repair, wood_low ? kPriorityLow : kPriorityNormal);
    // M73: i ei lita bygd ryddes den første åkeren før alt annet, ellers går våronna forbi
    bool field_done = false;
    for (const Building& b : buildings_)
        field_done = field_done || (b.state == BuildingState::Done && !b.merged && types_[b.type].id == "aker");
    const bool clear_first = pop < p_.steward_small && !field_done;
    priority(WorkKind::Clear, clear_first ? kPriorityHigh : kPriorityNormal);

    int cap = 0, used = 0, loose = 0;
    bool store_coming = false;
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed || b.merged || !is_store(b)) continue;
        if (b.state != BuildingState::Done) { store_coming = store_coming || types_[b.type].id == "lager"; continue; }
        cap += store_capacity(b);
        used += store_capacity(b) - store_free(b);
    }
    for (const auto& [tile, n] : ground_) loose += n;
    const bool stores_full = !store_coming && loose >= 20 && used >= cap * 0.9f;

    struct Want { const char* type; int n; int w = -1, h = -1; };
    std::vector<Want> want;
    const int prof = steward_profile_;
    const auto is = [&](int p) { return prof == p ? 1 : 0; };
    want.push_back({"tommerhogst", (pop > 30 ? 2 : 1) + shortage});
    // Skrinn jord gir mindre enn folketallet tilsier: mer åker når maten rekker kort, også etter innhøstingen
    const int lean = year < 1 ? 0 : food_days < 150 ? 2 : food_days < 300 ? 1 : 0;
    want.push_back({"aker", (pop + 24) / 25 + lean, 8, 8});
    want.push_back({"vedskjul", 1 + pop / 45 + shortage});
    want.push_back({"tommerhus", 2});
    want.push_back({"slatteng", 1, 8, 8});
    want.push_back({"hesje", 3});
    // v1.05: ledige hus til unge par og innflyttere, ellers stopper folketallet når alle hus har sin husstand
    int homes = 0, vacant = 0;
    for (const Building& b : buildings_) {
        if (b.state == BuildingState::Removed || b.merged || types_[b.type].housing <= 0 || is_kaar_house(b)) continue;
        ++homes;
        if (b.household < 0) ++vacant;
    }
    const bool thriving = !wood_low && wood_days > 200 && food_days > 200 &&
                          (homes - vacant + p_.steward_spare_houses) * 8 <= p_.steward_max_people + 16;   // husene fylles med barn: taket gjelder senger
    want.push_back({"tommerhus", std::max((std::min(pop, p_.steward_max_people) + 11) / 8, thriving ? homes - vacant + p_.steward_spare_houses : 0)});
    want.push_back({"fjos", 1});
    want.push_back({"fiskebu", 1});
    want.push_back({"lager", stores_full ? std::max(2 + pop / 60, have["lager"] + 1) : 2 + pop / 60, 6, 6});
    want.push_back({"steinbrudd", 1});
    want.push_back({"potetaker", 1 + pop / 80 + lean, 6, 6});
    want.push_back({"stabbur", 1 + pop / 50, 3, 3});
    if (year >= 1) {
        want.push_back({"handelsbu", 1});   // v1.05: tidlig, så bygda kan kjøpe det den mangler
        want.push_back({"urtebu", 1});
        want.push_back({"sagbruk", 1});   // bord må til for kirke, skolestue og våningshus
        want.push_back({"bronn", 1 + pop / 50});
        want.push_back({"jegerbu", 1});
        want.push_back({"utforskerbu", 1});
        want.push_back({"kornlave", 1, 5, 4});
        want.push_back({"slatteng", 2, 8, 8});
        want.push_back({"hesje", 6});
        if (is(kProfileFishing)) { want.push_back({"naust", 1}); want.push_back({"hjell", 1}); }
    }
    if (year >= 2) {
        want.push_back({"sauefjos", 1});
        want.push_back({"vevstue", 1});
        want.push_back({"naust", 1 + is(kProfileFishing)});
        want.push_back({"ulvegrav", 1});
        want.push_back({"aker", (pop + 24) / 25 + lean + is(kProfileFarming), 8, 8});
        want.push_back({"tommerhogst", (pop > 30 ? 2 : 1) + shortage + is(kProfileForestry)});
        if (is(kProfileLivestock)) { want.push_back({"geitefjos", 1}); want.push_back({"slatteng", 3, 8, 8}); want.push_back({"hesje", 9}); }
    }
    if (year >= 3) {
        want.push_back({"kirke", 1});
        want.push_back({"kvernhus", 1});
        want.push_back({"skolestue", 1});
        want.push_back({"hjell", is(kProfileFishing) * 2});
        if (pop >= 40) want.push_back({"stall", 1});
        want.push_back({"gjestgiveri", 1});   // v1.07: når bygda er stor nok (type_available)
        if (trade_post() >= 0) { want.push_back({"kolmile", 1}); want.push_back({"smie", 1}); }   // jernet kjøpes
        if (trade_post_of(true) >= 0) {   // M70: kaia prøves langs og på tvers annenhver gang
            const bool turn = (today / 124) % 2 != 0;
            want.push_back({"kai", 1, turn ? 8 : 3, turn ? 3 : 8});
        }
    }
    // M73: en håndfull nybyggere rekker ikke alt på en gang. Åker, ved og tak først; resten når det står ferdig
    if (pop < p_.steward_small) {
        // Ett bygg som koster tømmer om gangen: ellers tar huset stokkene hogsten trenger, og da kommer det aldri flere
        const int side = pop < 8 ? 6 : 8;
        const auto done = [&](const char* id) {
            int n = 0;
            for (const Building& b : buildings_) n += b.state == BuildingState::Done && !b.merged && types_[b.type].id == id;
            return n;
        };
        const Want first[] = {{"tommerhogst", 1}, {"vedskjul", 1}, {"tommerhus", 1 + pop / 9}};
        const auto no_room = [&](const char* id) {   // fant ikke plass nylig: gå videre til det neste
            const int t = type_index(id);
            return t < 0 || (t < static_cast<int>(steward_failed_.size()) && steward_failed_[t] >= 0 && today - steward_failed_[t] < 120);
        };
        for (const Want& q : first)
            if (done(q.type) < q.n && !no_room(q.type)) {
                want.assign({{"aker", 1, side, side}, q});
                break;
            }
    }
    if (steward_failed_.size() != types_.size()) steward_failed_.assign(types_.size(), -1000);
    for (const Want& q : want) {
        if (open >= 4) break;
        const std::string id = q.type;
        if (wood_low && id != "tommerhogst" && id != "vedskjul" && id != "tommerhus" && !(id == "lager" && stores_full)) continue;
        if (have[id] >= q.n) continue;
        const int t = type_index(id);
        if (t < 0 || today - steward_failed_[t] < 120 || !type_available(t)) continue;
        std::array<int, 4> at{};
        if (!steward_site(t, q.w, q.h, planned.empty() ? nullptr : &planned[0].x, static_cast<int>(planned.size()), at)) {
            steward_failed_[t] = today;
            continue;
        }
        // Grunnmur når steinbruddet har gitt nok: uten den står byggene bare noen år
        int opt = 0;
        if ((types_[t].allowed_options() & kOptFoundation) &&
            stock[gi(Good::Stone)] >= build_cost(t, at[2], at[3], kOptFoundation).stone + 10) opt = kOptFoundation;
        command_place(t, at[0], at[1], at[2], at[3], opt);
        planned.push_back({at[0], at[1], at[2], at[3]});
        ++have[id];
        ++open;
    }

    for (const Building& b : buildings_)   // M74: vekstskifte på åkrene ingen har valgt vekst for
        if (b.state == BuildingState::Done && types_[b.type].field && !types_[b.type].meadow && b.crop_plan == kCropOwn)
            command_set_crop(b.id, kCropRotate);

    if (food_days > 300 && day < 150)   // dyr for korn når maten holder lenge
        for (const Building& b : buildings_) {
            const BuildingType& t = types_[b.type];
            if (b.state != BuildingState::Done || t.cows_capacity <= 0 || t.seter) continue;
            if (b.cows + ordered_animals(b.id) < (t.animal == Animal::Horse ? 1 : 4) && buy_cow_problem(b.id) == 0) { command_buy_cow(b.id); break; }
        }
    steward_road(wood_low);
    if (steward_ == kStewardVillage) steward_trade();
}

// Kan folk komme til tomta? Minst én rute langs kanten må ligge i bygdas område
bool Settlement::steward_reach(int x, int y, int w, int h) const {
    for (int yy = y - 1; yy <= y + h; ++yy)
        for (int xx = x - 1; xx <= x + w; ++xx) {
            const bool edge = yy < y || yy >= y + h || xx < x || xx >= x + w;
            if (edge && regions_.inside(xx, yy) && regions_(xx, yy) == home_region_) return true;
        }
    return false;
}

// Plass til bygget: nærmest mulig opphavet; åker etter jorda og hogst etter skogen. Aldri tett inntil noe annet
bool Settlement::steward_site(int type, int w, int h, const int* planned, int n_planned, std::array<int, 4>& at) const {
    const BuildingType& t = types_[type];
    if (w < 0) { w = t.w; h = t.h; }
    const std::string& id = t.id;
    const bool field = id == "aker" || id == "slatteng" || id == "potetaker", camp = id == "tommerhogst";
    const bool safe = id == "tommerhus" || id == "fjos" || id == "sauefjos" || id == "geitefjos" || id == "stall" || id == "kornlave" ||
                      id == "stabbur" || id == "kirke" || id == "lager" || id == "skolestue";
    const bool far = id == "fiskebu" || id == "naust" || id == "handelsbu" || id == "kvernhus" || id == "sagbruk" || id == "steinbrudd" || id == "kai" || camp;
    const Rect* plan = reinterpret_cast<const Rect*>(planned);
    const int W = cost_.w, H = cost_.h, reach = id == "sagbruk" || id == "kvernhus" ? 150 : far ? 110 : 60;   // bekker med fall er sjeldne
    auto clash = [&](const Rect& r) {
        if (touches(r, {ox_ - 4, oy_ - 4, 9, 9})) return true;
        for (int k = 0; k < n_planned; ++k) if (touches(r, plan[k])) return true;
        for (int y = r.y - 1; y <= r.y + r.h; ++y)
            for (int x = r.x - 1; x <= r.x + r.w; ++x)
                if (occupied_.inside(x, y) && (occupied_(x, y) >= 0 || road_plan_.count(y * W + x))) return true;
        return false;
    };
    auto forest = [&](int px, int py) {   // store trær teller fullt, små halvt
        float sum = 0;
        int n = 0;
        for (int dy = -36; dy <= 36; dy += 8)
            for (int dx = -36; dx <= 36; dx += 8) {
                ++n;
                if (!objects_.inside(px + dx, py + dy)) continue;
                bool river = false;   // skog på andre siden av elva teller ikke
                for (int q = 1; q <= 6 && !river; ++q) {
                    const size_t c = static_cast<size_t>(py + dy * q / 6) * W + px + dx * q / 6;
                    river = v_->river[c] || v_->lake[c] || v_->ocean[c];
                }
                if (river) continue;
                const uint8_t o = objects_(px + dx, py + dy);
                if (is_tree(o)) sum += object_size(o) >= p_.fell_min_size ? 1.f : 0.5f;
            }
        return sum / n;
    };
    float best = -1e9f;
    bool found = false;
    auto consider = [&](int qx, int qy, int r) {
        const Rect k{ox_ + qx - w / 2, oy_ + qy - h / 2, w, h};
        if (k.x < 1 || k.y < 1 || k.x + w >= W || k.y + h >= H) return;
        const float base = -r * 0.008f;
        if (found && base + ((field || camp) ? 1.f : 0.f) <= best) return;
        if (clash(k) || !can_place(type, k.x, k.y, w, h) || !steward_reach(k.x, k.y, w, h)) return;
        if (ice_ && !reachable_after_thaw(k.x, k.y, w, h)) return;
        if (safe && max_risk(hazard_at(k.x, k.y, w, h)) > p_.steward_risk) return;
        float score = base;
        if (field) {
            float f = 0;
            for (int y = k.y; y < k.y + h; ++y) for (int x = k.x; x < k.x + w; ++x) f += v_->fertility(x, y);
            score += f / (w * h);
        }
        if (camp) {
            const float f = forest(k.x, k.y);
            if (f < 0.12f) return;
            score += f;
        }
        if (score > best) { best = score; at = {k.x, k.y, w, h}; found = true; }
    };
    for (int r = 5; r < reach; r += 2) {
        if (found && ((!field && !camp) || best > 1.f - (r + 2) * 0.008f)) break;
        for (int i = -r; i < r; i += 2) { consider(i, -r, r); consider(r, i, r); consider(-i, r, r); consider(-r, -i, r); }
    }
    return found;
}

// Arbeidsplassene etter årstid og lager. Hvert bygg får først det det må ha, så fylles det på så langt folk rekker
void Settlement::steward_staff(const Overview& ov, const Goods& stock, int day) {
    const bool season = day >= 10 && day < 210, hay = day >= 50 && day < 200;
    const int timber = stock[gi(Good::Timber)], stone = stock[gi(Good::Stone)], planks = stock[gi(Good::Planks)];
    const bool forestry = steward_profile_ == kProfileForestry;
    // Rikelig med mat: færre dyrker og fisker, så det blir hender til annet
    const float food = ov.food_days;
    const int plenty = food > 1100 ? 2 : food > 600 ? 1 : 0;
    struct Need { const char* type; int least, most; };
    const Need need[] = {
        {"fjos", 1, 1}, {"sauefjos", 1, 1}, {"geitefjos", 1, 1},
        {"aker", season && plenty < 2 ? 2 - plenty : 0, season && plenty < 2 ? 3 - plenty : 0}, {"potetaker", season && plenty < 2 ? 1 : 0, season && plenty < 2 ? 2 - plenty : 0}, {"slatteng", hay ? 2 : 0, hay ? 3 : 0},
        {"vedskjul", ov.firewood_days < 300 ? 1 : 0, ov.firewood_days < 300 ? 2 : 0},
        {"tommerhogst", timber < (forestry ? 250 : 120) ? 2 : 0, timber < (forestry ? 250 : 120) ? 4 : 0},
        {"steinbrudd", stone < 60 ? 2 : 0, stone < 60 ? 3 : 0},
        {"fiskebu", plenty ? 0 : 1, plenty ? 0 : 2}, {"naust", 2, 2}, {"jegerbu", plenty == 2 ? 0 : 1, 2 - plenty}, {"utforskerbu", day < 180 ? 1 : 0, day < 180 ? 2 : 0},
        {"sagbruk", planks < (forestry ? 200 : 80) ? 1 : 0, planks < (forestry ? 200 : 80) ? 2 : 0}, {"vevstue", 1, 2}, {"kvernhus", 1, 1},
        {"smie", stock[gi(Good::Iron)] > 0 ? 1 : 0, stock[gi(Good::Iron)] > 0 ? 1 : 0},   // v1.07
        {"kolmile", stock[gi(Good::Charcoal)] < 12 && timber > 60 ? 1 : 0, stock[gi(Good::Charcoal)] < 12 && timber > 60 ? 1 : 0}};
    int free = static_cast<int>(ov.adults * 0.7f);
    std::map<int, int> give;
    if (alive_count() < p_.steward_small) {   // M73: få hender – én hogger og én i åkeren før resten fordeles,
        // og fra høysommeren én ved hoggestabben når det er stokker å kløyve
        const bool chop = day >= 100 && timber > 0 && (ov.firewood_days < 0 || ov.firewood_days < 250);
        std::vector<const char*> order = {"tommerhogst", "aker", "vedskjul"};
        if (chop) order = {"vedskjul", "tommerhogst", "aker"};
        for (const Building& b : buildings_)   // v1.14.1: modent korn venter ikke, frosten tar det
            if (b.state == BuildingState::Done && !b.merged && types_[b.type].id == "aker" &&
                std::count(b.field.begin(), b.field.end(), FieldTile::Ripe) > 0) {
                order = {"aker", "vedskjul", "tommerhogst"};
                break;
            }
        for (const char* first : order)
            for (const Need& q : need) {
                if (std::string(q.type) != first || q.least <= 0) continue;
                for (const Building& b : buildings_)
                    if (types_[b.type].id == first && b.state == BuildingState::Done && !b.merged && free > 0) {
                        give[b.id] = 1;
                        --free;
                        break;
                    }
            }
    }
    for (int step = 0; step < 2; ++step)
        for (const Need& q : need) {
            const int t = type_index(q.type);
            for (const Building& b : buildings_) {
                if (b.type != t || b.state != BuildingState::Done || b.merged) continue;
                int& g = give[b.id];
                const int more = std::max(0, std::min((step ? q.most : q.least) - g, free));
                g += more;
                free -= more;
            }
        }
    for (const auto& [id, n] : give)
        if (buildings_[id].workers_wanted != n) command_set_workers(id, n);
}

// Vei mot tettstedet: først et stykke i bygda, så handelsbua ved den, så resten av veien til dalkanten bit for bit
void Settlement::steward_road(bool busy) {
    if (calendar().year < 1 || busy || !road_plan_.empty() || day_number() % (p_.steward_every * 5) != 0) return;
    const int day = day_of_year();
    if (day < 20 || day > 200) return;
    // M73: først vei mellom bua eller kaia og lageret, så det som kjøpes kan kjøres hjem
    if (animals_total(Animal::Horse) > 0)
        for (const bool sea : {true, false}) {
            const std::vector<int> place = cargo_place(sea);
            if (place.empty() || (sea && trade_post_of(true) < 0)) continue;
            const Building& a = buildings_[place[0]];
            const int to = road_break(sea, kMissStoreRoad), tx = to % cost_.w, ty = to / cost_.w;
            bool linked = false;
            for (const Building& b : buildings_)
                if (b.state == BuildingState::Done && !b.merged && is_store(b) && !linked) linked = share_road(lot_of(a), lot_of(b));
            if (linked || to < 0) continue;
            std::vector<int> part;
            for (int i : road_route(a.x + a.w / 2, a.y + a.h / 2, tx, ty))
                if (track_[i] != kTrackRoad && static_cast<int>(part.size()) < p_.steward_road_step) part.push_back(i);
            if (part.empty()) continue;
            command_build_road(part);
            return;
        }
    if (trade_post_of(true) >= 0 || trade_partner(false, true) < 0) return;
    const int exit = market_exit_tile(true), post = trade_post_of(false);
    if (exit < 0 || (post >= 0 && market_road(true))) return;
    if (post < 0) {
        // Veien ligger der: bua kommer – men er det ikke plass til den langs veien, bygges veien videre ut av bygda
        const int t = type_index("handelsbu");
        const bool no_room = t >= 0 && t < static_cast<int>(steward_failed_.size()) && steward_failed_[t] >= 0 &&
                             day_number() - steward_failed_[t] < 120;
        if (!no_room && road_component(static_cast<float>(ox_), static_cast<float>(oy_), 40) >= 0) return;
    }
    std::vector<int> route, part;
    for (int side = 0; side < 4 && route.empty(); ++side) {   // v1.07: sentrum kan ligge ved ei elv – prøv alle sidene
        int x = ox_ + (side % 2 ? -6 : 6), y = oy_ + (side / 2 ? -6 : 6);
        if (post >= 0) {
            if (side > 0) break;
            x = buildings_[post].x;
            y = buildings_[post].y;
        }
        route = road_route(x, y, exit % cost_.w, exit / cost_.w);
        for (int q = 3; q >= 1 && route.empty(); --q)   // for langt for én trasé: et stykke på vei
            route = road_route(x, y, x + (exit % cost_.w - x) * q / 4, y + (exit / cost_.w - y) * q / 4);
        if (!route.empty() && regions_[route.front()] != home_region_) route.clear();   // startet på feil side av elva
    }
    for (int i : route) {
        if (static_cast<int>(part.size()) >= p_.steward_road_step) break;
        if (track_[i] != kTrackRoad) part.push_back(i);
    }
    if (!part.empty()) command_build_road(part);
}

// v1.05: en annen bygd når den har eller trenger noe som passer (men ikke to ganger på rad), ellers tettstedet.
// Byttes ikke mens noen er på handelsreise
void Settlement::steward_partner(const VillageMarket& m) {
    if (market_traveller() >= 0) return;
    for (const bool sea : {false, true}) {
        int best = -1, best_n = p_.market_min_goods - 1;
        for (size_t i = 0; i < links_.size(); ++i) {
            const TownLink& l = links_[i];
            const VillageMarket* o = l.sea == sea ? village_market(l) : nullptr;
            if (!o || !o->alive) continue;
            const auto last = town_visits_.find(l.town);
            if (last != town_visits_.end() && day_number() - last->second < p_.steward_village_days) continue;
            int n = 0;   // varer som kan skifte eier: det de vil ha, og det bygda har råd til å kjøpe for pengene
            float money = trade_credit_;
            for (int k = 0; k < kGoodCount; ++k) {
                const int sell = std::min(m.stock[k], o->demand[k]);
                n += sell * load_of(static_cast<Good>(k));
                money += sell * trade_sell_price(static_cast<Good>(k), &l);
            }
            for (int k = 0; k < kGoodCount; ++k) {
                const float price = trade_buy_price(static_cast<Good>(k), &l);
                const int buy = std::min({m.demand[k], o->stock[k], price > 0 ? static_cast<int>(money / price) : 0});
                if (buy <= 0) continue;
                n += buy * load_of(static_cast<Good>(k));
                money -= buy * price;
            }
            if (n > best_n) { best_n = n; best = static_cast<int>(i); }
        }
        if (best < 0) best = trade_partner(sea, true);
        const int town = best >= 0 ? links_[best].town : -1;
        if (town >= 0 && town != (sea ? partner_sea_ : partner_land_)) command_set_partner(best);
    }
}

// Selger det bygda har til overs, og kjøper litt av det den ikke lager
void Settlement::steward_trade() {
    if (trade_post() < 0) return;
    const auto can_fetch = [&](Good g) {
        for (const bool sea : {true, false}) {
            const int k = trade_partner(sea);
            if (trade_post_of(sea) >= 0 && heavy_missing(g, k < 0 ? nullptr : &links_[k], sea) == 0) return true;
        }
        return false;
    };
    const VillageMarket m = market_state();
    steward_partner(m);
    for (int k = 0; k < kGoodCount; ++k) {
        const Good g = static_cast<Good>(k);
        int mode = kTradeOff, level = trade_level_[k];
        if (m.stock[k] >= 10) {
            mode = kTradeSell;
            // M73: det som alt er båret til bua, er en del av overskuddet
            level = static_cast<int>(std::max<int64_t>(0, stock_in_stores(g) - std::max<int64_t>(0, m.stock[k] - cargo_out_total(g))));
        } else if (g == Good::Stove || g == Good::Glass) {
            mode = kTradeBuy;
            level = g == Good::Stove ? 1 : 6;
        } else if (g == Good::PackSaddle && animals_total(Animal::Horse) > 0) {
            mode = kTradeBuy;
            level = 1;
        } else if (g == Good::Iron && has_done(&BuildingType::smithy)) {   // v1.07: til smia
            mode = kTradeBuy;
            level = 6;
        } else if ((g == Good::HandTools && !has_done(&BuildingType::smithy)) || ((g == Good::Plough || g == Good::HorseRake) && animals_total(Animal::Horse) > 0)) {   // M65
            mode = kTradeBuy;
            level = g == Good::HandTools ? 4 : 1;
        } else if (m.demand[k] >= 4) {   // v1.05: det bygda mangler, fra dem som har det
            mode = kTradeBuy;
            level = static_cast<int>(stock_in_stores(g)) + m.demand[k];
        }
        if (mode == kTradeBuy && is_heavy(g) && !can_fetch(g)) mode = kTradeOff;   // M73: store ting først når de kan hentes hjem
        if (mode != trade_mode_[k] || (mode != kTradeOff && level != trade_level_[k])) command_set_trade(k, mode, level);
    }
}

// Det bygda kan selge til andre bygder (stock), og det den vil ha (demand)
VillageMarket Settlement::market_state() const {
    VillageMarket m;
    const int pop = alive_count();
    m.alive = pop > 0;
    if (!m.alive) return m;
    static const std::pair<Good, float> kKeep[] = {   // per innbygger
        {Good::Timber, 1.5f}, {Good::Stone, 1.f}, {Good::Planks, 1.f}, {Good::Iron, 0.1f}, {Good::Clothes, 0.4f}, {Good::Wool, 0.2f},
        {Good::Hide, 0.2f}, {Good::Flax, 0.2f}, {Good::Tar, 0.1f}, {Good::Charcoal, 0.2f}};
    int space = 0;
    for (const Building& b : buildings_)
        if (b.state == BuildingState::Done && !b.merged && is_store(b)) space += std::max(0, store_free(b));
    auto room = [&](Good g) { return static_cast<int64_t>(space / 4 / std::max(1, goods_[gi(g)].weight)); };
    auto put = [&](Good g, int64_t surplus, int64_t lack) {
        const int k = gi(g);
        m.stock[k] = static_cast<int32_t>(std::max<int64_t>(0, surplus));
        m.demand[k] = static_cast<int32_t>(std::max<int64_t>(0, std::min(lack, room(g))));
        if (m.stock[k] >= 20) m.makes |= 1u << k;
        if (m.demand[k] >= 8) m.wants |= 1u << k;
    };
    for (const auto& [g, per] : kKeep) {
        const int64_t have = stock_in_stores(g) + cargo_out_total(g), keep = static_cast<int64_t>(std::ceil(per * pop));
        put(g, have - keep * 3 / 2, keep - have);
    }
    const double days = food_days_now(), per_day = grain_per_day();
    for (Good g : kFoodGoods) {
        const int64_t have = stock_in_stores(g) + cargo_out_total(g);
        const int64_t extra = days > 250 ? static_cast<int64_t>(have * (1.0 - 250.0 / days)) : 0;
        put(g, extra, days < 200 ? static_cast<int64_t>((200 - days) * per_day / 4) : 0);
    }
    return m;
}

const VillageMarket* Settlement::village_market(const TownLink& l) const {
    if (l.info.kind != kTownSettlement) return nullptr;
    auto it = village_markets_.find(l.town);
    return it == village_markets_.end() ? nullptr : &it->second;
}

bool Settlement::link_open(const TownLink& l) const {
    if (l.info.kind != kTownSettlement) return true;
    const VillageMarket* m = village_market(l);
    return m && m->alive;
}

uint32_t Settlement::link_wants(const TownLink& l) const {
    const VillageMarket* m = village_market(l);
    return m ? m->wants : l.info.wants;
}

uint32_t Settlement::link_makes(const TownLink& l) const {
    const VillageMarket* m = village_market(l);
    return m ? m->makes : l.info.makes;
}

// Handelen med en annen bygd (n > 0: solgt dit, < 0: kjøpt der); visningen fører den over i den andre bygda
void Settlement::note_deal(const TownLink* l, Good g, int n) {
    if (!l || n == 0 || l->info.kind != kTownSettlement) return;
    VillageMarket& m = village_markets_[l->town];
    (n > 0 ? m.demand : m.stock)[gi(g)] -= std::abs(n);
    village_deals_.push_back({l->town, g, n});
}

std::vector<VillageDeal> Settlement::take_village_deals() {
    std::vector<VillageDeal> out;
    out.swap(village_deals_);
    return out;
}

// Den andre siden av handelen: varer inn (n > 0) eller ut
void Settlement::village_trade(Good g, int n) {
    const float value = goods_[gi(g)].value;
    if (n > 0) {
        store_direct(g, n, ox_ + 0.5f, oy_ + 0.5f);
        bought_[gi(g)] += n;
        trade_credit_ = std::max(0.f, trade_credit_ - n * value);
    } else if (n < 0) {
        const int got = take_from_stores(g, -n);
        sold_[gi(g)] += got;
        trade_credit_ += got * value;
    }
}

}  // namespace sots
