#include "warehouse/domain.hpp"

#include <cctype>
#include <stdexcept>
#include <utility>

namespace warehouse {
namespace {

bool is_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

bool has_no_edge_whitespace(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    return !is_space(text.front()) && !is_space(text.back());
}

PickStation make_station(const std::string& station_id, int stock) {
    PickStation station;
    station.id = station_id;
    station.stock = stock;
    station.robot_state = RobotState::idle;
    station.current_order_id.clear();
    return station;
}

}  // namespace

void Inventory::add_station(const std::string& station_id, int stock) {
    if (!has_no_edge_whitespace(station_id)) {
        throw std::invalid_argument("station id must be non-empty without edge "
                                    "whitespace: '" + station_id + "'");
    }
    if (stock < 0) {
        throw std::invalid_argument("station '" + station_id +
                                   "' stock must be non-negative");
    }
    if (stations_.find(station_id) != stations_.end()) {
        throw std::invalid_argument("station '" + station_id +
                                   "' is already registered");
    }
    stations_.emplace(station_id, make_station(station_id, stock));
}

std::optional<PickStation> Inventory::station(
    const std::string& station_id) const {
    const auto found = stations_.find(station_id);
    if (found == stations_.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::vector<PickStation> Inventory::stations() const {
    std::vector<PickStation> result;
    result.reserve(stations_.size());
    for (const auto& entry : stations_) {
        result.push_back(entry.second);
    }
    return result;
}

std::vector<PickStation> Inventory::available_for(const Order& order) const {
    std::vector<PickStation> candidates;
    if (order.quantity <= 0) {
        return candidates;
    }
    for (const auto& entry : stations_) {
        const PickStation& candidate = entry.second;
        const bool idle = candidate.robot_state == RobotState::idle;
        if (idle && candidate.stock >= order.quantity) {
            candidates.push_back(candidate);
        }
    }
    return candidates;
}

bool Inventory::reserve(const Order& order, const std::string& station_id) {
    if (order.quantity <= 0 || !has_no_edge_whitespace(order.id)) {
        return false;
    }
    const auto found = stations_.find(station_id);
    if (found == stations_.end()) {
        return false;
    }
    PickStation& target = found->second;
    if (target.robot_state != RobotState::idle) {
        return false;
    }
    if (target.stock < order.quantity) {
        return false;
    }
    target.stock -= order.quantity;
    target.robot_state = RobotState::busy;
    target.current_order_id = order.id;
    return true;
}

bool Inventory::finish(const std::string& station_id,
                       const std::string& order_id) {
    const auto found = stations_.find(station_id);
    if (found == stations_.end()) {
        return false;
    }
    PickStation& target = found->second;
    if (target.robot_state != RobotState::busy) {
        return false;
    }
    if (target.current_order_id != order_id) {
        return false;
    }
    target.robot_state = RobotState::idle;
    target.current_order_id.clear();
    return true;
}

}  // namespace warehouse
