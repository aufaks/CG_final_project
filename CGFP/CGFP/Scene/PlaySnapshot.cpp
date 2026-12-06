#include <Windows.h> // PlayScene.h가 끌어오는 GL 헤더보다 먼저
#include "Scene/PlaySnapshot.h"

#include "Scene/PlayScene.h"
#include "Scene/PlayAssets.h"
#include "Cooking/CoralFryer.h"
#include "Cooking/CupStack.h"
#include "Cooking/Grill.h"
#include "Cooking/IngredientBox.h"
#include "Cooking/IngredientBundle.h"
#include "Cooking/PattyLook.h"
#include "Cooking/Plate.h"
#include "Cooking/TrayStack.h"
#include "Object/Door.h"
#include "Render/TextTexture.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <vector>

using namespace PlayAssets;

namespace {
constexpr const char* kHeader = "cgfp-state";
constexpr int kVersion = 1;

// ---------------------------------------------------------------- 쓰기

class Out {
public:
    Out& operator<<(float v) { line << ' ' << std::setprecision(9) << v; return *this; }
    Out& operator<<(double v) { line << ' ' << std::setprecision(17) << v; return *this; }
    Out& operator<<(int v) { line << ' ' << v; return *this; }
    Out& operator<<(std::int64_t v) { line << ' ' << v; return *this; }
    Out& operator<<(bool v) { line << ' ' << (v ? 1 : 0); return *this; }
    Out& operator<<(const glm::vec3& v) { return *this << v.x << v.y << v.z; }
    Out& operator<<(const glm::quat& q) { return *this << q.w << q.x << q.y << q.z; }
    Out& operator<<(const glm::mat4& m) {
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) *this << m[c][r];
        return *this;
    }
    // 빈칸 없는 낱말 (애니메이션 클립 이름). 비었으면 "-"
    void Word(const std::string& word) { line << ' ' << (word.empty() ? "-" : word); }
    void Begin(const char* tag) { line.str({}); line.clear(); line << tag; }
    void End(std::ostream& file) { file << line.str() << '\n'; }

private:
    std::ostringstream line;
};

// ---------------------------------------------------------------- 읽기

class In {
public:
    explicit In(const std::string& text, const char* expected) : line(text) {
        std::string tag;
        line >> tag;
        ok = tag == expected;
    }
    bool ok = true;

    float F() { float v = 0.0f; if (!(line >> v)) ok = false; return v; }
    double D() { double v = 0.0; if (!(line >> v)) ok = false; return v; }
    int I() { int v = 0; if (!(line >> v)) ok = false; return v; }
    std::int64_t L() { long long v = 0; if (!(line >> v)) ok = false; return v; }
    bool B() { return I() != 0; }
    glm::vec3 V3() { const float x = F(), y = F(), z = F(); return { x, y, z }; }
    glm::quat Q() { const float w = F(), x = F(), y = F(), z = F(); return { w, x, y, z }; }
    glm::mat4 M() {
        glm::mat4 m(1.0f);
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) m[c][r] = F();
        return m;
    }
    std::string Word() {
        std::string w;
        if (!(line >> w)) ok = false;
        return w == "-" ? std::string() : w;
    }

private:
    std::istringstream line;
};

// 저장한 물건의 종류. 맵에 고정된 물건(Fixture)은 saveKey로 찾고, 나머지는 새로 만든다
enum class Kind { Fixture, Ingredient, BunPlate, Plate, Fry, Bundle, Tray, Cup, Accessory, FryBag };

bool KindOf(const InteractableObject& object, Kind& kind, int& param) {
    param = 0;
    if (object.saveKey >= 0) { kind = Kind::Fixture; param = object.saveKey; return true; }
    if (const auto* ingredient = dynamic_cast<const IngredientPickup*>(&object)) {
        kind = Kind::Ingredient;
        param = static_cast<int>(ingredient->GetType());
        return true;
    }
    if (const auto* plate = dynamic_cast<const PlatePickup*>(&object)) {
        kind = plate->IsBunBase() ? Kind::BunPlate : Kind::Plate;
        return true;
    }
    if (const auto* fry = dynamic_cast<const CoralPickup*>(&object)) {
        kind = Kind::Fry;
        param = static_cast<int>(fry->GetType());
        return true;
    }
    if (const auto* bundle = dynamic_cast<const IngredientBundle*>(&object)) {
        kind = Kind::Bundle;
        param = static_cast<int>(bundle->GetType());
        return true;
    }
    if (dynamic_cast<const TrayPickup*>(&object)) { kind = Kind::Tray; return true; }
    if (dynamic_cast<const CupPickup*>(&object)) { kind = Kind::Cup; return true; }
    if (const auto* accessory = dynamic_cast<const CupAccessoryPickup*>(&object)) {
        kind = Kind::Accessory;
        param = static_cast<int>(accessory->GetType());
        return true;
    }
    if (const auto* bag = dynamic_cast<const FryBag*>(&object)) {
        kind = Kind::FryBag;
        param = bag->IsCoralBox() ? 1 : 0;
        return true;
    }
    return false; // 재료 상자·더미·쓰레기통처럼 바뀌는 상태가 없는 물건
}

std::unique_ptr<Model> LoadModel(const std::string& path) {
    auto model = std::make_unique<Model>();
    if (!model->LoadObj(path)) {
        std::cerr << "[PlaySnapshot] 모델을 불러오지 못했습니다: " << path << "\n";
        return nullptr;
    }
    return model;
}

int CookCode(const std::optional<CookState>& state) { return state ? static_cast<int>(*state) : -1; }
std::optional<CookState> CookFromCode(int code) {
    if (code < 0 || code > static_cast<int>(CookState::Burnt)) return std::nullopt;
    return static_cast<CookState>(code);
}

