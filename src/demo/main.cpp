#include "app/contracts.hpp"
#include "audit/trace.hpp"
#include "dispatch/policy.hpp"
#include "dispatch/scheduler.hpp"
#include "warehouse/domain.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// The demo entry point belongs to the app layer: it drives the core library
// only through public interfaces and owns nothing but console formatting, so
// all of its non-main code lives in the app namespace.
namespace app {
namespace {

std::string describe(const warehouse::PickStation& station) {
    const std::string state =
        station.robot_state == warehouse::RobotState::busy ? "busy" : "idle";
    const std::string order =
        station.current_order_id.empty() ? "-" : station.current_order_id;
    return station.id + "(" + std::to_string(station.stock) + ", " + state +
           ", " + order + ")";
}

void print_state(const warehouse::Inventory& inventory) {
    const std::vector<warehouse::PickStation> stations = inventory.stations();
    for (std::size_t index = 0; index < stations.size(); ++index) {
        std::cout << (index == 0 ? "" : " ") << describe(stations[index]);
    }
    std::cout << '\n';
}

void print_decision(const dispatch::DispatchDecision& decision) {
    if (decision.accepted) {
        std::cout << "  -> DISPATCH " << decision.order_id << " "
                  << decision.station_id << '\n';
        return;
    }
    std::cout << "  -> REJECT " << decision.order_id << " (" << decision.reason
              << ")\n";
}

}  // namespace
}  // namespace app

int main() {
    std::cout << app::version << '\n';
    std::cout << "Q1 core demo: priority policy, S1=3, S2=2\n";

    warehouse::Inventory inventory;
    inventory.add_station("S1", 3);
    inventory.add_station("S2", 2);
    audit::Trace trace;
    dispatch::Scheduler scheduler(
        inventory, dispatch::make_policy("priority"), trace);

    bool consistent = true;

    const std::vector<warehouse::Order> orders = {
        {"O1", "SKU-A", 1},
        {"O2", "SKU-A", 1},
        {"O3", "SKU-A", 2},
    };
    for (const warehouse::Order& order : orders) {
        std::cout << "ORDER " << order.id << " " << order.sku << " "
                  << order.quantity << '\n';
        const dispatch::DispatchDecision decision = scheduler.submit(order);
        app::print_decision(decision);
        if (order.id == "O1") {
            consistent = consistent && decision.accepted &&
                         decision.station_id == "S1";
        } else if (order.id == "O2") {
            consistent = consistent && decision.accepted &&
                         decision.station_id == "S2";
        } else {
            consistent = consistent && !decision.accepted;
        }
        app::print_state(inventory);
    }

    std::cout << "COMPLETE O1\n";
    std::string failure_reason;
    const bool completed = scheduler.complete("S1", "O1", failure_reason);
    consistent = consistent && completed && failure_reason.empty();
    if (!completed) {
        std::cout << "  -> completion failed: " << failure_reason << '\n';
    }
    app::print_state(inventory);

    std::cout << "ORDER O4 SKU-A 3\n";
    const dispatch::DispatchDecision last = scheduler.submit({"O4", "SKU-A", 3});
    app::print_decision(last);
    consistent = consistent && !last.accepted;
    app::print_state(inventory);

    std::cout << "trace (" << trace.events().size() << " events)\n";
    for (const audit::TraceEvent& event : trace.events()) {
        std::cout << "  " << event.text << '\n';
    }

    consistent = consistent && trace.events().size() == 3;
    if (!consistent) {
        std::cout << "core demo FAILED: state transitions deviated from the "
                     "specification\n";
        return 1;
    }
    std::cout << "core demo OK\n";
    return 0;
}
