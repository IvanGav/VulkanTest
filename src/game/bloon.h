#pragma once

#include "prelude.h"
#include "hitbox.h"
#include "move.h"
#include "global.h"
#include "visual.h"

// Types:
// Note: Types are what allows you to do additional damage, targeting, etc based on; any consequential effect should have an associated type
// Blimp, Boss (2) - absolutely required
// Lead, Camo, Ceramic, White, Black, Purple (6) - normal types
// Regrow, Fortified (2) - hard coded "effect" types - cannot be replicated with true effects - setting these on spawn will automatically set other important variables (regrow info, hp)
// Glue (top, middle, bottom), Freeze, Stun (3-5)

namespace logic {
    void record_hit(BID target, TID source, i32 damage, bool can_overkill);
}

namespace nbloon {
// bitmask for lead/purple/white/black/etc
struct Type {
    typedef u32 TypeU;
    TypeU val;

    Type operator|(Type other) const { return Type{ .val = (TypeU)(this->val | other.val) }; }
    Type operator&(Type other) const { return Type{ .val = (TypeU)(this->val & other.val) }; }
    Type operator-(Type other) const { return Type{ .val = (TypeU)(this->val & ~other.val) }; } // bitclear
    bool has_each(Type other) const { return (val & other.val) == other.val; }
    bool has_any(Type other) const { return (val & other.val) != (TypeU)(0); }
    auto operator<=>(Type const&) const = default;
};

// The core types that game absolutely requires
const Type BTYPE_BLIMP = { 1 << 0 };
const Type BTYPE_BOSS = { 1 << 1 };
const Type BTYPE_REGROW = { 1 << 2 };
const Type BTYPE_FORTIFIED = { 1 << 3 };
const Type BTYPE_CAMO = { 1 << 4 };

const f32 STEPS_CHILD_MOVE = 0.5f;
const u32 REGROW_TICKS = 60 * 3;
const u32 REGROW_INITIAL_ALLOWED_COUNT = 16;

struct Proto {
    const char* name;
    u32 tier; // numerical tier assigned to this bloon

    i32 hp;
    Type type;
    f32 speed;
    Slice<Proto*> children;
    hitbox::HB hitbox;
    f32 max_hitbox_dist; // distance to farthest point on a hitbox; basically defines the AABB of this hitbox
    bool speed_status_immune; // TODO probably replace with "f32 speed_status_mult" or something, because BFBs also get slowed down less... i think
    Type inherit_types; // types to be gained only if parent has them

    u32 fortified_hp_mult; // regrettably, fortified has to be hard coded for now
    u32 money;

    visual::Static sprite;
};

// Bloon Family Tree
// Specifies parent-child relationship between bloons
u32 family_count = 0;
struct BFT {
    u32 tree;
    u32 family;
    u8 layer;

    // Not thread safe
    static BFT spawn() {
        family_count++;
        return BFT { .tree = 0, .family = family_count, .layer = 0 };
    }
    static void reset_family_count() { family_count = 0; }
    static BFT null() { return BFT {.family = 0}; }
    bool is_null() const { return family == 0; }
    
    // Return true iff `self` is a parent or a child of `other`. That means, if self and `other` are in the same subtree.
    bool same_subtree_as(BFT other) const {
        if(family != other.family) { return false; }
        u8 min_layer = min(layer, other.layer);
        u32 mask = u32(first_n_bits_mask(min_layer));
        return (tree & mask) == (other.tree & mask);
    }

    // Given that this FT will produce `child_count` children total, get `child_num` child's FT
    // `child_num` is 0-indexed
    BFT get_child(u8 child_count, u8 child_num) const {
        assert(child_num < child_count);
        BFT child = *this; // clone self
        if(child_count == 1) {
            return child;
        }
        u8 add_layer = std::bit_width<u8>(child_count - 1);
        assert(child.layer + add_layer < 32); // otherwise shl by too much; TODO improve
        child.tree |= ((u32) child_num) << child.layer;
        child.layer += add_layer;
        return child;
    }

    bool operator==(const BFT& other) const {
        return family == other.family && tree == other.tree && layer == other.layer;
    }
};

typedef u8 Flags;

enum class FlagsBit {
    CannotSoakFromBlimp = 1 << 0, // if parent is blimp, do not soak
    CannotSoakToBlimp = 1 << 1, // if child is blimp, do not soak
    Unused4 = 1 << 2,
    Unused8 = 1 << 3,
    Unused16 = 1 << 4,
    Unused32 = 1 << 5,
    Unused64 = 1 << 6,
    Unused128 = 1 << 7
};

// The effect part that is "summable". You can total up the bonus speed, types, damage increases, etc
struct EffectStat {
    f32 speed_mult;
    Type add_type;
    Type remove_type;
    f32 money_mult;
    i32 flat_damage_increase;
    Flags flags;