bool ValidIngredientType(int type) { return type >= 0 && type <= static_cast<int>(IngredientType::Potato); }
} // namespace

// PlayScene과 물건 클래스들의 private 상태를 읽고 쓰는 일은 모두 여기서 한다 (각 클래스가 friend로 연다)
class PlaySnapshot::Impl {
public:
    // ---------- 공통 조각

    static void WriteCooking(Out& out, const Ingredient& ingredient) {
        out << ingredient.cookTime << static_cast<int>(ingredient.cookState);
    }
    static void ReadCooking(In& in, Ingredient& ingredient) {
        ingredient.cookTime = in.F();
        const int state = in.I();
        if (state >= 0 && state <= static_cast<int>(CookState::Burnt)) ingredient.cookState = static_cast<CookState>(state);
    }

    static void WriteAnimator(Out& out, const Animator& animator) {
        const auto layer = [&](const Animator::Layer& l) {
            out.Word(l.clip ? l.clip->name : std::string());
            out << l.time << l.loop << l.reverse;
        };
        layer(animator.current);
        layer(animator.previous);
        out << animator.fade << animator.fadeDuration << animator.speed;
    }
    static void ReadAnimator(In& in, Animator& animator) {
        const auto layer = [&](Animator::Layer& l) {
            const std::string name = in.Word();
            l.clip = animator.model && !name.empty() ? animator.model->FindClip(name) : nullptr;
            l.time = in.F();
            l.loop = in.B();
            l.reverse = in.B();
        };
        layer(animator.current);
        layer(animator.previous);
        animator.fade = in.F();
        animator.fadeDuration = in.F();
        animator.speed = in.F();
        if (in.ok) animator.Update(0.0f); // 뼈 행렬을 지금 시각의 자세로 다시 계산한다 (시간은 흐르지 않는다)
    }

    static void WritePickup(Out& out, const PickupObject& p) {
        out << p.matrix << p.falling << p.toppling << p.fallStart << p.fallRotation << p.fallAnchor << p.fallFloor
            << p.fallVelocity << p.fallDistance << p.fallTime << (p.fallWorld != nullptr) << p.toppleSurface
            << p.toppleTime << p.toppleOmega << p.visible;
    }
    static void ReadPickup(In& in, PickupObject& p, const CollisionWorld* world) {
        p.matrix = in.M();
        p.falling = in.B();
        p.toppling = in.B();
        p.fallStart = in.M();
        p.fallRotation = in.Q();
        p.fallAnchor = in.V3();
        p.fallFloor = in.F();
        p.fallVelocity = in.F();
        p.fallDistance = in.F();
        p.fallTime = in.F();
        p.fallWorld = in.B() ? world : nullptr;
        p.toppleSurface = in.F();
        p.toppleTime = in.F();
        p.toppleOmega = in.V3();
        p.visible = in.B();
        p.UpdateBounds();
    }

    // ---------- 물건 하나의 상태 (종류마다 필요한 것만 이어 쓴다)

    using IndexOf = std::unordered_map<const InteractableObject*, int>;
    static int Ref(const IndexOf& index, const InteractableObject* object) {
        if (!object) return -1;
        const auto it = index.find(object);
        return it == index.end() ? -1 : it->second;
    }

    static void WriteState(Out& out, const InteractableObject& object, const IndexOf& index) {
        if (const auto* p = dynamic_cast<const PickupObject*>(&object)) WritePickup(out, *p);
        if (const auto* ingredient = dynamic_cast<const IngredientPickup*>(&object)) {
            WriteCooking(out, ingredient->ingredient);
            out << ingredient->attached << ingredient->onGrill << ingredient->onSpatula
                << Ref(index, ingredient->plate);
        }
        if (const auto* spatula = dynamic_cast<const SpatulaPickup*>(&object)) out << Ref(index, spatula->patty);
        if (const auto* plate = dynamic_cast<const PlatePickup*>(&object)) {
            out << (plate->prettyColor ? static_cast<int>(*plate->prettyColor) : -1) << Ref(index, plate->tray);
            // 쌓은 층: 재료 종류·익은 정도는 BurgerData에 있다 (아랫번 받침이면 [0]이 받침 자신)
            const auto& ingredients = plate->burger.GetIngredients();
            const size_t offset = plate->bunBase ? 1 : 0;
            out << static_cast<int>(plate->layers.size());
            for (size_t i = 0; i < plate->layers.size(); ++i) {
                const auto& layer = plate->layers[i];
                const BurgerIngredient& burger = ingredients[i + offset];
                out << static_cast<int>(burger.type) << CookCode(burger.cookState) << layer.angle
                    << Ref(index, layer.source) << static_cast<bool>(layer.takeBack);
            }
        }
        if (const auto* bundle = dynamic_cast<const IngredientBundle*>(&object)) out << bundle->count;
        if (const auto* tray = dynamic_cast<const TrayPickup*>(&object))
            out << tray->handedOver << Ref(index, tray->cup) << Ref(index, tray->plate) << Ref(index, tray->fryBag);
        if (const auto* cup = dynamic_cast<const CupPickup*>(&object))
            out << static_cast<bool>(cup->colaSurface) << static_cast<bool>(cup->lid) << static_cast<bool>(cup->straw)
                << Ref(index, cup->tray);
        if (const auto* bag = dynamic_cast<const FryBag*>(&object)) {
            out << bag->coral.has_value();
            if (bag->coral) {
                out << static_cast<int>(bag->coral->ingredient.GetType());
                WriteCooking(out, bag->coral->ingredient);
            }
            out << Ref(index, bag->tray);
        }
        if (const auto* basket = dynamic_cast<const FryerBasket*>(&object)) {
            out << Ref(index, basket->home) << basket->coral.has_value();
            if (basket->coral) {
                out << static_cast<int>(basket->coral->ingredient.GetType());
                WriteCooking(out, basket->coral->ingredient);
            }
        }
        if (const auto* door = dynamic_cast<const Door*>(&object)) out << door->open << door->progress << door->direction;
        if (const auto* grill = dynamic_cast<const Grill*>(&object)) {
            out << static_cast<int>(grill->patties.size());
            for (const IngredientPickup* patty : grill->patties) out << Ref(index, patty);
        }
        if (const auto* surface = dynamic_cast<const TrayPlacementSurface*>(&object)) out << Ref(index, surface->placed);
        if (const auto* fryer = dynamic_cast<const Fryer*>(&object)) out << Ref(index, fryer->basket);
    }

