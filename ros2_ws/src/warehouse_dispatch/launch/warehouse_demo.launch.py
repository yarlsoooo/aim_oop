from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    # output_format='{line}' keeps the six result lines free of the launch
    # prefix; the launch service returns on its own once both nodes exit.
    return LaunchDescription([
        Node(package='warehouse_dispatch', executable='dispatcher',
             output='screen', output_format='{line}'),
        Node(package='warehouse_dispatch', executable='simulator',
             output='screen', output_format='{line}'),
    ])
