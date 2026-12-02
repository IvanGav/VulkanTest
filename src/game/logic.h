#pragma once

#include "tlist.h"
#include "path.h"
#include "global.h"
#include "../core/threadvec.h"

// TODO move into `prelude.h` and get out of here
npath::Path path;

struct {
    engine::TextureRef monke;
    engine::TextureRef monke2;
    engine::TextureRef projectile;
    engine::TextureRef glue_projectile;
    engine::TextureRef ground;

    engine::TextureRef moab;
    engine::TextureRef bfb;
    engine::TextureRef zomg;
    engine::TextureRef ddt;
    engine::TextureRef bad;

    engine::TextureRef red;
    engine::TextureRef blue;
    engine::TextureRef green;
    engine::TextureRef yellow;
    engine::TextureRef pink;
    engine::TextureRef black;
    engine::TextureRef white;
    engine::TextureRef zebra;
    engine::TextureRef lead;
    engine::TextureRef rainbow;
    engine::TextureRef urple;
    engine::TextureRef ceramic;

    struct {
        engine::TextureRef bloon_glue;
        engine::TextureRef blimp_glue;
        engine::TextureRef bloon_corrosive_glue;
        engine::TextureRef blimp_corrosive_glue;
    } effect;
} textures;

struct {
    engine::MeshRef monke;
    engine::MeshRef moab;
    engine::MeshRef quad;
} meshes;

u32 compute_thread_count = 6;

namespace logic {

    std::mutex frame_arena_mutex;

    struct HitRecord {
        PID proj;
        TID tower;
        u32 damage;
        bool can_overkill;
    };

    // mini slot map without ability to remove elements
    struct RecordedHits {
        Vec<u32> slots; // stores `index+1` where `index` is the index of that BID's hit list in `recorded_hits_infos`; that also means that if `slots[i] == 0`, then it's an unintialized value
        Vec<P<BID, Vec<HitRecord>>> infos;

        static RecordedHits create() { return { .slots = {.arena = &frame_arena }, .infos = {.arena = &frame_arena} }; }

        void record_hit(BID target, HitRecord record) {
            if (target.i >= slots.size) {
                slots.resize(target.i + 1);
            }
            if (slots[target.i] == 0) {
                // bloon is not yet recorded
                infos.push({ target, Vec<HitRecord> {.arena = &frame_arena } });
                slots[target.i] = infos.size; // this is on purpose +1 of the true index; it is going to be confusing, but i won't be touching this too often
            }
            find(target).push(record);
        }
        void record_hit(BID target, TID source, u32 damage, bool can_overkill) {
            record_hit(target, HitRecord{ .tower = source, .damage = damage, .can_overkill = can_overkill });
        }
        void record_hit(BID target, PID source) {
            nproj::Projectile const* p = projs->find(source);
            nbloon::Bloon const* b = bloons->find(target);
            record_hit(target, HitRecord{ .proj = source, .tower = p->parent_tower, .damage = p->get_damage(b->get_type()), .can_overkill = p->can_overkill(b->get_type()) });
        }
        void record_hit(nbloon::Bloon const& target, nproj::Projectile const& source) {
            record_hit(target.id, HitRecord{ .proj = source.id, .tower = source.parent_tower, .damage = source.get_damage(target.get_type()), .can_overkill = source.can_overkill(target.get_type()) });
        }
        void add_record(BID target, Vec<HitRecord> hits) {
            if (target.i >= slots.size) {
                slots.resize(target.i + 1);
            }
            if (slots[target.i] == 0) {
                infos.push({ target, hits });
                slots[target.i] = infos.size; // this is on purpose +1 of the true index; it is going to be confusing, but i won't be touching this too often
            }
            else {
                find(target).push_slice(hits.full_slice());
            }
        }
        void add_record(BID target, Slice<HitRecord> hits) {
            if (target.i >= slots.size) {
                slots.resize(target.i + 1);
            }
            if (slots[target.i] == 0) {
                infos.push({ target, Vec<HitRecord> {.arena = &frame_arena } });
                slots[target.i] = infos.size; // this is on purpose +1 of the true index; it is going to be confusing, but i won't be touching this too often
            }
            find(target).push_slice(hits);
        }
        Vec<HitRecord>& find(BID target) {
            assert(slots[target.i] - 1 < infos.size);
            return infos[slots[target.i] - 1].b;
        }
        void invalidate() {
            infos.invalidate();
            slots.invalidate();
        }
        RecordedHits& operator+=(RecordedHits const& other) {
            for (P<BID, Vec<HitRecord>> const& info : other.infos) {
                add_record(info.a, info.b);
            }
            return *this;
        }
        RecordedHits& operator+=(P<BID, Slice<HitRecord>> const& other) {
            add_record(other.a, other.b);
            return *this;
        }
        RecordedHits& operator+=(Slice<P<BID, HitRecord>> const& other) {
            for (P<BID, HitRecord> const& info : other) {
                record_hit(info.a, info.b);
            }
            return *this;
        }
        RecordedHits& operator+=(Slice<P<BID, PID>> const& other) {
            for (P<BID, PID> const& info : other) {
                record_hit(info.a, info.b);
            }
            return *this;
        }
    };