    template <class T>
    static T* Get(const std::vector<InteractableObject*>& objects, int i) {
        return i >= 0 && i < static_cast<int>(objects.size()) ? dynamic_cast<T*>(objects[i]) : nullptr;
    }

    static std::shared_ptr<const Model> LoadShared(const std::string& path) {
        auto model = LoadModel(path);
        return model ? std::shared_ptr<const Model>(std::move(model)) : nullptr;
    }

    static std::optional<CoralBatch> ReadBatch(In& in) {
        const int type = in.I();
        CoralBatch batch;
        batch.ingredient = Ingredient(ValidIngredientType(type) ? static_cast<IngredientType>(type) : IngredientType::Coral);
        ReadCooking(in, batch.ingredient);
        batch.model = Impl::LoadShared(IngredientModelPath(batch.ingredient.GetType()));
        if (!batch.model) return std::nullopt;
        return batch;
    }

    static void ReadState(In& in, InteractableObject& object, const std::vector<InteractableObject*>& objects,
                          const CollisionWorld* world) {
        if (auto* p = dynamic_cast<PickupObject*>(&object)) ReadPickup(in, *p, world);
        if (auto* ingredient = dynamic_cast<IngredientPickup*>(&object)) {
            ReadCooking(in, ingredient->ingredient);
            if (ingredient->GetType() == IngredientType::Patty) ingredient->UpdatePattyColor();
            ingredient->attached = in.B();
            ingredient->onGrill = in.B();
            ingredient->onSpatula = in.B();
            ingredient->plate = Get<PlatePickup>(objects, in.I());
        }
        if (auto* spatula = dynamic_cast<SpatulaPickup*>(&object)) spatula->patty = Get<IngredientPickup>(objects, in.I());
        if (auto* plate = dynamic_cast<PlatePickup*>(&object)) {
            const int pretty = in.I();
            if (pretty >= 0 && pretty < static_cast<int>(PlatePickup::kPrettyColors.size()))
                plate->prettyColor = static_cast<std::size_t>(pretty);
            plate->tray = Get<TrayPickup>(objects, in.I());
            const int layers = in.I();
            for (int i = 0; i < layers && in.ok; ++i) {
                const int typeCode = in.I();
                const auto cookState = CookFromCode(in.I());
                const float angle = in.F();
                auto* source = Get<IngredientPickup>(objects, in.I());
                const bool takeBack = in.B();
                if (!ValidIngredientType(typeCode)) continue;
                const auto type = static_cast<IngredientType>(typeCode);
                // 접시에 올린 재료는 그 재료 물건의 모델을 같이 쓴다 (숨겨 둔 채 우클릭으로 다시 꺼낼 수 있게)
                std::shared_ptr<const Model> model;
                if (source) model = source->GetSharedModel();
                else if (type == IngredientType::Ketchup || type == IngredientType::Mustard) model = Impl::LoadShared(SaucePouredPath(type));
                else {
                    auto loaded = LoadModel(IngredientModelPath(type));
                    if (loaded && type == IngredientType::Patty) ApplyPattyLook(*loaded, cookState.value_or(CookState::Raw));
                    if (loaded) model = std::shared_ptr<const Model>(std::move(loaded));
                }
                if (!model) continue;
                plate->AddLayer(std::move(model), type, cookState, angle);
                plate->layers.back().source = source;
                if (source && takeBack)
                    plate->layers.back().takeBack = [source](Player& player) { source->DetachFromPlate(player); };
            }
        }
        if (auto* bundle = dynamic_cast<IngredientBundle*>(&object)) {
            bundle->count = std::clamp(in.I(), 1, IngredientBundle::kCapacity);
            static_cast<PickupObject*>(bundle)->UpdateBounds();
        }
        if (auto* tray = dynamic_cast<TrayPickup*>(&object)) {
            tray->handedOver = in.B();
            tray->cup = Get<PickupObject>(objects, in.I());
            tray->plate = Get<PickupObject>(objects, in.I());
            tray->fryBag = Get<PickupObject>(objects, in.I());
        }
        if (auto* cup = dynamic_cast<CupPickup*>(&object)) {
            const bool cola = in.B(), lid = in.B(), straw = in.B();
            if (cola) cup->colaSurface = Impl::LoadShared(kColaSurfacePath);
            if (lid) cup->lid = Impl::LoadShared(CupAccessoryPath(CupAccessory::Lid));
            if (straw) cup->straw = CupPickup::BentStrawModel(Impl::LoadShared(CupAccessoryPath(CupAccessory::Straw)));
            cup->tray = Get<TrayPickup>(objects, in.I());
        }
        if (auto* bag = dynamic_cast<FryBag*>(&object)) {
            bag->coral.reset();
            if (in.B()) bag->coral = ReadBatch(in);
            bag->tray = Get<TrayPickup>(objects, in.I());
        }
        if (auto* basket = dynamic_cast<FryerBasket*>(&object)) {
            basket->home = Get<Fryer>(objects, in.I());
            basket->coral.reset();
            if (in.B()) basket->coral = ReadBatch(in);
        }
        if (auto* door = dynamic_cast<Door*>(&object)) {
            door->open = in.B();
            door->progress = in.F();
            door->direction = in.F();
            if (in.ok) door->UpdateGate();
        }
        if (auto* grill = dynamic_cast<Grill*>(&object)) {
            const int count = in.I();
            for (int i = 0; i < count && in.ok; ++i) {
                auto* patty = Get<IngredientPickup>(objects, in.I());
                if (i < static_cast<int>(grill->patties.size())) grill->patties[i] = patty;
            }
        }
        if (auto* surface = dynamic_cast<TrayPlacementSurface*>(&object)) surface->placed = Get<TrayPickup>(objects, in.I());
        if (auto* fryer = dynamic_cast<Fryer*>(&object)) fryer->basket = Get<FryerBasket>(objects, in.I());
    }

