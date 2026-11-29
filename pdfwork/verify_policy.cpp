// Verification harness for the DESIGN.md policy comparison example.
#include "audit/trace.hpp"
#include "dispatch/policy.hpp"
#include "dispatch/scheduler.hpp"
#include "warehouse/domain.hpp"

#include <iostream>
#include <memory>
#include <string>

namespace {

struct Scenario {
    const char* label;
    const char* station_a;
    int stock_a;
    const char* station_b;
    int stock_b;
    int order_quantity;
};

void run(const Scenario& scenario, const char* policy_name) {
    warehouse::Inventory inventory;
    inventory.add_station(scenario.station_a, scenario.stock_a);
    inventory.add_station(scenario.station_b, scenario.stock_b);
    audit::Trace trace;
    dispatch::Scheduler scheduler(
        inventory, dispatch::make_policy(policy_name), trace);
    const dispatch::DispatchDecision decision =
        scheduler.submit({"O1", "SKU-A", scenario.order_quantity});
    std::cout << "policy=" << policy_name << " | " << scenario.label
              << " | accepted=" << (decision.accepted ? "yes" : "no")
              << " station=" << decision.station_id
              << " | remaining: " << scenario.station_a << "="
              << inventory.station(scenario.station_a)->stock << " "
              << scenario.station_b << "="
              << inventory.station(scenario.station_b)->stock << "\n";
}

}  // namespace

int main() {
    std::cout << "=== scenario A: S1=3, S2=5, order O1 qty=1 ===\n";
    const Scenario a{"S1=3, S2=5, qty=1", "S1", 3, "S2", 5, 1};
    run(a, "priority");
    run(a, "stock");

    std::cout << "\n=== scenario B: S1=4, S2=4, order O1 qty=1 (tie) ===\n";
    const Scenario b{"S1=4, S2=4, qty=1", "S1", 4, "S2", 4, 1};
    run(b, "priority");
    run(b, "stock");

    std::cout << "\n=== scenario C: S1=2, S2=6, order O1 qty=2 ===\n";
    const Scenario c{"S1=2, S2=6, qty=2", "S1", 2, "S2", 6, 2};
    run(c, "priority");
    run(c, "stock");
    return 0;
}
