#pragma once

#include "prelude.h"

//template <typename T>
//struct SMap;

// Prototypes
Vec<nbloon::Proto> bloon_protos;
Vec<nproj::Proto> proj_protos;
Vec<ntower::Proto> tower_protos;

// Global Game State
blist::BList* bloons;
plist::PList* projs;
tlist::TList* towers;

i32 hp;
f32 money;
// Map map;
// some more info about current round, round state, how far we're into the round, and so much more
// also like, game state machine that includes paused, in menus, in game, all other menus and stuff idk#pragma once


/*
https://topper64.co.uk/nk/btd6/income

The core sources of income are $1 for every pop, and $100+n for completing round n. 
These make up the round cash column. Due to the high numbers of bloons in later rounds, 
cash per pop is reduced to $0.5 after round 50, $0.2 after round 60, $0.1 after 85, $0.05 after 100, and $0.02 beyond 120.

Freeplay — after round 80 — brings several changes: blimps gain an extra 2% health (and some speed) per round; 
all non-blimps now have only one child in an effort to reduce lag; and ceramics are replaced by “superceramics” with 60 health, 
but which give enough cash to make up for having fewer children. Other bloons, such as purple, do not accommodate for this.
*/