    // 저장한 종류대로 물건을 새로 만든다 (모델·생성자 인자만. 나머지 상태는 ReadState가 입힌다)
    static std::unique_ptr<InteractableObject> Create(PlayScene& scene, Kind kind, int param) {
        const auto type = static_cast<IngredientType>(ValidIngredientType(param) ? param : 0);
        switch (kind) {
        case Kind::Ingredient: {
            auto model = LoadModel(IngredientModelPath(type));
            return model ? std::make_unique<IngredientPickup>(type, std::move(model)) : nullptr;
        }
        case Kind::BunPlate: {
            auto model = LoadModel(IngredientModelPath(IngredientType::Bottom_Bun));
            return model ? PlatePickup::MakeBottomBun(std::move(model)) : nullptr;
        }
        case Kind::Plate: {
            auto model = LoadModel(kPlatePath);
            return model ? std::make_unique<PlatePickup>(std::move(model)) : nullptr;
        }
        case Kind::Fry: {
            auto model = LoadModel(IngredientModelPath(type));
            return model ? std::make_unique<CoralPickup>(std::move(model), type) : nullptr;
        }
        case Kind::Bundle: {
            auto model = LoadModel(IngredientModelPath(type));
            if (!model) return nullptr;
            PlayScene* owner = &scene;
            return std::make_unique<IngredientBundle>(type, std::move(model),
                [owner](IngredientType selected) { owner->pendingIngredient = selected; });
        }
        case Kind::Tray: {
            auto model = LoadModel(kTrayPath);
            return model ? std::make_unique<TrayPickup>(std::move(model)) : nullptr;
        }
        case Kind::Cup: {
            auto model = LoadModel(kCupPath);
            return model ? std::make_unique<CupPickup>(std::move(model)) : nullptr;
        }
        case Kind::Accessory: {
            const auto accessory = param == static_cast<int>(CupAccessory::Straw) ? CupAccessory::Straw : CupAccessory::Lid;
            auto model = LoadModel(CupAccessoryPath(accessory));
            return model ? std::make_unique<CupAccessoryPickup>(accessory, std::move(model)) : nullptr;
        }
        case Kind::FryBag: {
            auto model = LoadModel(param ? kCoralBagPath : kFryBagPath);
            return model ? std::make_unique<FryBag>(std::move(model), param != 0) : nullptr;
        }
        case Kind::Fixture: break;
        }
        return nullptr;
    }

    // ---------- 전체

