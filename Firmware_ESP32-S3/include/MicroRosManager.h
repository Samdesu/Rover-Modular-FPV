/*#ifndef MICRO_ROS_MANAGER_H
#define MICRO_ROS_MANAGER_H

#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <std_msgs/msg/float32_multi_array.h>
#include <std_msgs/msg/int32_multi_array.h>
#include <geometry_msgs/msg/twist.h>

class MicroRosManager {
public:
    enum State { WAITING_AGENT, AGENT_AVAILABLE, AGENT_CONNECTED, AGENT_DISCONNECTED };

    MicroRosManager();
    bool begin();
    void update();
    void publishSensors(const float gas_data[12], const int32_t encoder_data[4]);
    State getState() const { return current_state_; }
    
    // Armazena comando vindo do ROS2
    static float linear_x;
    static float angular_z;

private:
    State current_state_;
    rcl_node_t node_;
    rclc_support_t support_;
    rcl_allocator_t allocator_;
    rclc_executor_t executor_;

    rcl_publisher_t gas_pub_;
    rcl_publisher_t encoder_pub_;
    rcl_subscription_t cmd_vel_sub_;

    std_msgs__msg__Float32MultiArray gas_msg_;
    std_msgs__msg__Int32MultiArray encoder_msg_;
    static geometry_msgs__msg__Twist cmd_vel_msg_;

    static void cmdVelCallback(const void * msin);
    bool createEntities();
    void destroyEntities();
};

#endif*/