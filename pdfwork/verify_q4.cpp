// Verification harness for the Q4 boundary records.
// It includes the real src/debug/main.cpp implementation (renaming its main)
// so the checks run against the shipped LegacyDispatcher, not a copy.
#define main q4_debug_task_main
#include "../src/debug/main.cpp"
#undef main

#include <iostream>
#include <string>

namespace {

void print_heading(const char* title) {
    std::cout << "\n=== " << title << " ===\n";
}

}  // namespace

int main() {
    print_heading("Case 1: insufficient stock");
    {
        debug::LegacyDispatcher dispatcher({{"S1", 3}, {"S2", 5}});
        const auto o1 = dispatcher.submit("O1", 2);
        std::cout << "input      : S1=3, S2=5, idle; submit O1 qty=2\n";
        std::cout << "expected   : accepted at S1, S1 stock=1 busy, S2 unchanged\n";
        std::cout << "actual     : accepted=" << (o1.accepted ? "yes" : "no")
                  << " station=" << o1.station_id
                  << " S1_stock=" << dispatcher.stock("S1")
                  << " S1_busy=" << (dispatcher.busy("S1") ? "yes" : "no")
                  << " S2_stock=" << dispatcher.stock("S2") << "\n";

        const auto o2 = dispatcher.submit("O2", 6);
        std::cout << "input      : submit O2 qty=6 (S1 busy, S2 stock 5)\n";
        std::cout << "expected   : rejected; S2 stock stays 5, S2 stays idle\n";
        std::cout << "actual     : accepted=" << (o2.accepted ? "yes" : "no")
                  << " reason=" << o2.reason
                  << " S2_stock=" << dispatcher.stock("S2")
                  << " S2_busy=" << (dispatcher.busy("S2") ? "yes" : "no")
                  << "\n";
    }

    print_heading("Case 2: stock exactly equals quantity");
    {
        debug::LegacyDispatcher dispatcher({{"S1", 3}, {"S2", 5}});
        const auto o1 = dispatcher.submit("O1", 2);
        dispatcher.complete(o1.station_id);
        const auto o3 = dispatcher.submit("O3", 1);
        std::cout << "input      : S1=3; O1 qty=2 accepted; COMPLETE O1; "
                     "submit O3 qty=1\n";
        std::cout << "expected   : accepted at S1, S1 stock 1 -> 0\n";
        std::cout << "actual     : accepted=" << (o3.accepted ? "yes" : "no")
                  << " station=" << o3.station_id
                  << " S1_stock=" << dispatcher.stock("S1") << "\n";
    }

    print_heading("Case 3: busy station is skipped");
    {
        debug::LegacyDispatcher dispatcher({{"S1", 3}, {"S2", 2}});
        const auto first = dispatcher.submit("O1", 1);
        const auto second = dispatcher.submit("O2", 1);
        std::cout << "input      : S1=3, S2=2; submit O1 qty=1 then O2 qty=1\n";
        std::cout << "expected   : O1 -> S1; S1 busy, so O2 -> S2\n";
        std::cout << "actual     : O1 station=" << first.station_id
                  << " accepted=" << (first.accepted ? "yes" : "no")
                  << "; O2 station=" << second.station_id
                  << " accepted=" << (second.accepted ? "yes" : "no") << "\n";
    }
    return 0;
}