    static bool Save(const PlayScene& scene, std::ostream& file) {
        Out out;
        out.Begin(kHeader); out << kVersion; out.End(file);

        // 하루·돈
        const DayManager& day = scene.dayManager;
        out.Begin("day"); out << day.day << day.elapsedSeconds << day.open << day.closedEarly << scene.shiftOver; out.End(file);
        out.Begin("money"); out << scene.wallet.GetBalance() << scene.openingBalance << scene.spentToday << scene.bonusToday;
        out.End(file);

        // 물건: 먼저 번호를 매긴 뒤(서로 가리키는 것을 번호로 적는다) 종류, 그다음 상태
        std::vector<const InteractableObject*> saved;
        std::vector<std::pair<Kind, int>> kinds;
        IndexOf index;
        for (const auto& object : scene.interactions.Objects()) {
            Kind kind;
            int param = 0;
            if (object->IsDestroyed() || !KindOf(*object, kind, param)) continue;
            index[object.get()] = static_cast<int>(saved.size());
            saved.push_back(object.get());
            kinds.emplace_back(kind, param);
        }
        out.Begin("objects"); out << static_cast<int>(saved.size()); out.End(file);
        for (const auto& [kind, param] : kinds) {
            out.Begin("o"); out << static_cast<int>(kind) << param; out.End(file);
        }
        for (const InteractableObject* object : saved) {
            out.Begin("s");
            WriteState(out, *object, index);
            out.End(file);
        }

        // 플레이어
        const Player& player = scene.player;
        out.Begin("player");
        out << player.transform.position << player.camera.yaw << player.camera.pitch << static_cast<int>(player.GetView())
            << Ref(index, player.heldObject);
        out.End(file);
        // 테이블에 놓인(손님에게 건넨) 트레이
        out.Begin("served"); out << static_cast<int>(scene.servedTrays.size());
        for (const TrayPickup* tray : scene.servedTrays) out << Ref(index, tray);
        out.End(file);

        // 주문
        const OrderManager& orders = scene.orderManager;
        const CustomerManager& customers = scene.customerManager;
        const auto customerIndex = [&](const Customer* customer) {
            for (size_t i = 0; i < customers.customers.size(); ++i)
                if (customers.customers[i].get() == customer) return static_cast<int>(i);
            return -1;
        };
        out.Begin("orders"); out << orders.time << orders.nextId << static_cast<int>(orders.orders.size()); out.End(file);
        for (const auto& order : orders.orders) {
            const Recipe& recipe = order->recipe;
            out.Begin("order");
            out << order->id << static_cast<int>(order->state) << customerIndex(order->customer) << order->seatNumber
                << order->submittedTime << order->served << order->waitTime << order->timeLimit << recipe.ketchup
                << recipe.mustard << recipe.pretty << recipe.cola << static_cast<int>(recipe.side)
                << static_cast<int>(recipe.ingredients.size());
            for (IngredientType type : recipe.ingredients) out << static_cast<int>(type);
            out.End(file);
        }

        // 손님
        const auto modelIndex = [&](const CustomerModel* model) {
            for (size_t i = 0; i < customers.models.size(); ++i)
                if (customers.models[i].get() == model) return static_cast<int>(i);
            return -1;
        };
        out.Begin("customers"); out << customers.spawnTimer << static_cast<int>(customers.customers.size()); out.End(file);
        for (const auto& c : customers.customers) {
            out.Begin("customer");
            out << modelIndex(&c->model) << c->transform.position << c->transform.rotation << c->visible
                << static_cast<int>(c->state) << c->stateTime << c->orderDelay << c->eatDuration
                << (c->order ? c->order->id : -1) << c->seatIndex << c->moveSpeed << c->turnSpeed << c->destination
                << c->targetYaw << static_cast<int>(c->anim) << c->seatHeight << c->sitBlend << c->standingUp
                << static_cast<int>(c->path.size());
            for (const glm::vec3& point : c->path) out << point;
            WriteAnimator(out, c->animator);
            out.End(file);
        }
        out.Begin("queue"); out << static_cast<int>(customers.queue.size());
        for (const Customer* c : customers.queue) out << customerIndex(c);
        out.End(file);
        out.Begin("seats"); out << static_cast<int>(customers.seats.size());
        for (const Seat& seat : customers.seats) out << customerIndex(seat.customer);
        out.End(file);

        // 징징이 (주문 받는 동작·영수증)
        const Squidward& squidward = scene.squidward;
        out.Begin("squidward");
        out << static_cast<int>(squidward.state) << squidward.stateTime << squidward.idleDuration << squidward.receiptInHand
            << (squidward.handlingOrder ? squidward.handlingOrder->id : -1);
        WriteAnimator(out, squidward.animator);
        out.End(file);

        out.Begin("end"); out.End(file);
        return static_cast<bool>(file);
    }