    // Get effect that, when added (operator+) to another EffectProto, does not change it
    static EffectStat unit() {
        return EffectStat{
            .speed_mult = 1.0f,
            .add_type = {},
            .remove_type = {},
            .money_mult = 1.0f,
            .flat_damage_increase = 0,
            .flags = 0
        };
    }
    EffectStat operator+(EffectStat const& other) const {
        return EffectStat{
            .speed_mult = speed_mult * other.speed_mult,
            .add_type = add_type | other.add_type,
            .remove_type = remove_type | other.remove_type,
            .money_mult = money_mult * other.money_mult,
            .flat_damage_increase = flat_damage_increase + other.flat_damage_increase,
            .flags = Flags(flags | other.flags)
        };
    }
    bool is_unit() const { return *this == EffectStat::unit(); }
    auto operator<=>(EffectStat const&) const = default;
};

// When effect with same `id` is applied, it simply replaces the previous instance of this effect `id`
// For now, don't allow same effect stacking
struct EffectProto {
    const char* name;
    u32 id; // only one effect with same id can be applied at a time
    u32 priority; // when bloon has effect with same id, less priority = discard, same priority = refresh, more priority = replace
    u32 sprite_id;

    u32 duration_ticks;
    u32 soak_layer_count;

    EffectStat stat;

    // Damage Over Time
    i32 dot_damage;
    u32 dot_cooldown_ticks;

    // TODO on bloon death callback?

    bool is_null() const { return name == nullptr; }
};

struct Effect {
    EffectProto const* proto;
    u32 expire_tick;
    u32 dot_activation_tick; // update on which dot should apply and reset this field
    u32 soak_layers_left;
    TID applicant;

    static Effect spawn(EffectProto const* proto, TID applicant) {
        return Effect{
            .proto = proto,
            .expire_tick = proto->duration_ticks == U32_MAX ? U32_MAX : data::update + proto->duration_ticks,
            .dot_activation_tick = proto->dot_cooldown_ticks == U32_MAX ? U32_MAX : data::update + proto->dot_cooldown_ticks,
            .soak_layers_left = proto->soak_layer_count,
            .applicant = applicant,
            // TODO upgrade to C++26 for these:
            //.expire_tick = std::saturating_add(data::update, proto->duration_ticks),
            //.dot_activation_tick = std::saturating_add(data::update, proto->dot_cooldown_ticks)
        };
    }

    // refresh the duration and layers to soak left, but leave DOT alone
    void refresh(TID applicant = TID{}) {
        expire_tick = proto->duration_ticks == U32_MAX ? U32_MAX : data::update + proto->duration_ticks; // TODO upgrade to C++26
        soak_layers_left = proto->soak_layer_count;
        if (applicant != TID{}) { this->applicant = applicant; }
    }

    Effect pass_to_child(bool count_soak_layer) const {
        assert(soak_layers_left > 0);
        Effect e = *this;
        if (count_soak_layer) { e.soak_layers_left -= 1; }
        return e; // TODO optionally refresh the DOT
    }
    bool can_pass_to_child(Type self_type, Type child_type) const {
        if ((proto->stat.flags & Flags(FlagsBit::CannotSoakFromBlimp)) != Flags(0) && self_type.has_any(BTYPE_BLIMP)) { return false; }
        if ((proto->stat.flags & Flags(FlagsBit::CannotSoakToBlimp)) != Flags(0) && child_type.has_any(BTYPE_BLIMP)) { return false; }
        return soak_layers_left > 0;
    }
    bool is_expired() const { return data::update >= expire_tick; }
    bool is_dot_ready() const { return data::update >= dot_activation_tick; }
    void refresh_dot() { assert(proto->dot_cooldown_ticks != U32_MAX); dot_activation_tick = data::update + proto->dot_cooldown_ticks; }
};

// this is an incredibly primitive and limited regrow system
// it only safely and correctly allows:
// - regrowing bloons that only spawn one kind (proto) of children
// - regrowing bloons that are children to only one kind (proto) of bloon
// which still makes it enough for base BTD6 gameplay, so I'm just going to do this for now
// when I actually need a *proper* regrow system, I'll come back and rework it
// TODO nevermind, say, black and white regrow; I need one lineage to regrow to black, another to white; purple is even more egregious
struct RegrowStatus {
    u32 regrows_left; // how many more layers are allowed to be regrown
    u32 layers_left; // how many layers allowed to regrow above this one; ie define the "original regrow bloon" tier
    u32 regrown_layers; // how many layers have been regrown over the "true" bloon
    u32 regrow_on_tick;
};

// represents a Bloon entity
struct Bloon {
    glm::vec2 pos;
    BID id;
    BFT bft;
    Type type; // type can sometimes change dynamically
    f32 dir;
    i32 hp; // current hp
    nmove::MoveAlongRoad movement;
    Proto* proto;
    TinyVec<Effect, 6> effects;
    EffectStat cumulative_stat_effect_cache;
    RegrowStatus regrow_status;

