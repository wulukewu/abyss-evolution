#include "abyss/simulation.hpp"

namespace abyss {

Vec2 angler_lure(const Agent& angler) noexcept {
    const Vec2 down = Vec2{-angler.facing.y, angler.facing.x} * (angler.facing.x < 0 ? -1.0F : 1.0F);
    return angler.position + (angler.facing * 1.10F - down * .83F) * angler.body_size;
}

PredatorTuning predator_tuning(Zone zone) noexcept {
    constexpr std::array tuning{
        PredatorTuning{1.0F, 28, 3}, PredatorTuning{1.25F, 26, 4}, PredatorTuning{1.5F, 21, 4},
    };
    return tuning[static_cast<std::size_t>(zone)];
}

unsigned lunge_appetite(Species species, float size, float school_size) noexcept {
    if (species == Species::leviathan) return Simulation::leviathan_appetite;
    if (food_relation(school_size, size) != FoodRelation::danger) return 1;
    return size / school_size < 2.5F ? 3 : 4;
}

float Simulation::player_detection_scale(const Agent& hunter) const noexcept {
    if (!world_.nursery || tick_ < nursery_refuge_ticks || hunter.species == Species::leviathan) return 1;
    if (hunter.species != Species::shallow_hunter) return 1.10F;
    // Small schools have little wake; larger schools attract hunters across more of the reef.
    if (population_ < 6) return .62F;
    return 1.12F + .024F * static_cast<float>(std::min<std::size_t>(population_ - 6, 18));
}

void Simulation::plan_hunts() {
    // All workers consume the same already committed poses and attack phases.
    const float pack_radius = world_.nursery && tick_ >= nursery_refuge_ticks && population_ >= 8 ? 320 : 240;
    hunt_orders_.assign(world_.agents.size(), {});
    pack_hunters_.clear();
    for (std::size_t i = 0; i < world_.agents.size(); ++i) {
        const auto& fish = world_.agents[i];
        if ((fish.species == Species::shallow_hunter || fish.species == Species::barracuda) &&
            fish.sated_ticks == 0) pack_hunters_.push_back(i);
    }
    for (const auto i : pack_hunters_) {
        const auto& leader = world_.agents[i];
        if (hunt_orders_[i].leader || leader.pursuit == 0) continue;
        const Agent* target = find_agent(leader.pursuit);
        if (!target || !target->player() || target->size() >= leader.size() || !visible_to(*target, leader.position)) continue;
        if (entered_kelp_) continue;
        const float reach = species_parameters(leader.species).perception * player_detection_scale(leader) *
                            (school_in_kelp_ ? .35F : 1.0F);
        if (length_squared(target->position - leader.position) > reach * reach) continue;
        const auto limit = predator_tuning(zone_at(world_.depth_at(leader.position))).pack_limit;
        unsigned flank = 1;
        for (const auto j : pack_hunters_) {
            const auto& member = world_.agents[j];
            if (j == i || hunt_orders_[j].leader || member.species != leader.species ||
                (member.attack.phase != AttackPhase::idle && member.pack_leader != leader.id) ||
                length_squared(member.position - leader.position) > pack_radius * pack_radius) continue;
            hunt_orders_[j] = {&leader, target, flank++};
            if (flank == limit) break;
        }
        if (flank > 1) hunt_orders_[i] = {&leader, target, 0};
    }
}

void Simulation::index_ink() {
    if (world_.ink.empty()) return;
    ink_cover_.assign(world_.agents.size(), world_.ink.size());
    for (std::size_t i = 0; i < world_.agents.size(); ++i) {
        for (std::size_t j = 0; j < world_.ink.size(); ++j) {
            if (length_squared(world_.agents[i].position - world_.ink[j].center) <= InkCloud::radius * InkCloud::radius) {
                ink_cover_[i] = j;
                break;
            }
        }
    }
}

bool Simulation::visible_to(const Agent& target, Vec2 observer) const {
    if (target.player() && in_nursery_refuge(target.position)) return false;
    if (target.camouflaged && length_squared(target.position - observer) > target.size() * target.size() * 4.84F) {
        return false;
    }
    if (world_.ink.empty()) return true;
    const auto index = static_cast<std::size_t>(&target - world_.agents.data());
    const auto cover = ink_cover_[index];
    return cover == world_.ink.size() ||
           length_squared(observer - world_.ink[cover].center) <= InkCloud::radius * InkCloud::radius;
}

bool Simulation::in_nursery_refuge(Vec2 position) const noexcept {
    return tick_ < nursery_refuge_ticks && world_.nursery && length_squared(position - *world_.nursery) <=
           nursery_refuge_radius * nursery_refuge_radius;
}

bool Simulation::kelp_at(Vec2 center) const noexcept {
    return std::ranges::any_of(world_.hotspots, [&](const Hotspot& spot) {
        return spot.zone == Zone::twilight && length_squared(center - spot.center) <= spot.radius * spot.radius;
    });
}

void Simulation::update_species() {
    for (auto& ink : world_.ink) if (ink.ticks != 0) --ink.ticks;
    std::erase_if(world_.ink, [](const InkCloud& ink) { return ink.ticks == 0; });
    for (std::size_t i = 0; i < next_agents_.size(); ++i) {
        const auto& fish = next_agents_[i];
        if (fish.species == Species::squid && fish.trait_ticks == Agent::ink_cooldown &&
            world_.agents[i].trait_ticks == 0) world_.ink.push_back({world_.agents[i].position});
        if (fish.pursuit == 0) continue;
        const auto victim = std::ranges::lower_bound(next_agents_, fish.pursuit, {}, &Agent::id);
        if (victim != next_agents_.end() && victim->id == fish.pursuit &&
            victim->species == Species::puffer && victim->trait_ticks == 0) {
            victim->trait_ticks = Agent::inflation_duration + Agent::inflation_cooldown;
        }
    }
}

}  // namespace abyss