    static bool Load(PlayScene& scene, const std::vector<std::string>& lines) {
        size_t next = 0;
        const auto line = [&]() -> const std::string& {
            static const std::string empty;
            return next < lines.size() ? lines[next++] : empty;
        };

        In header(line(), kHeader);
        if (!header.ok || header.I() != kVersion) return false;

        In day(line(), "day");
        const int savedDay = day.I();
        const double elapsed = day.D();
        const bool open = day.B(), closedEarly = day.B(), shiftOver = day.B();
        if (!day.ok || savedDay != scene.dayManager.day) return false; // 다른 날의 상태는 쓰지 않는다
        In money(line(), "money");
        const std::int64_t balance = money.L(), opening = money.L(), spent = money.L(), bonus = money.L();
        if (!money.ok) return false;

        // ---- 여기부터 장면을 바꾼다
        scene.dayManager.elapsedSeconds = elapsed;
        scene.dayManager.open = open;
        scene.dayManager.closedEarly = closedEarly;
        scene.wallet = Wallet(balance);
        scene.openingBalance = opening;
        scene.spentToday = spent;
        scene.bonusToday = bonus;
        scene.shiftOver = shiftOver;
        if (shiftOver) TextTexture::Create(scene.paydayHintText, "영업 끝! 사장실의 집게사장님께 보고를 하자", 32, true);

        // 물건 만들기 / 맵 물건 찾기
        In count(line(), "objects");
        const int objectCount = count.I();
        if (!count.ok || objectCount < 0) return false;
        std::map<int, InteractableObject*> fixtures;
        for (const auto& object : scene.interactions.Objects())
            if (object->saveKey >= 0 && !object->IsDestroyed()) fixtures[object->saveKey] = object.get();
        std::vector<InteractableObject*> objects(objectCount, nullptr);
        std::vector<bool> keptFixture;
        std::map<int, bool> usedKeys;
        for (int i = 0; i < objectCount; ++i) {
            In o(line(), "o");
            const auto kind = static_cast<Kind>(o.I());
            const int param = o.I();
            if (!o.ok) return false;
            if (kind == Kind::Fixture) {
                const auto it = fixtures.find(param);
                objects[i] = it != fixtures.end() ? it->second : nullptr;
                usedKeys[param] = true;
                continue;
            }
            auto created = Create(scene, kind, param);
            if (!created) continue;
            objects[i] = created.get();
            scene.interactions.Add(std::move(created));
        }
        // 저장할 때 없던 맵 물건(버려서 사라진 뜰채 등)은 지운다
        for (const auto& [key, object] : fixtures)
            if (!usedKeys.count(key)) object->Destroy();
        for (int i = 0; i < objectCount; ++i) {
            In s(line(), "s");
            if (objects[i]) ReadState(s, *objects[i], objects, &scene.collisions);
            if (!s.ok) std::cerr << "[PlaySnapshot] 물건 " << i << "의 상태를 다 읽지 못했습니다.\n";
        }
        if (scene.spatulaPickup && scene.spatulaPickup->IsDestroyed()) scene.spatulaPickup = nullptr;

        // 플레이어
        In p(line(), "player");
        const glm::vec3 feet = p.V3();
        const float yaw = p.F(), pitch = p.F();
        const int view = p.I();
        auto* held = Get<InteractableObject>(objects, p.I());
        if (p.ok) {
            Player& player = scene.player;
            player.Spawn(feet, yaw);
            player.camera.pitch = pitch;
            player.SetView(view == static_cast<int>(Player::View::ThirdBack)    ? Player::View::ThirdBack
                           : view == static_cast<int>(Player::View::ThirdFront) ? Player::View::ThirdFront
                                                                                 : Player::View::FirstPerson);
            player.heldObject = held; // 손에 든 자세(행렬)는 저장한 값 그대로. 다음 프레임부터 시점을 따라간다
        }
        In served(line(), "served");
        const int servedCount = served.I();
        for (int i = 0; i < servedCount && served.ok; ++i) {
            auto* tray = Get<TrayPickup>(objects, served.I());
            if (i < static_cast<int>(scene.servedTrays.size())) scene.servedTrays[i] = tray;
        }

        // 주문 (손님은 아래에서 만든 뒤 잇는다)
        OrderManager& orders = scene.orderManager;
        In orderHead(line(), "orders");
        orders.time = orderHead.F();
        orders.nextId = orderHead.I();
        const int orderCount = orderHead.I();
        orders.orders.clear();
        std::vector<int> orderCustomer;
        for (int i = 0; i < orderCount && orderHead.ok; ++i) {
            In o(line(), "order");
            auto order = std::make_unique<Order>();
            order->id = o.I();
            order->state = static_cast<OrderState>(std::clamp(o.I(), 0, static_cast<int>(OrderState::Submitted)));
            orderCustomer.push_back(o.I());
            order->seatNumber = o.I();
            order->submittedTime = o.F();
            order->served = o.B();
            order->waitTime = o.F();
            order->timeLimit = o.F();
            Recipe& recipe = order->recipe;
            recipe.name = "Order";
            recipe.unlocked = true;
            recipe.ketchup = o.I();
            recipe.mustard = o.I();
            recipe.pretty = o.B();
            recipe.cola = o.B();
            recipe.side = static_cast<SideOrder>(std::clamp(o.I(), 0, static_cast<int>(SideOrder::CoralFries)));
            const int ingredients = o.I();
            for (int k = 0; k < ingredients && o.ok; ++k) {
                const int type = o.I();
                if (ValidIngredientType(type)) recipe.ingredients.push_back(static_cast<IngredientType>(type));
            }
            orders.orders.push_back(std::move(order));
        }
        const auto findOrder = [&](int id) -> Order* {
            if (id < 0) return nullptr;
            for (const auto& order : orders.orders)
                if (order->id == id) return order.get();
            return nullptr;
        };

        // 손님
        CustomerManager& customers = scene.customerManager;
        customers.customers.clear();
        customers.queue.clear();
        for (Seat& seat : customers.seats) seat.customer = nullptr;
        In customerHead(line(), "customers");
        customers.spawnTimer = customerHead.F();
        const int customerCount = customerHead.I();
        for (int i = 0; i < customerCount && customerHead.ok; ++i) {
            In c(line(), "customer");
            const int model = c.I();
            if (model < 0 || model >= static_cast<int>(customers.models.size())) {
                customers.customers.push_back(nullptr); // 번호를 맞춰 둔다 (모델이 없어진 손님은 아래에서 뺀다)
                continue;
            }
            auto customer = std::make_unique<Customer>(*customers.models[model]);
            customer->transform.position = c.V3();
            customer->transform.rotation = c.V3();
            customer->visible = c.B();
            customer->state = static_cast<CustomerState>(c.I());
            customer->stateTime = c.F();
            customer->orderDelay = c.F();
            customer->eatDuration = c.F();
            customer->order = findOrder(c.I());
            customer->seatIndex = c.I();
            customer->moveSpeed = c.F();
            customer->turnSpeed = c.F();
            customer->destination = c.V3();
            customer->targetYaw = c.F();
            customer->anim = static_cast<Customer::Anim>(std::clamp(c.I(), 0, static_cast<int>(Customer::Anim::Sit)));
            customer->seatHeight = c.F();
            customer->sitBlend = c.F();
            customer->standingUp = c.B();
            const int points = c.I();
            for (int k = 0; k < points && c.ok; ++k) customer->path.push_back(c.V3());
            ReadAnimator(c, customer->animator);
            customers.customers.push_back(std::move(customer));
        }
        const auto customerAt = [&](int i) -> Customer* {
            return i >= 0 && i < static_cast<int>(customers.customers.size()) ? customers.customers[i].get() : nullptr;
        };
        for (size_t i = 0; i < orders.orders.size() && i < orderCustomer.size(); ++i)
            orders.orders[i]->customer = customerAt(orderCustomer[i]);
        In queue(line(), "queue");
        const int queueCount = queue.I();
        for (int i = 0; i < queueCount && queue.ok; ++i)
            if (Customer* c = customerAt(queue.I())) customers.queue.push_back(c);
        In seats(line(), "seats");
        const int seatCount = seats.I();
        for (int i = 0; i < seatCount && seats.ok; ++i) {
            Customer* c = customerAt(seats.I());
            if (i < static_cast<int>(customers.seats.size())) customers.seats[i].customer = c;
        }
        // 모델을 못 찾은 손님 자리 (번호 맞추기용 빈칸)를 치운다
        customers.customers.erase(std::remove(customers.customers.begin(), customers.customers.end(), nullptr),
                                  customers.customers.end());

        // 징징이
        In squid(line(), "squidward");
        Squidward& squidward = scene.squidward;
        const int state = squid.I();
        squidward.stateTime = squid.F();
        squidward.idleDuration = squid.F();
        squidward.receiptInHand = squid.B();
        squidward.handlingOrder = findOrder(squid.I());
        if (squid.ok && scene.squidwardLoaded) {
            squidward.state = static_cast<Squidward::State>(std::clamp(state, 0, static_cast<int>(Squidward::State::SubmitOrder)));
            ReadAnimator(squid, squidward.animator);
        }

        std::cout << "[PlaySnapshot] 영업 도중 상태를 되살렸습니다: " << scene.dayManager.GetClockText() << ", 물건 "
                  << objectCount << "개, 손님 " << customers.customers.size() << "명, 주문 " << orders.orders.size() << "개"
                  << std::endl;
        return true;
    }
};

