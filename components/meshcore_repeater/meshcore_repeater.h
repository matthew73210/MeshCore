#pragma once

#include <cstdint>

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <helpers/ArduinoHelpers.h>
#include <helpers/SimpleMeshTables.h>
#include "MyMesh.h"

namespace esphome {
namespace meshcore_repeater {

class MeshcoreRepeaterComponent : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override;

  void set_mesh_name(const char *mesh_name) { mesh_name_ = mesh_name; }
  void set_admin_password(const char *admin_password) { admin_password_ = admin_password; }
  void set_lora_frequency(float frequency) { lora_frequency_ = frequency; }
  void set_lora_bandwidth(float bandwidth) { lora_bandwidth_ = bandwidth; }
  void set_lora_spreading_factor(uint8_t spreading_factor) { lora_spreading_factor_ = spreading_factor; }
  void set_lora_coding_rate(uint8_t coding_rate) { lora_coding_rate_ = coding_rate; }
  void set_lora_tx_power(int8_t tx_power) { lora_tx_power_ = tx_power; }
  void set_packet_logging_enabled(bool enabled) { packet_logging_enabled_ = enabled; }
  void set_advertise_on_boot(bool advertise_on_boot) { advertise_on_boot_ = advertise_on_boot; }
  void set_update_interval_ms(uint32_t update_interval_ms) { update_interval_ms_ = update_interval_ms; }
  void set_task_stack_size(uint32_t task_stack_size) { task_stack_size_ = task_stack_size; }
  void set_task_priority(uint8_t task_priority) { task_priority_ = task_priority; }
  void set_task_delay_ms(uint32_t task_delay_ms) { task_delay_ms_ = task_delay_ms; }

  void set_ready_binary_sensor(binary_sensor::BinarySensor *sensor) { ready_binary_sensor_ = sensor; }
  void set_node_id_text_sensor(text_sensor::TextSensor *sensor) { node_id_text_sensor_ = sensor; }
  void set_node_name_text_sensor(text_sensor::TextSensor *sensor) { node_name_text_sensor_ = sensor; }
  void set_role_text_sensor(text_sensor::TextSensor *sensor) { role_text_sensor_ = sensor; }

  void set_battery_voltage_sensor(sensor::Sensor *sensor) { battery_voltage_sensor_ = sensor; }
  void set_uptime_sensor(sensor::Sensor *sensor) { uptime_sensor_ = sensor; }
  void set_queue_length_sensor(sensor::Sensor *sensor) { queue_length_sensor_ = sensor; }
  void set_noise_floor_sensor(sensor::Sensor *sensor) { noise_floor_sensor_ = sensor; }
  void set_last_rssi_sensor(sensor::Sensor *sensor) { last_rssi_sensor_ = sensor; }
  void set_last_snr_sensor(sensor::Sensor *sensor) { last_snr_sensor_ = sensor; }
  void set_packets_received_sensor(sensor::Sensor *sensor) { packets_received_sensor_ = sensor; }
  void set_packets_sent_sensor(sensor::Sensor *sensor) { packets_sent_sensor_ = sensor; }
  void set_packet_errors_sensor(sensor::Sensor *sensor) { packet_errors_sensor_ = sensor; }
  void set_flood_packets_received_sensor(sensor::Sensor *sensor) { flood_packets_received_sensor_ = sensor; }
  void set_flood_packets_sent_sensor(sensor::Sensor *sensor) { flood_packets_sent_sensor_ = sensor; }
  void set_direct_packets_received_sensor(sensor::Sensor *sensor) { direct_packets_received_sensor_ = sensor; }
  void set_direct_packets_sent_sensor(sensor::Sensor *sensor) { direct_packets_sent_sensor_ = sensor; }
  void set_tx_air_time_sensor(sensor::Sensor *sensor) { tx_air_time_sensor_ = sensor; }
  void set_rx_air_time_sensor(sensor::Sensor *sensor) { rx_air_time_sensor_ = sensor; }
  void set_error_flags_sensor(sensor::Sensor *sensor) { error_flags_sensor_ = sensor; }

  bool is_ready() const { return ready_; }
  bool get_forwarding_enabled();
  void set_forwarding_enabled(bool enabled);
  bool get_packet_logging_enabled() const { return packet_logging_enabled_; }
  void set_runtime_packet_logging_enabled(bool enabled);

 protected:
  static void mesh_task_trampoline_(void *arg);
  void mesh_task_();

  void apply_config_defaults_();
  bool load_or_create_identity_();
  bool take_mesh_mutex_(TickType_t timeout_ticks);
  void publish_static_state_();
  void publish_stats_();

  const char *mesh_name_{"Unit C6L Repeater"};
  const char *admin_password_{"password"};
  float lora_frequency_{915.0f};
  float lora_bandwidth_{62.5f};
  uint8_t lora_spreading_factor_{8};
  uint8_t lora_coding_rate_{5};
  int8_t lora_tx_power_{22};
  bool packet_logging_enabled_{false};
  bool advertise_on_boot_{true};
  uint32_t update_interval_ms_{30000};
  uint32_t task_stack_size_{12288};
  uint8_t task_priority_{5};
  uint32_t task_delay_ms_{2};

  bool ready_{false};
  uint32_t last_publish_ms_{0};
  SemaphoreHandle_t mesh_mutex_{nullptr};
  TaskHandle_t mesh_task_handle_{nullptr};

  StdRNG fast_rng_;
  ArduinoMillis millisecond_clock_;
  SimpleMeshTables tables_;
  MyMesh *mesh_{nullptr};

  binary_sensor::BinarySensor *ready_binary_sensor_{nullptr};
  text_sensor::TextSensor *node_id_text_sensor_{nullptr};
  text_sensor::TextSensor *node_name_text_sensor_{nullptr};
  text_sensor::TextSensor *role_text_sensor_{nullptr};

  sensor::Sensor *battery_voltage_sensor_{nullptr};
  sensor::Sensor *uptime_sensor_{nullptr};
  sensor::Sensor *queue_length_sensor_{nullptr};
  sensor::Sensor *noise_floor_sensor_{nullptr};
  sensor::Sensor *last_rssi_sensor_{nullptr};
  sensor::Sensor *last_snr_sensor_{nullptr};
  sensor::Sensor *packets_received_sensor_{nullptr};
  sensor::Sensor *packets_sent_sensor_{nullptr};
  sensor::Sensor *packet_errors_sensor_{nullptr};
  sensor::Sensor *flood_packets_received_sensor_{nullptr};
  sensor::Sensor *flood_packets_sent_sensor_{nullptr};
  sensor::Sensor *direct_packets_received_sensor_{nullptr};
  sensor::Sensor *direct_packets_sent_sensor_{nullptr};
  sensor::Sensor *tx_air_time_sensor_{nullptr};
  sensor::Sensor *rx_air_time_sensor_{nullptr};
  sensor::Sensor *error_flags_sensor_{nullptr};
};

class MeshcoreForwardingSwitch : public switch_::Switch, public Component {
 public:
  void set_parent(MeshcoreRepeaterComponent *parent) { parent_ = parent; }
  void setup() override;

 protected:
  void write_state(bool state) override;
  MeshcoreRepeaterComponent *parent_{nullptr};
};

class MeshcorePacketLoggingSwitch : public switch_::Switch, public Component {
 public:
  void set_parent(MeshcoreRepeaterComponent *parent) { parent_ = parent; }
  void setup() override;

 protected:
  void write_state(bool state) override;
  MeshcoreRepeaterComponent *parent_{nullptr};
};

}  // namespace meshcore_repeater
}  // namespace esphome
