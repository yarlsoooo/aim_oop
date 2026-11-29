#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <string>

namespace warehouse_dispatch {
namespace {

constexpr std::size_t kEventCount = 6;
using EventScript = std::array<std::string, kEventCount>;

EventScript make_event_script() {
    return EventScript{"ORDER O1 SKU-A 1", "ORDER O2 SKU-A 1",
                       "ORDER O3 SKU-A 2", "COMPLETE O1",
                       "ORDER O4 SKU-A 3", "WAIT 1"};
}

}  // namespace

// Replays the fixed warehouse event script on /warehouse_events with the
// required 300 ms cadence and exits once the script is exhausted. It never
// performs dispatch computation: all decisions are made by the dispatcher
// through the shared core library.
class SimulatorNode final : public rclcpp::Node {
public:
    SimulatorNode()
        : rclcpp::Node("warehouse_simulator"), script_(make_event_script()) {
        event_publisher_ = create_publisher<std_msgs::msg::String>(
            "warehouse_events", 10);
        created_at_ = std::chrono::steady_clock::now();
        timer_ = create_wall_timer(std::chrono::milliseconds(300),
                                   [this]() { tick(); });
    }

private:
    void tick() {
        if (!dispatcher_ready()) {
            return;
        }
        if (next_event_ < script_.size()) {
            std_msgs::msg::String message;
            message.data = script_[next_event_];
            ++next_event_;
            event_publisher_->publish(message);
            return;
        }
        // The script is exhausted; let the final event reach the dispatcher
        // before this process ends.
        timer_->cancel();
        rclcpp::shutdown();
    }

    bool dispatcher_ready() {
        if (dispatcher_seen_) {
            return true;
        }
        const std::chrono::steady_clock::duration waited =
            std::chrono::steady_clock::now() - created_at_;
        if (event_publisher_->get_subscription_count() > 0 ||
            waited >= std::chrono::seconds(5)) {
            dispatcher_seen_ = true;
        }
        return dispatcher_seen_;
    }

    EventScript script_;
    std::size_t next_event_ = 0;
    bool dispatcher_seen_ = false;
    std::chrono::steady_clock::time_point created_at_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr event_publisher_;
    rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace warehouse_dispatch

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<warehouse_dispatch::SimulatorNode>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