// ---------------------------------------------------------------- 점검용 왕복 시험

namespace {
template <class T>
T* FindObject(const InteractionSystem& interactions) {
    for (const auto& object : interactions.Objects())
        if (auto* found = dynamic_cast<T*>(object.get()); found && !found->IsDestroyed()) return found;
    return nullptr;
}
} // namespace

class PlaySnapshot::Test {
public:
    // 물건 종류마다 하나 이상(그릴 위 패티, 뒤집개에 실은 패티, 재료를 붙여 쌓은 아랫번 버거, 조리대 위 트레이 +
    // 접시·콜라·튀김 상자, 튀기는 중인 뜰채, 열린 문, 바닥의 낱개·묶음)을 만들고, 손님이 여럿 오고 한 명은 먹을 때까지 돌린다.
    // 끝에 재료 묶음을 하나 떨어뜨려 공중에 있는 동안 저장한다. 저장했으면 true
    static bool Update(PlayScene& s, float deltaTime) {
        const float before = s.snapshotTestClock;
        float& t = s.snapshotTestClock;
        t += deltaTime;
        Player& player = s.player;
        InteractionSystem& interactions = s.interactions;
        const auto add = [&](auto object) {
            auto* raw = object.get();
            interactions.Add(std::move(object));
            return raw;
        };
        const glm::vec3 feet = player.transform.position;
        const glm::vec3 forward = player.camera.GetFlatForward();
        const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
        const auto dropAt = [&](PickupObject& item, float side, float ahead, float height) {
            item.StartFalling(glm::translate(glm::mat4(1.0f), feet + forward * ahead + right * side + glm::vec3(0, height, 0)),
                              feet.y, &s.collisions, player.camera.position, forward);
        };

        if (before == 0.0f) {
            s.dayManager.Open();
            s.customerManager.minSpawnSeconds = 3.0f; // 첫 손님 뒤로는 자주 온다
            s.customerManager.maxSpawnSeconds = 5.0f;
        }
        if (before < 1.0f && t >= 1.0f) {
            // 그릴 위에서 굽는 중인 패티
            if (Grill* grill = FindObject<Grill>(interactions))
                grill->PlacePatty(*add(std::make_unique<IngredientPickup>(IngredientType::Patty,
                                                                            LoadModel(IngredientModelPath(IngredientType::Patty)))));
            // 아랫번 받침 버거: 붙인 재료(익은 패티·치즈) + 케첩 + 모델만 올린 양상추 + 윗번, 이쁜이 색. 바닥에 떨어뜨린다
            PlatePickup* bun = add(PlatePickup::MakeBottomBun(LoadModel(IngredientModelPath(IngredientType::Bottom_Bun))));
            auto* patty = add(std::make_unique<IngredientPickup>(IngredientType::Patty, LoadModel(IngredientModelPath(IngredientType::Patty))));
            patty->ingredient.AdvanceCooking(12.0f);
            patty->UpdatePattyColor();
            patty->AttachToPlate(*bun);
            add(std::make_unique<IngredientPickup>(IngredientType::Cheese, LoadModel(IngredientModelPath(IngredientType::Cheese))))
                ->AttachToPlate(*bun);
            bun->AddSauce(IngredientType::Ketchup);
            bun->AddIngredient(Impl::LoadShared(IngredientModelPath(IngredientType::Lettuce)), Ingredient(IngredientType::Lettuce));
            bun->AddIngredient(Impl::LoadShared(IngredientModelPath(IngredientType::Top_Bun)), Ingredient(IngredientType::Top_Bun));
            bun->RecolorBurger();
            dropAt(*bun, -0.3f, 0.8f, 0.6f);
            // 조리대 위 트레이: 머스타드 뿌린 접시 + 뚜껑 덮은 콜라 + 산호 튀김 상자
            if (auto* surface = FindObject<TrayPlacementSurface>(interactions)) {
                TrayPickup* tray = add(std::make_unique<TrayPickup>(LoadModel(kTrayPath)));
                player.heldObject = tray;
                tray->UseOn(player, surface);
                PlatePickup* plate = add(std::make_unique<PlatePickup>(LoadModel(kPlatePath)));
                plate->AddIngredient(Impl::LoadShared(IngredientModelPath(IngredientType::Bottom_Bun)), Ingredient(IngredientType::Bottom_Bun));
                plate->AddSauce(IngredientType::Mustard);
                player.heldObject = plate;
                plate->UseOn(player, tray);
                CupPickup* cup = add(std::make_unique<CupPickup>(LoadModel(kCupPath)));
                cup->FillWithCola(Impl::LoadShared(kColaSurfacePath));
                cup->ReceiveItem(player, *add(std::make_unique<CupAccessoryPickup>(CupAccessory::Lid,
                                                                                     LoadModel(CupAccessoryPath(CupAccessory::Lid)))));
                player.heldObject = cup;
                cup->UseOn(player, tray);
                FryBag* bag = add(std::make_unique<FryBag>(LoadModel(kCoralBagPath), true));
                CoralBatch batch{ Impl::LoadShared(IngredientModelPath(IngredientType::Coral)), Ingredient(IngredientType::Coral) };
                batch.ingredient.AdvanceCooking(11.0f);
                bag->Fill(batch);
                player.heldObject = bag;
                bag->UseOn(player, tray);
                player.heldObject = nullptr;
            }
            // 튀김기: 감자를 튀기는 중
            if (Fryer* fryer = FindObject<Fryer>(interactions); fryer && fryer->basket)
                fryer->basket->LoadCoral(Impl::LoadShared(IngredientModelPath(IngredientType::Potato)), IngredientType::Potato);
            // 창고 문을 연다
            if (s.swingDoors[1]) s.swingDoors[1]->SetOpen(true);
            // 바닥: 산호 낱개, 빨대
            dropAt(*add(std::make_unique<CoralPickup>(LoadModel(IngredientModelPath(IngredientType::Coral)), IngredientType::Coral)),
                   0.3f, 0.7f, 0.4f);
            dropAt(*add(std::make_unique<CupAccessoryPickup>(CupAccessory::Straw, LoadModel(CupAccessoryPath(CupAccessory::Straw)))),
                   0.0f, 1.0f, 0.5f);
            // 생패티를 실은 뒤집개를 든다
            if (auto* spatula = dynamic_cast<SpatulaPickup*>(s.spatulaPickup)) {
                spatula->OnInteract(player);
                if (auto raw = spatula->CreateRawPatty(LoadModel(IngredientModelPath(IngredientType::Patty))))
                    interactions.Add(std::move(raw));
            }
        }

        // 음식을 기다리는 손님이 생기면 한 명에게 트레이를 건넨다 (테이블 위 트레이 + 먹는 중)
        const auto& seats = s.customerManager.GetSeats();
        const bool anyEating = std::any_of(s.customerManager.customers.begin(), s.customerManager.customers.end(),
                                           [](const auto& c) { return c->state == CustomerState::Eating; });
        if (!anyEating && t > 1.0f) {
            for (int i = 0; i < static_cast<int>(seats.size()); ++i) {
                Customer* customer = s.customerManager.GetServableCustomer(i);
                if (!customer) continue;
                TrayPickup* tray = add(std::make_unique<TrayPickup>(LoadModel(kTrayPath)));
                s.customerManager.Serve(*customer);
                s.PutTrayOnTable(i, *tray);
                break;
            }
        }

        // 손님이 셋 넘게 있고 한 명이 먹고 있으면(늦어도 150초) 묶음을 떨어뜨리고 0.1초 뒤 저장한다
        if (s.snapshotTestDropAt < 0.0f && ((anyEating && s.customerManager.customers.size() >= 3 && t > 20.0f) || t > 150.0f)) {
            s.snapshotTestDropAt = t;
            auto* bundle = add(std::make_unique<IngredientBundle>(IngredientType::Tomato,
                LoadModel(IngredientModelPath(IngredientType::Tomato)), [](IngredientType) {}));
            bundle->TakeOne();
            bundle->TakeOne();
            bundle->TakeOne();
            dropAt(*bundle, 0.0f, 0.9f, 1.2f);
        }
        if (s.snapshotTestDropAt >= 0.0f && t - s.snapshotTestDropAt >= 0.1f) {
            const bool saved = PlaySnapshot::Save(s, s.snapshotTestDir + "/a.state");
            std::cout << "[PlaySnapshot] 시험 저장 " << (saved ? "완료" : "실패") << ": t=" << t << "초, 손님 "
                      << s.customerManager.customers.size() << "명" << std::endl;
            return true;
        }
        return false;
    }
};

