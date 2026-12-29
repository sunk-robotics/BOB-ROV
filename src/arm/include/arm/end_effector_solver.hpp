#pragma once

#include <Eigen/Dense>

#include "arm/kinematic_chain.hpp"

namespace arm
{
  /// Solves for linear tool velocity using damped least squares.
  /// Locks outward motion at or beyond a joint limit and scales the result to the speed cap.
  /// @param chain Serial chain and configured joint angle limits.
  /// @param joint_radians Finite current angles in radians, one per joint in chain order.
  /// @param tool_velocity Finite linear tool velocity in metres per second in the base frame.
  /// @param damping Positive damping value for the least-squares solve.
  /// @param maximum_joint_speed Positive cap on joint speed in radians per second.
  /// @return Joint velocities in radians per second in chain order.
  [[nodiscard]] inline Eigen::VectorXd solve_joint_velocities(
      const KinematicChain& chain,
      const Eigen::VectorXd& joint_radians,
      const Eigen::Vector3d& tool_velocity,
      double damping,
      double maximum_joint_speed
  )
  {
    Eigen::Matrix3Xd jacobian = chain.pose(joint_radians).jacobian;
    Eigen::VectorXd velocities = Eigen::VectorXd::Zero(joint_radians.size());

    // Each pass may lock joints that would push past a limit, then solves again without them.
    for (Eigen::Index pass = 0; pass <= joint_radians.size(); ++pass) {
      const Eigen::Matrix3d damped = jacobian * jacobian.transpose()
                                     + damping * damping * Eigen::Matrix3d::Identity();
      velocities = jacobian.transpose() * damped.ldlt().solve(tool_velocity);

      bool locked_another_joint = false;
      for (Eigen::Index index = 0; index < velocities.size(); ++index) {
        const auto& joint = chain.joints()[static_cast<std::size_t>(index)];
        const bool past_maximum =
            joint_radians[index] >= joint.maximum_radians && velocities[index] > 0.0;
        const bool past_minimum =
            joint_radians[index] <= joint.minimum_radians && velocities[index] < 0.0;
        if (past_maximum || past_minimum) {
          jacobian.col(index).setZero();
          locked_another_joint = true;
        }
      }
      if (!locked_another_joint)
        break;
    }

    // Slow every joint together so that the tool keeps its direction.
    const double fastest = velocities.cwiseAbs().maxCoeff();
    if (fastest > maximum_joint_speed)
      velocities *= maximum_joint_speed / fastest;
    return velocities;
  }
}  // namespace arm