    static Bloon spawn(Proto* proto, npath::Path* path, Type apply_type = {}) {
        Bloon b = Bloon {
            .pos = path->nodes[0],
            .bft = BFT::spawn(),
            .type = proto->type | apply_type,
            .dir = blm::dir(path->nodes[1] - path->nodes[0]),
            .movement = nmove::MoveAlongRoad { .waypoint = path->nodes[1], .target_node = 1, .road_pos = 0.0, .speed = proto->speed, .path = path },
            .proto = proto,
            .effects = { .arena = &round_arena }, // bloons cannot survive past the end of round
            .cumulative_stat_effect_cache = EffectStat::unit(),
            .regrow_status = { .regrows_left = REGROW_INITIAL_ALLOWED_COUNT },
        };
        b.hp = i32(b.get_max_hp()); // will include fortified bonus when `b` has fortified type
        return b;
    }

    // `child_num` is 0-indexed
    // if `add_own_hp` is true, current `hp` is added to child's `hp`; useful for overkill calculations
    // if `count_effect_soak_layer` is false, effects will not decrease their soak layers; useful to control when effect soaking is applied vs just passed down during bloon overkill
    Bloon get_child(u32 child_num, bool add_own_hp = true, bool count_effect_soak_layer = true) const {
        assert(child_num < proto->children.size);
        Proto* child_proto = proto->children[child_num];
        TinyVec<Effect, 6> child_effects = { .arena = &round_arena };
        for (u32 i = 0; i < effects.size; i++) {
            if (effects[i].can_pass_to_child(get_type(), child_proto->type)) { // Note, uses the base child type without any effects applied; should not matter at all, but would be recursive problem otherwise
                child_effects.push(effects[i].pass_to_child(count_effect_soak_layer));
            }
        }
        Bloon child = Bloon{
            .pos = pos,
            .bft = bft.get_child(proto->children.size, child_num),
            .type = child_proto->type | (child_proto->inherit_types & type), // Note, this uses the base type, not including any that were added with effects, since effects are responsible for soaking self to children
            .dir = dir,
            .movement = movement,
            .proto = child_proto,
            .effects = child_effects,
            .cumulative_stat_effect_cache = EffectStat::unit(),
        };
        child.hp = i32(child.get_max_hp()); // will include fortified bonus when `b` has fortified type
        if (add_own_hp) { child.hp += hp; }
        child.movement.speed = child_proto->speed;
        // regrow stuff here
        if (child.get_type().has_any(BTYPE_REGROW)) {
            child.regrow_status = regrow_status;
            child.regrow_status.layers_left += 1;
            if (child.regrow_status.regrown_layers > 0) {
                if (child_num == 0) {
                    child.regrow_status.regrown_layers -= 1;
                } else {
                    child.regrow_status.regrown_layers = U32_MAX; // this is a fully artificial bloon; down to last layer it should not give money or pops
                }
            }
            child.regrow_status.regrow_on_tick = data::update + REGROW_TICKS;
        }
        return child;
    }

    // replace self with a bloon that would've regrown from self
    void regrow() {
        Proto* parent = find_parent_proto();
        assert(get_type().has_any(BTYPE_REGROW));
        assert(regrow_status.layers_left > 0);
        assert(regrow_status.regrows_left > 0);
        assert(parent != nullptr);
        type = parent->type | (proto->inherit_types & type); // apply whatever type would've been passed down; not bulletproof, but should generally work
        movement.speed = parent->speed;
        proto = parent;
        hp = i32(get_max_hp());
        regrow_status.regrows_left -= 1;
        regrow_status.layers_left -= 1;
        regrow_status.regrown_layers += 1;
        regrow_status.regrow_on_tick = data::update + REGROW_TICKS;
    }

