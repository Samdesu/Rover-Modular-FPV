#include "include/MicroRosManager.h"

geometry_msgs__msg__Twist MicroRosManager::cmd_vel_msg_;
float MicroRosManager::linear_x = 0.0f;
float MicroRosManager::angular_z = 0.0f;

MicroRosManager::MicroRosManager() : current_state_(WAITING_AGENT) {}

void MicroRosManager::cmdVelCallback(const void * msin) {
    const geometry_msgs__msg__Twist * msg = (const geometry_msgs__msg__Twist *)msin;
    linear_x = msg->linear.x;
    angular_z = msg->angular.z;
}

bool MicroRosManager::begin() {
    set_microros_serial_transports(Serial);

    // Alocação estática dos arrays de mensagens
    gas_msg_.data.capacity = 12;
    gas_msg_.data.size = 12;
    gas_msg_.data.data = (float*) malloc(12 * sizeof(float));

    encoder_msg_.data.capacity = 4;
    encoder_msg_.data.size = 4;
    encoder_msg_.data.data = (int32_t*) malloc(4 * sizeof(int32_t));

    return true;
}

bool MicroRosManager::createEntities() {
    allocator_ = rcl_get_default_allocator();

    if (rclc_support_init(&support_, 0, NULL, &allocator_) != RCL_RET_OK) return false;
    if (rclc_node_init_default(&node_, "esp32_base_controller", "", &support_) != RCL_RET_OK) return false;

    // Publicador: Gases
    if (rclc_publisher_init_default(
        &gas_pub_, &node_,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32MultiArray),
        "/rover/gas_raw") != RCL_RET_OK) return false;

    // Publicador: Encoders
    if (rclc_publisher_init_default(
        &encoder_pub_, &node_,
        ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32MultiArray),
        "/rover/encoders_raw") != RCL_RET_OK) return false;

    // Assinante: Cmd Vel (Controle vindo do Nav2 ou Nó da RPi5)
    if (rclc_subscription_init_default(
        &cmd_vel_sub_, &node_,
        ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist),
        "/cmd_vel") != RCL_RET_OK) return false;

    // Executor configurado para 1 subscriber
    if (rclc_executor_init(&executor_, &support_.context, 1, &allocator_) != RCL_RET_OK) return false;
    if (rclc_executor_add_subscription(&executor_, &cmd_vel_sub_, &cmd_vel_msg_, &cmdVelCallback, ON_NEW_DATA) != RCL_RET_OK) return false;

    return true;
}

void MicroRosManager::destroyEntities() {
    rcl_publisher_fini(&gas_pub_, &node_);
    rcl_publisher_fini(&encoder_pub_, &node_);
    rcl_subscription_fini(&cmd_vel_sub_, &node_);
    rclc_executor_fini(&executor_);
    rcl_node_fini(&node_);
    rclc_support_fini(&support_);
}

void MicroRosManager::update() {
    switch (current_state_) {
        case WAITING_AGENT:
            if (RMW_RET_OK == rmw_uros_ping_agent(50, 1)) current_state_ = AGENT_AVAILABLE;
            break;
        case AGENT_AVAILABLE:
            if (createEntities()) current_state_ = AGENT_CONNECTED;
            else { destroyEntities(); current_state_ = WAITING_AGENT; }
            break;
        case AGENT_CONNECTED:
            if (RMW_RET_OK != rmw_uros_ping_agent(50, 1)) {
                current_state_ = AGENT_DISCONNECTED;
            } else {
                rclc_executor_spin_some(&executor_, RCL_MS_TO_NS(10));
            }
            break;
        case AGENT_DISCONNECTED:
            destroyEntities();
            current_state_ = WAITING_AGENT;
            break;
    }
}

void MicroRosManager::publishSensors(const float gas_data[12], const int32_t encoder_data[4]) {
    if (current_state_ == AGENT_CONNECTED) {
        memcpy(gas_msg_.data.data, gas_data, 12 * sizeof(float));
        memcpy(encoder_msg_.data.data, encoder_data, 4 * sizeof(int32_t));
        rcl_publish(&gas_pub_, &gas_msg_, NULL);
        rcl_publish(&encoder_pub_, &encoder_msg_, NULL);
    }
}