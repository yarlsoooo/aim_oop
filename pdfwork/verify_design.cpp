// Scratch harness used to re-check the boundary records quoted in DESIGN.md.
// The real src/debug/main.cpp is included so the shipped LegacyDispatcher logic
// is exercised; only main() is renamed.
#define main q4_debug_task_main
#include "../src/debug/main.cpp"
#undef main

#include <iostream>

namespace {

std::string state(const debug::LegacyDispatcher& d, const std::string& id) {
    return id + "=" + std::to_string(d.stock(id)) + "/" +
           (d.busy(id) ? "busy" : "idle");
}

void report(const char* label, bool accepted, const std::string& station,
            const std::string& reason, const debug::LegacyDispatcher& d) {
    std::cout << label << " accepted=" << (accepted ? "yes" : "no")
              << " station=" << (station.empty() ? "-" : station)
              << " reason=" << reason << " | " << state(d, "S1") << " "
              << state(d, "S2") << "\n";
}

}  // namespace

int main() {
    {
        debug::LegacyDispatcher d({{"S1", 3}, {"S2", 5}});
        const auto r = d.submit("O2", 6);
        report("case1_insufficient", r.accepted, r.station_id, r.reason, d);
    }
    {
        debug::LegacyDispatcher d({{"S1", 3}, {"S2", 5}});
        const auto r = d.submit("O1", 3);
        report("case2_exact", r.accepted, r.station_id, r.reason, d);
        d.complete(r.station_id);
        std::cout << "case2_after_complete " << state(d, "S1") << " "
                  << state(d, "S2") << "\n";
    }
    {
        debug::LegacyDispatcher d({{"S1", 1}, {"S2", 5}});
        const auto first = d.submit("O1", 1);
        report("case3_first", first.accepted, first.station_id, first.reason, d);
        const auto second = d.submit("O2", 1);
        report("case3_skip_busy", second.accepted, second.station_id,
               second.reason, d);
    }
    {
        debug::LegacyDispatcher d({{"S1", 3}, {"S2", 5}});
        const auto zero = d.submit("O5", 0);
        report("case4_zero", zero.accepted, zero.station_id, zero.reason, d);
        const auto negative = d.submit("O6", -1);
        report("case4_negative", negative.accepted, negative.station_id,
               negative.reason, d);
    }
    {
        debug::LegacyDispatcher d({{"S1", 1}, {"S2", 1}});
        const auto rejected = d.submit("O7", 2);
        report("case5_reject", rejected.accepted, rejected.station_id,
               rejected.reason, d);
        const auto retry = d.submit("O8", 1);
        report("case5_retry", retry.accepted, retry.station_id, retry.reason, d);
    }
    return 0;
}
