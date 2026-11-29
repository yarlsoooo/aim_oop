#include "audit/trace.hpp"
#include "dispatch/policy.hpp"
#include "dispatch/scheduler.hpp"
#include "warehouse/domain.hpp"

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace warehouse_dispatch {
namespace {

warehouse::Inventory make_initial_inventory() {
    warehouse::Inventory inventory;
    inventory.add_station("S1", 3);
    inventory.add_station("S2", 2);
    return inventory;
}

std::vector<std::string> split_fields(const std::string& text) {
    std::istringstream input(text);
    std::vector<std::string> fields;
    std::string field;
    while (input >> field) {
        fields.push_back(field);
    }
    return fields;
}

}  // namespace

// Subscribes to the fixed event script, drives the Q1 core library and
// republishes the core decisions. The node owns no dispatch state of its
// own: inventory, candidate filtering and the state machine live in
// warehouse_core, which compiles the same aim_oop_core sources.
class DispatcherNode final : public rclcpp::Node {
public:
    explicit DispatcherNode(
        std::unique_ptr<dispatch::DispatchPolicy> dispatch_policy)
        : rclcpp::Node("warehouse_dispatcher"),
          inventory_(make_initial_inventory()),
          scheduler_(inventory_, std::move(dispatch_policy), trace_) {
        result_publisher_ = create_publisher<std_msgs::msg::String>(
            "dispatch_results", 10);
        event_subscription_ = create_subscription<std_msgs::msg::String>(
            "warehouse_events", 10,
            [this](const std_msgs::msg::String::SharedPtr message) {
                handle_event(message->data);
            });
    }

private:
    void handle_event(const std::string& text) {
        const std::vector<std::string> fields = split_fields(text);
        if (fields.size() == 4 && fields[0] == "ORDER") {
            handle_order(fields[1], fields[2], fields[3]);
            return;
        }
        if (fields.size() == 2 && fields[0] == "COMPLETE") {
            handle_complete(fields[1]);
            return;
        }
        if (fields.size() == 2 && fields[0] == "WAIT") {
            handle_wait(fields[1]);
            return;
        }
        RCLCPP_WARN(get_logger(), "ignoring malformed warehouse event '%s'",
                    text.c_str());
    }

    void handle_order(const std::string& order_id, const std::string& sku,
                      const std::string& quantity_text) {
        int quantity = 0;
        try {
            std::size_t parsed = 0;
            quantity = std::stoi(quantity_text, &parsed);
            if (parsed != quantity_text.size()) {
                throw std::invalid_argument("trailing characters");
            }
        } catch (const std::exception&) {
            RCLCPP_WARN(get_logger(),
                        "ignoring order '%s' with invalid quantity '%s'",
                        order_id.c_str(), quantity_text.c_str());
            return;
        }
        const warehouse::Order order{order_id, sku, quantity};
        const dispatch::DispatchDecision decision = scheduler_.submit(order);
        if (decision.accepted) {
            publish_result("ACCEPT " + decision.order_id + " " +
                           decision.station_id);
        } else {
            publish_result("REJECT " + decision.order_id);
        }
    }

    void handle_complete(const std::string& order_id) {
        const std::optional<std::string> station_id =
            find_active_station(order_id);
        if (!station_id.has_value()) {
            RCLCPP_WARN(get_logger(), "no busy station holds order '%s'",
                        order_id.c_str());
            return;
        }
        std::string failure_reason;
        if (scheduler_.complete(*station_id, order_id, failure_reason)) {
            publish_result("COMPLETE " + order_id);
        } else {
            RCLCPP_WARN(get_logger(), "cannot complete order '%s': %s",
                        order_id.c_str(), failure_reason.c_str());
        }
    }

    void handle_wait(const std::string& event_id) {
        publish_result("WAITED " + event_id);
        // Let the middleware flush the last result, then end the process so
        // the launch file returns to the shell prompt by itself.
        shutdown_timer_ = create_wall_timer(std::chrono::milliseconds(200),
                                            []() { rclcpp::shutdown(); });
    }

    std::optional<std::string> find_active_station(
        const std::string& order_id) const {
        for (const warehouse::PickStation& station :
             scheduler_.inventory().stations()) {
            const bool busy =
                station.robot_state == warehouse::RobotState::busy;
            if (busy && station.current_order_id == order_id) {
                return station.id;
            }
        }
        return std::nullopt;
    }

    void publish_result(const std::string& text) {
        std_msgs::msg::String message;
        message.data = text;
        result_publisher_->publish(message);
        std::cout << text << std::endl;
    }

    warehouse::Inventory inventory_;
    audit::Trace trace_;
    dispatch::Scheduler scheduler_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr result_publisher_;
    rclcpp::Subscription<std_msgs::msg::String>::SharedPtr event_subscription_;
    rclcpp::TimerBase::SharedPtr shutdown_timer_;
};

}  // namespace warehouse_dispatch

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<warehouse_dispatch::DispatcherNode>(
        dispatch::make_policy("priority"));
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
