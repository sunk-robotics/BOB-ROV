from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import LoadComposableNodes
from launch_ros.descriptions import ComposableNode
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    """Load the depth sensor into the hardware component container."""
    container_argument = DeclareLaunchArgument(
        'container',
        default_value='rov_container',
        description='Name of the component container to load into',
    )
    configuration = PathJoinSubstitution(
        [FindPackageShare('bringup'), 'config', 'hardware', 'depth.yaml']
    )
    load_depth = LoadComposableNodes(
        target_container=LaunchConfiguration('container'),
        composable_node_descriptions=[
            ComposableNode(
                package='sensors',
                plugin='sensors::DepthSensorNode',
                name='depth_node',
                parameters=[configuration],
            )
        ],
    )

    return LaunchDescription([container_argument, load_depth])