bool PlaySnapshot::UpdateTest(PlayScene& scene, float deltaTime) { return Test::Update(scene, deltaTime); }

bool PlaySnapshot::Save(const PlayScene& scene, const std::string& path) {
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
    // 임시 파일에 다 쓴 뒤 바꿔 넣는다 (쓰다가 꺼져도 이전 파일이 깨지지 않게)
    const std::string temp = path + ".tmp";
    {
        std::ofstream file(temp, std::ios::binary | std::ios::trunc);
        if (!file || !Impl::Save(scene, file)) {
            std::cerr << "[PlaySnapshot] " << temp << " 파일을 쓰지 못했습니다.\n";
            return false;
        }
    }
    std::filesystem::rename(temp, path, error);
    if (error) {
        std::cerr << "[PlaySnapshot] " << path << " 저장 실패: " << error.message() << "\n";
        return false;
    }
    return true;
}

bool PlaySnapshot::Load(PlayScene& scene, const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    // 끝까지 다 쓴 파일인지 먼저 본다 (아니면 아무것도 바꾸지 않는다)
    if (lines.empty() || lines.back() != "end") {
        std::cerr << "[PlaySnapshot] " << path << " 파일이 온전하지 않아 그날 처음부터 시작합니다.\n";
        return false;
    }
    if (!Impl::Load(scene, lines)) {
        std::cerr << "[PlaySnapshot] " << path << " 파일 형식이 달라 그날 처음부터 시작합니다.\n";
        return false;
    }
    return true;
}
