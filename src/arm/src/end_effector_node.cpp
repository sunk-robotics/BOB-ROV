#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "arm/end_effector_solver.hpp"
#include "geometry_msgs/msg/twist_stamped.hpp"
#include "interfaces/msg/arm_command.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "sensor_msgs/msg/joint_state.hpp"

namespace arm
{
  /// Converts operator targets and joint feedback into position or velocity commands.
  class EndEffectorNode : public rclcpp::Node
  {
    using Clock = std::chrono::steady_clock;
    using ArmTarget = std::variant<std::monostate, Eigen::Vector3d, std::vector<double>>;

   public:
    explicit EndEffectorNode(const rclcpp::NodeOptions& options)
        : Node("end_effector_node", options),
          joint_names_(declare_parameter<std::vector<std::string>>("joint_names")),
          chain_(read_chain()),
          damping_(declare_parameter("damping", 0.05)),
          maximum_joint_speed_(declare_parameter("maximum_joint_speed_radians_per_second", 0.5)),
          timeout_(declare_parameter("timeout_ms", 250))
    {
      if (!(damping_ > 0.0) || !(maximum_joint_speed_ > 0.0))
        throw std::invalid_argument("damping and maximum joint speed must be positive");
      if (timeout_ <= std::chrono::milliseconds::zero())
        throw std::invalid_argument("Arm command timeout must be positive");

      publisher_ = create_publisher<sensor_msgs::msg::JointState>("arm/joint_command", 1);
      operator_subscription_ = create_subscription<interfaces::msg::ArmCommand>(
          "arm/operator_command",
          1,
          [this](const interfaces::msg::ArmCommand& command) { on_operator_command(command); }
      );
      twist_subscription_ = create_subscription<geometry_msgs::msg::TwistStamped>(
          "arm/end_effector_velocity",
          1,
          [this](const geometry_msgs::msg::TwistStamped& message) {
            set_tool_velocity(message.twist.linear);
          }
      );
      joint_state_subscription_ = create_subscription<sensor_msgs::msg::JointState>(
          "arm/joint_states",
          1,
          [this](const sensor_msgs::msg::JointState& message) { on_joint_state(message); }
      );
      timer_ = create_wall_timer(std::chrono::milliseconds(10), [this] { update(); });
    }

   private:
    [[nodiscard]] KinematicChain read_chain()
    {
      const auto origins = declare_parameter<std::vector<double>>("joint_origins_metres");
      const auto axes = declare_parameter<std::vector<double>>("joint_axes");
      const auto minimums = declare_parameter<std::vector<double>>("joint_minimum_radians");
      const auto maximums = declare_parameter<std::vector<double>>("joint_maximum_radians");
      const auto tool_offset = declare_parameter<std::vector<double>>("tool_offset_metres");

      const auto joint_count = joint_names_.size();
      if (origins.size() != 3 * joint_count || axes.size() != 3 * joint_count
          || minimums.size() != joint_count || maximums.size() != joint_count
          || tool_offset.size() != 3)
        throw std::invalid_argument("Arm geometry arrays do not match joint_names");

      std::vector<RevoluteJoint> joints;
      for (std::size_t index = 0; index < joint_count; ++index) {
        joints.push_back(
            {Eigen::Vector3d(&origins[3 * index]),
             Eigen::Vector3d(&axes[3 * index]),
             minimums[index],
             maximums[index]}
        );
      }
      auto chain =
          KinematicChain::create(std::move(joints), Eigen::Vector3d(tool_offset.data()));
      if (!chain)
        throw std::invalid_argument("Invalid arm geometry or joint limits");
      return *chain;
    }

    void set_tool_velocity(const geometry_msgs::msg::Vector3& linear)
    {
      const Eigen::Vector3d velocity(linear.x, linear.y, linear.z);
      if (!velocity.allFinite()) {
        target_ = std::monostate{};
        return;
      }
      target_ = velocity;
      target_received_at_ = Clock::now();
    }

    void on_operator_command(const interfaces::msg::ArmCommand& command)
    {
      using Command = interfaces::msg::ArmCommand;
      if (command.mode == Command::TOOL_VELOCITY) {
        set_tool_velocity(command.tool_velocity);
        return;
      }
      if (command.mode != Command::JOINT_POSITIONS
          || command.joint_positions.size() != joint_names_.size()
          || !std::ranges::all_of(
              command.joint_positions,
              [](double radians) { return std::isfinite(radians); }
          ))
      {
        target_ = std::monostate{};
        return;
      }

      auto positions = command.joint_positions;
      for (std::size_t joint_index = 0; joint_index < positions.size(); ++joint_index) {
        const auto& joint = chain_.joints()[joint_index];
        positions[joint_index] =
            std::clamp(positions[joint_index], joint.minimum_radians, joint.maximum_radians);
      }
      target_ = std::move(positions);
      target_received_at_ = Clock::now();
    }

    /// Accepts a state only if it reports every configured joint.
    void on_joint_state(const sensor_msgs::msg::JointState& message)
    {
      Eigen::VectorXd radians(static_cast<Eigen::Index>(joint_names_.size()));
      for (std::size_t joint_index = 0; joint_index < joint_names_.size(); ++joint_index) {
        const auto name = std::ranges::find(message.name, joint_names_[joint_index]);
        const auto position_index = static_cast<std::size_t>(name - message.name.begin());
        if (name == message.name.end() || position_index >= message.position.size()
            || !std::isfinite(message.position[position_index]))
          return;
        radians[static_cast<Eigen::Index>(joint_index)] = message.position[position_index];
      }
      joint_radians_ = radians;
      joint_state_received_at_ = Clock::now();
    }

    void update()
    {
      if (joint_radians_.size() == 0 && target_received_at_ == Clock::time_point{})
        return;

      const auto current_time = Clock::now();
      if (current_time - target_received_at_ > timeout_)
        target_ = std::monostate{};

      sensor_msgs::msg::JointState command;
      command.header.stamp = now();
      command.name = joint_names_;
      // An actuator receives either a position target or a velocity target. Zero velocity stops it.
      if (const auto* positions = std::get_if<std::vector<double>>(&target_)) {
        command.position = *positions;
      } else if (
          const auto* velocity = std::get_if<Eigen::Vector3d>(&target_);
          velocity && joint_radians_.size() != 0
          && current_time - joint_state_received_at_ <= timeout_
      )
      {
        const auto joint_velocities = solve_joint_velocities(
            chain_,
            joint_radians_,
            *velocity,
            damping_,
            maximum_joint_speed_
        );
        command.velocity.assign(
            joint_velocities.data(),
            joint_velocities.data() + joint_velocities.size()
        );
      } else {
        command.velocity.assign(joint_names_.size(), 0.0);
      }
      publisher_->publish(command);
    }

    const std::vector<std::string> joint_names_;
    const KinematicChain chain_;
    const double damping_;
    const double maximum_joint_speed_;
    const std::chrono::milliseconds timeout_;

    ArmTarget target_;
    Eigen::VectorXd joint_radians_;
    Clock::time_point target_received_at_{};
    Clock::time_point joint_state_received_at_{};

    rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr publisher_;
    rclcpp::Subscription<interfaces::msg::ArmCommand>::SharedPtr operator_subscription_;
    rclcpp::Subscription<geometry_msgs::msg::TwistStamped>::SharedPtr twist_subscription_;
    rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr joint_state_subscription_;
    rclcpp::TimerBase::SharedPtr timer_;
  };
}  // namespace arm

RCLCPP_COMPONENTS_REGISTER_NODE(arm::EndEffectorNode);
