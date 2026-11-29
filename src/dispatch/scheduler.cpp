#include "dispatch/scheduler.hpp"

#include <cctype>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dispatch {
namespace {

bool is_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

// The dispatch layer validates the identifiers it dispatches and records. The
// rule is the same one the app layer exposes for input cleaning, but keeping
// it local avoids an upward dependency: dispatch may only depend on warehouse
// and audit, so the core library stays reusable by any entry point.
bool valid_identifier(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    return !is_space(text.front()) && !is_space(text.back());
}

}  // namespace

Scheduler::Scheduler(warehouse::Inventory& inventory,
                     std::unique_ptr<DispatchPolicy> policy,
                     audit::Trace& trace)
    : inventory_(inventory), policy_(std::move(policy)), trace_(trace) {
    if (!policy_) {
        throw std::invalid_argument("dispatch policy cannot be null");
    }
}

DispatchDecision Scheduler::submit(const warehouse::Order& order) {
    DispatchDecision decision;
    decision.accepted = false;
    decision.order_id = order.id;
    decision.station_id.clear();

    if (!valid_identifier(order.id)) {
        decision.reason = "invalid order id";
        return decision;
    }
    if (!valid_identifier(order.sku)) {
        decision.reason = "invalid sku";
        return decision;
    }
    if (order.quantity <= 0) {
        decision.reason = "order quantity must be positive";
        return decision;
    }

    const std::vector<warehouse::PickStation> candidates =
        inventory_.available_for(order);
    if (candidates.empty()) {
        decision.reason = "no eligible station";
        return decision;
    }

    const std::optional<std::string> selected = policy_->select(order, candidates);
    if (!selected.has_value()) {
        decision.reason = "policy selected no station";
        return decision;
    }

    if (!inventory_.reserve(order, *selected)) {
        decision.reason = "station reservation failed";
        return decision;
    }

    decision.accepted = true;
    decision.station_id = *selected;
    decision.reason = "accepted";
    trace_.append("DISPATCH " + order.id + " " + decision.station_id);
    return decision;
}

std::vector<DispatchDecision> Scheduler::submit_all(
    const std::vector<warehouse::Order>& orders) {
    std::vector<DispatchDecision> decisions;
    decisions.reserve(orders.size());
    for (const warehouse::Order& order : orders) {
        decisions.push_back(submit(order));
    }
    return decisions;
}

bool Scheduler::complete(const std::string& station_id,
                         const std::string& order_id,
                         std::string& failure_reason) {
    failure_reason.clear();
    if (!valid_identifier(station_id)) {
        failure_reason = "invalid station id";
        return false;
    }
    if (!valid_identifier(order_id)) {
        failure_reason = "invalid order id";
        return false;
    }
    if (!inventory_.finish(station_id, order_id)) {
        failure_reason =
            "station '" + station_id + "' does not hold order '" + order_id + "'";
        return false;
    }
    trace_.append("COMPLETE " + order_id + " " + station_id);
    return true;
}

const warehouse::Inventory& Scheduler::inventory() const { return inventory_; }

const audit::Trace& Scheduler::trace() const { return trace_; }

}  // namespace dispatch