    u32 num_children() const { return proto->children.size; }
    void move() { movement.move(pos, dir, cumulative_stat_effect_cache.speed_mult); }
    bool is_exited() const { return movement.is_exited(); }
    bool is_dead() const { return hp <= 0; }
    // assuming `this` has been spawned at the place of its parent, and it's a `child_num`, regress the bloon along the track accordingly
    // TODO regress instead of progress
    void move_child(u32 child_num) {
        movement.move_helper(STEPS_CHILD_MOVE * child_num, pos, dir);
    }
    void update() {
        regrow_update();
        effect_update();
    }
    void regrow_update() {
        if (get_type().has_any(BTYPE_REGROW) && regrow_status.regrow_on_tick == data::update && regrow_status.layers_left > 0) {
            regrow();
            if (regrow_status.regrows_left == 0) {
                type = type - BTYPE_REGROW; // cannot regrow any more
            }
        }
    }
    void effect_update() {
        for (i32 i = 0; i < i32(effects.size); i++) {
            if (effects[i].is_dot_ready()) {
                logic::record_hit(id, effects[i].applicant, effects[i].proto->dot_damage, !get_type().has_any(BTYPE_BLIMP));
                effects[i].refresh_dot();
            }
            if (effects[i].is_expired()) {
                effects.remove_swap(i);
                i--;
            }
        }
        calculate_cumulative_effect_cache();
    }
    void calculate_cumulative_effect_cache() {
        EffectStat cum = EffectStat::unit();
        for (u32 i = 0; i < effects.size; i++) {
            cum = cum + effects[i].proto->stat;
        }
        cumulative_stat_effect_cache = cum;
    }
    Type get_type() const {
        return (type - cumulative_stat_effect_cache.remove_type) | cumulative_stat_effect_cache.add_type;
    }
    u32 get_max_hp() const {
        return get_type().has_any(BTYPE_FORTIFIED) ? (proto->hp * proto->fortified_hp_mult) : proto->hp;
    }
    f32 get_money() const {
        return proto->money * cumulative_stat_effect_cache.money_mult;
    }

    void apply_effect(EffectProto const* proto, TID applicant) {
        assert(!proto->is_null());
        for (Effect& e : effects) {
            if (e.proto->id == proto->id) {
                if (e.proto->priority == proto->priority) { e.refresh(applicant); }
                else if (e.proto->priority < proto->priority) { e = Effect::spawn(proto, applicant); }
                return;
            }
        }
        effects.push(Effect::spawn(proto, applicant));
    }

    engine::TexList get_textures() const {
        engine::TexList btexlist = { .num = 1, .list = { this->proto->sprite.texture } };
        if (get_type().has_any(BTYPE_CAMO)) {
            btexlist.list[btexlist.num] = textures.effect.camo;
            btexlist.num += 1;
        }
        if (get_type().has_any(BTYPE_REGROW)) {
            btexlist.list[btexlist.num] = textures.effect.regrow;
            btexlist.num += 1;
        }
        if (get_type().has_any(BTYPE_FORTIFIED)) {
            btexlist.list[btexlist.num] = textures.effect.fortified;
            btexlist.num += 1;
        }
        for (u32 i = 0; i < effects.size; i++) {
            btexlist.list[btexlist.num] = this->proto->sprite.tex_for_effect_id(effects[i].proto->sprite_id);
            btexlist.num += 1;
            if (btexlist.num == engine::TexList::max_textures()) { break; }
        }
        return btexlist;
    }

    auto operator<=>(const Bloon&) const = default;

    Proto* find_parent_proto() const {
        for (Proto& p : bloon_protos) {
            for (Proto* cp : p.children) {
                if (cp == proto) { return &p; }
            }
        }
        return nullptr;
    }
};

};

using nbloon::BTYPE_BLIMP;
using nbloon::BTYPE_BOSS;
using nbloon::BTYPE_FORTIFIED;
using nbloon::BTYPE_REGROW;
using nbloon::BTYPE_CAMO;
const nbloon::Type BTYPE_LEAD = { 1 << 5 };
const nbloon::Type BTYPE_CERAMIC = { 1 << 6 };
const nbloon::Type BTYPE_FROZEN = { 1 << 7 };

const nbloon::Type BTYPE_BLACK = { 1 << 8 };
const nbloon::Type BTYPE_WHITE = { 1 << 9 };
const nbloon::Type BTYPE_PURPLE = { 1 << 10 };

const nbloon::Type BTYPE_GLUE = { 1 << 11 };

const nbloon::Type PTYPE_SHARP = BTYPE_LEAD | BTYPE_FROZEN;