    RecordedHits global_hits;

    // non thread safe
    void record_hit(BID target, TID source, i32 damage, bool can_overkill) {
        global_hits.record_hit(target, source, damage, can_overkill);
    }

    void init() {
        global_hits = RecordedHits::create();
    }

    void detect_hits(u32 from, u32 to, ThreadVec<P<BID, PID>>& hits) {
        for (u32 i = from; i < to; i++) {
            nbloon::Bloon const& bloon = bloons->list[i];
            for (nproj::Projectile& proj : projs->list) {
                if (
                    proj.pierce > 0 &&
                    bloon.proto->hitbox.intersect(&proj.proto->hitbox, bloon.pos, proj.pos, bloon.dir, proj.dir) &&
                    proj.can_hit(bloon.type) &&
                    !projs->has_hit(proj.id, bloon.bft)
                    ) {
                    if (proj.can_pop(bloon.type)) {
                        hits.push(P<BID, PID>{ bloon.id, proj.id }, frame_arena_mutex);
                    }
                    else {
                        proj.pierce = 0; // thread safe because we discard this projectile's hits later anyway
                    }
                }
            }
        }
    }

    void updateTick() {
        for (nbloon::Bloon& bloon : bloons->list) {
            bloon.effect_update();
            bloon.move();
        }
        for (nproj::Projectile& proj : projs->list) { proj.move(); }
        for (ntower::Tower& tower : towers->list) { tower.tick(); }
        for (nbloon::Bloon const& bloon : bloons->list) {
            if (bloon.is_exited()) {
                todo; // need to decrement the `list` iterator
                // TODO additional logic on bloon exited
                bloons->del(bloon.id);
            }
        }
        u32 reserve_size = max(max(projs->list.size, bloons->list.size), 512u);
        Vec<ThreadVec<P<BID, PID>>> hits = Vec<ThreadVec<P<BID, PID>>>{ .arena = &frame_arena }; hits.reserve(compute_thread_count);
        std::vector<std::thread> threads; threads.reserve(compute_thread_count);
        u32 bloons_per_thread = bloons->list.size / compute_thread_count + 1; // +1 for off-by-one when `bloons->list.size % compute_thread_count > 0`, but I don't want to put modulo in because reasons
        for (u32 i = 0; i < compute_thread_count; i++) {
            hits.push({ .arena = &frame_arena });
            hits[i].reserve(reserve_size, frame_arena_mutex); // reserve some (large) arbitrary amount to begin with
        }
        for (u32 i = 0; i < compute_thread_count; i++) {
            threads.push_back(std::thread(
                detect_hits,
                i * bloons_per_thread, // from
                min((i + 1) * bloons_per_thread, bloons->list.size), // to
                std::ref(hits[i]) // hits vec
            ));
        }
        for (u32 i = 0; i < compute_thread_count; i++) {
            threads[i].join();
        }
        for (u32 i = 0; i < compute_thread_count; i++) {
            global_hits += hits[i].full_slice(); // has to be a separate loop, since `global_hits` is not thread safe
        }
        Vec<nbloon::Bloon> children = Vec<nbloon::Bloon>{ .arena = &frame_arena };
        children.reserve(128); // arbitrary
        for (P<BID, Vec<HitRecord>> const& bhits : global_hits.infos) {
            nbloon::Bloon* bloon = bloons->find(bhits.a);
            assert(bloon != nullptr);
            children.clear();
            children.push(*bloon); // queue up this bloon for damaging
            for (HitRecord const& hit : bhits.b) {
                if (hit.proj != PID{}) {
                    if (projs->find(hit.proj) == nullptr) { std::cout << hit.proj.i << "i" << hit.proj.gen << "g is nullptr, while the projs.size = " << projs->list.size; panic; }
                    nproj::Projectile& proj = *projs->find(hit.proj);
                    if (proj.pierce == 0) { continue; } // this projectile has hit a bloon it cannot pop and died
                    proj.pierce -= 1;
                    if (!proj.proto->apply_effect.is_null()) {
                        for (nbloon::Bloon& b : children) {
                            b.apply_effect(&proj.proto->apply_effect, proj.parent_tower); // TODO not ideal, as it's possible to inflict effect on all children as though it was parent, without any checks that this is allowed to pass onto children and disregarding the soaking layers already skipped... yeah TODO
                        }
                    }
                    if (!proj.has_flag(nproj::FlagsBit::SkipRecordHits)) { projs->record_hit(hit.proj, bloon->bft); }
                }
                u32 damage_dealt = 0;
                // non-overkilling damage; can only apply if the original bloon hasn't popped yet
                if (!hit.can_overkill && (children.size == 1 && children[0].id == bloon->id)) {
                    damage_dealt += min(u32(max(0, children[0].hp)), hit.damage); // do as much damage as possible until bloon is left with 0 hp; if bloon is already overkilled - do 0 damage; honestly the negative hp check is not needed... but I'm keeping it for bug prevention sake
                    children[0].hp -= damage_dealt;
                }
                else if (hit.can_overkill) {
                    for (nbloon::Bloon& b : children) {
                        damage_dealt += min(u32(max(0, b.hp)), hit.damage); // only attribute the damage dealt to this layer
                        b.hp -= i32(hit.damage);
                    }
                }
                for (u32 i = 0; i < children.size;) {
                    if (children[i].is_dead()) {
                        for (u32 j = 0; j < children[i].num_children(); j++) {
                            children.push(children[i].get_child(j));
                            nbloon::Bloon const& child = children.back();
                            damage_dealt += child.proto->hp - max(child.hp, 0); // TODO if fortified, `child.proto->hp` is inaccurate
                        }
                        children.remove_swap(i);
                    }
                    else {
                        i += 1;
                    }
                }
                // attribute the true damage dealt
                ntower::Tower* t = towers->find(hit.tower);
                if (t != nullptr) { t->pop_count += damage_dealt; }
            }
            if (children.size == 1 && children[0].id == bloon->id) {
                // has not been killed; replace with new state
                *bloon = children[0];
            }
            else {
                // the bloon has been killed; remove it and add its children
                bloons->del(bloon->id);
                //std::sort(children.begin(), children.end()); // TODO make bloon comparison operator actually good
                for (u32 i = 0; i < children.size; i++) {
                    children[i].move_child(i);
                    bloons->add(children[i]);
                }
            }
        }
        for (u32 i = 0; i < projs->list.size;) {
            if (projs->list[i].pierce == 0 || projs->list[i].lifetime_ticks == 0) {
                projs->del(projs->list[i].id);
            }
            else {
                i += 1;
            }
        }
        global_hits.invalidate();
    }

    // Remove tower with tid `id` and handles game logic for removing the tower
    void remove_tower(TID id) {
        ntower::Tower* tower = towers->find(id);
        if (tower == nullptr) { warn("tried removing a non existing tower"); return; }
        // remove all children, remove self from the parent if any
        if (tower->parent != TID{}) {
            ntower::Tower* parent = towers->find(tower->parent);
            if (parent == nullptr) { warn("tower had an non existing parent, aborting removal"); return; }
            if (parent->children.remove_first_of(id)) { warn("parent did not have this tower as child, aborting removal"); return; }
        }
        for (TID const& child_id : tower->children) {
            remove_tower(child_id);
        }
        towers->del(id);
    }
}