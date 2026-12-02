#pragma once

#include "game/logic.h"

namespace perftest {
	void reset_world() {
		data::update = 0;
		bloons->clear();
		projs->clear();
		towers->clear();
		nbloon::BFT::reset_family_count();
	}
	void setup_world(u32 setting) {
		switch (setting) {
		case 0: {
			// spawn 25 spaced BADs
			const u32 NUM_BAD = 25;
			for (u32 i = 0; i < NUM_BAD; i++) {
				nbloon::Bloon b = nbloon::Bloon::spawn(&bloon_protos.back(), &path);
				b.move_child(i * 4);
				bloons->add(b);
			}
			// find the op minigun
			u32 op_minigun = U32_MAX;
			for (u32 i = 0; i < tower_protos.size; i++) { if (strcmp(tower_protos[i].tower_name, "Op Minigun") == 0) { op_minigun = i; break; } }
			// spawn 10 op miniguns in a circle
			const u32 NUM_MONKE = 10;
			const u32 DIST_MONKE = 5;
			for (u32 i = 0; i < NUM_MONKE; i++) {
				glm::vec2 pos = { glm::cos(glm::radians(360.0 / NUM_MONKE) * i) * DIST_MONKE, glm::sin(glm::radians(360.0 / NUM_MONKE) * i) * DIST_MONKE };
				towers->add(ntower::Tower::spawn(&tower_protos[op_minigun], pos, 0.0));
			}
			break;
		}
		default: err("invalid world setup setting (for perftest): ", setting);
		}
	}
	void run(u32 setting, bool pbloon, bool pproj, bool ptower) {
		reset_world();
		setup_world(setting);
		std::vector<f64> frame_time_ms; frame_time_ms.reserve(1024);
		for (u32 i = 0; i < 8192 && bloons->list.size > 0; i++) {
			frame_arena.reset();
			std::chrono::steady_clock::time_point start = std::chrono::high_resolution_clock::now();
			logic::updateTick();
			std::chrono::steady_clock::time_point end = std::chrono::high_resolution_clock::now();
			frame_time_ms.push_back(std::chrono::duration<f64, std::chrono::milliseconds::period>(end - start).count());
			//data::updateTick();
			data::update += 1;
		}
		std::sort(frame_time_ms.begin(), frame_time_ms.end());
		u32 sim_frames = u32(frame_time_ms.size());
		f64 time_sum = 0.0;
		f64 time_high = 0.0;
		f64 time_low = F64_INF;
		f64 time_sum1p = 0.0;
		for (u32 i = 0; i < frame_time_ms.size(); i++) {
			f64 t = frame_time_ms[i];
			time_sum += t;
			time_high = max(time_high, t);
			time_low = min(time_low, t);
			if ((frame_time_ms.size() - i) < (sim_frames / 100)) { time_sum1p += t; }
		}
		f64 time_mean = time_sum / sim_frames;
		f64 time_mean1p = time_sum1p / (sim_frames / 100);
		
		// check end state
		if (pbloon) {
			std::cout << "Bloons:" << std::endl;
			for (nbloon::Bloon const& b : bloons->list) {
				std::cout << b.proto->name << " (g" << b.id.gen << "i" << b.id.i << "); pos = (" << b.pos.x << ", " << b.pos.y << "); hp = " << b.hp << "; effect# = " << b.effects.size << std::endl;
			}
		}
		if (pproj) {
			std::cout << "Projectiles:" << std::endl;
			for (nproj::Projectile const& p : projs->list) {
				std::cout << (u64)p.proto << "; pos = (" << p.pos.x << ", " << p.pos.y << "); pierce = " << p.pierce << "; lifetime = " << p.lifetime_ticks << std::endl;
			}
		}
		if (ptower) {
			std::cout << "Towers:" << std::endl;
			for (ntower::Tower const& t : towers->list) {
				std::cout << t.proto->tower_name << " (g" << t.id.gen << "i" << t.id.i << "); pos = (" << t.pos.x << ", " << t.pos.y << "); pops = " << t.pop_count << "; bonus money = " << t.bonus_money_count << std::endl;
			}
		}
		std::cout << "Timing:" << std::endl;
		std::cout << "Updates: " << sim_frames << std::endl;
		std::cout << "Mean:   " << time_mean << " ms/update" << std::endl;
		std::cout << "Low:    " << time_low << " ms/update" << std::endl;
		std::cout << "High:   " << time_high << " ms/update" << std::endl;
		std::cout << "1% high mean: " << time_mean1p << " ms/update" << std::endl;
	}
}

/*
Records (release):

v1:
Setting 0 (6 threads):
Mean: ~3.5 ms/update
Low:  ~2.4 ms/update
High: ~8.5-10.0 ms/update
1% high mean: ~7.5 ms/update

v2:
Setting 0 (6 threads):
Mean: ~3.7 ms/update
Low:  ~2.5 ms/update
High: ~9.5 ms/update
1% high mean: ~7.6 ms/update

v3:
Setting 0 (1 thread):
Mean: ~4.5 ms/update
Low:  ~0.7 ms/update
High: ~23.0 ms/update
1% high mean: ~18.8 ms/update

Setting 0 (6 threads):
Mean: ~3.6 ms/update
Low:  ~2.3 ms/update
High: ~9.2 ms/update
1% high mean: ~7.1 ms/update
*/