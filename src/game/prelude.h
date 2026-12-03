#pragma once

#include "../core/prelude.h"
#include "../core/mem.h"
#include "../core/slice.h"
#include "../core/str.h"
#include "../core/pair.h"
#include "../core/vec.h"
#include "../core/tinyvec.h"
#include "../graphics/data.h"
#include "../blm.h"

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
        engine::TextureRef fortified;
        engine::TextureRef camo;
        engine::TextureRef regrow;
    } effect;
} textures;

struct {
    engine::MeshRef monke;
    engine::MeshRef moab;
    engine::MeshRef quad;
} meshes;

namespace nbloon { struct Proto; struct Bloon; }
namespace nproj { struct Proto; struct Projectile; }
namespace ntower { struct Proto; struct Tower; }

namespace blist { struct BList; }
namespace plist { struct PList; }
namespace tlist { struct TList; }

// Generational ID - Bevy's "Entity" equivalent
// Null ID is just {.i=0,.gen=0}
// TODO ensure that this is still POD
template <typename T>
struct GID {
    u32 i;
    u32 gen;
    auto operator<=>(GID<T> const&) const = default;
};

// Specializations for the Generational IDs
typedef GID<nbloon::Bloon> BID;
typedef GID<nproj::Projectile> PID;
typedef GID<ntower::Tower> TID;

constexpr f32 range_btd_to_world(f32 btd_range) {
    return btd_range / 4; // TODO arbitrary
}
constexpr f32 bloon_speed_btd_to_world(f32 btd_dist) {
    return btd_dist / 500; // TODO arbitrary
}

u64 first_n_bits_mask(u8 number_of_bits_to_mask) {
    return number_of_bits_to_mask == 64 ? U64_MAX : (u64(1) << number_of_bits_to_mask) - 1;
}