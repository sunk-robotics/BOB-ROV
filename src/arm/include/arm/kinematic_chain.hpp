#pragma once

#include <Eigen/Geometry>
#include <optional>
#include <utility>
#include <vector>

namespace arm
{
  struct RevoluteJoint
  {
    Eigen::Vector3d origin_from_previous_metres;
    Eigen::Vector3d axis;  // in the joint's own frame at zero angle
    double minimum_radians;
    double maximum_radians;
  };

  /// Serial chain of revolute joints in an x-forward, y-left, z-up base frame.
  class KinematicChain
  {
   public:
    struct Pose
    {
      Eigen::Vector3d tool_position;  ///< Tool position in metres in the arm base frame.
      /// Tool velocity produced by one radian per second at each joint.
      Eigen::Matrix3Xd jacobian;
    };

    /// Creates a chain and normalizes each joint axis.
    /// @param joints Nonempty sequence of joints in base-to-tip order.
    /// @param tool_offset_metres Finite offset from the last joint in its local frame.
    /// @return The chain or an empty optional if the geometry or joint limits are invalid.
    [[nodiscard]] static std::optional<KinematicChain> create(
        std::vector<RevoluteJoint> joints, const Eigen::Vector3d& tool_offset_metres
    )
    {
      if (joints.empty() || !tool_offset_metres.allFinite())
        return std::nullopt;
      for (auto& joint : joints) {
        if (!joint.origin_from_previous_metres.allFinite() 
            || !joint.axis.allFinite()
            || joint.axis.norm() < 1e-9 
            || !(joint.minimum_radians < joint.maximum_radians)
        ) {
          return std::nullopt;
        }
        joint.axis.normalize();
      }
      return KinematicChain{std::move(joints), tool_offset_metres};
    }

    [[nodiscard]] const std::vector<RevoluteJoint>& joints() const noexcept
    {
      return joints_;
    }

    /// Computes the tool position and translational Jacobian in the arm base frame.
    /// @pre joint_radians contains one finite angle in radians per joint, in chain order.
    /// @return The tool position and one Jacobian column per joint.
    [[nodiscard]] Pose pose(const Eigen::VectorXd& joint_radians) const
    {
      Eigen::Matrix3Xd joint_positions(3, joint_radians.size());
      Eigen::Matrix3Xd joint_axes(3, joint_radians.size());
      Eigen::Isometry3d transform = Eigen::Isometry3d::Identity();

      for (Eigen::Index index = 0; index < joint_radians.size(); ++index) {
        const auto& joint = joints_[static_cast<std::size_t>(index)];
        transform.translate(joint.origin_from_previous_metres);
        joint_positions.col(index) = transform.translation();
        joint_axes.col(index) = transform.linear() * joint.axis;
        transform.rotate(Eigen::AngleAxisd(joint_radians[index], joint.axis));
      }

      Pose result{transform * tool_offset_metres_, Eigen::Matrix3Xd(3, joint_radians.size())};
      for (Eigen::Index index = 0; index < joint_radians.size(); ++index) {
        result.jacobian.col(index) =
            joint_axes.col(index).cross(result.tool_position - joint_positions.col(index));
      }
      return result;
    }

   private:
    KinematicChain(std::vector<RevoluteJoint> joints, const Eigen::Vector3d& tool_offset_metres)
        : joints_(std::move(joints)),
          tool_offset_metres_(tool_offset_metres)
    {}

    std::vector<RevoluteJoint> joints_;
    Eigen::Vector3d tool_offset_metres_;
  };
}  // namespace arm
