import rclpy
from rclpy.node import Node

from interfaces.msg import MotorThrottle


class MotorPublisher(Node):
    def __init__(self):
        super().__init__('motor_publisher')

        self.pub = self.create_publisher(MotorThrottle, '/motor/throttle', 10)

        self.throttle = [0.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
        self.timer = self.create_timer(0.1, self.publish)

    def publish(self):
        msg = MotorThrottle()
        msg.stamp = self.get_clock().now().to_msg()
        msg.throttle = self.throttle
        self.pub.publish(msg)


def main():
    rclpy.init()
    node = MotorPublisher()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
