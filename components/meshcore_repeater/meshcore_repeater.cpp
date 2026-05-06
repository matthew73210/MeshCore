#include "meshcore_repeater.h"

#include <Arduino.h>
#include <SPIFFS.h>
#include <algorithm>
#include <cstring>

#include "esphome/core/log.h"

#include <helpers/IdentityStore.h>
#include <target.h>

namespace esphome {
namespace meshcore_repeater {
namespace {

const char *const TAG = "meshcore_repeater";

void copy_cstr(char *dest, size_t dest_size, const char *src) {
  if (dest == nullptr || dest_size == 0) {
    return;
  }
  if (src == nullptr) {
    dest[0] = 0;
    return;
  }
  std::strncpy(dest, src, dest_size - 1);
  dest[dest_size - 1] = 0;
}

void publish_sensor(sensor::Sensor *sensor, float value) {
  if (sensor != nullptr) {
    sensor->publish_state(value);
  }
}

}  // namespace

void MeshcoreRepeaterComponent::setup() {
  ESP_LOGCONFIG(TAG, "Setting up MeshCore repeater");

  mesh_mutex_ = xSemaphoreCreateMutex();
  if (mesh_mutex_ == nullptr) {
    ESP_LOGE(TAG, "Failed to create MeshCore mutex");
    mark_failed();
    return;
  }

  mesh_ = new MyMesh(board, radio_driver, millisecond_clock_, fast_rng_, rtc_clock, tables_);
  apply_config_defaults_();

  board.begin();

  if (!radio_init()) {
    ESP_LOGE(TAG, "Radio init failed");
    if (ready_binary_sensor_ != nullptr) {
      ready_binary_sensor_->publish_state(false);
    }
    mark_failed();
    return;
  }

  fast_rng_.begin(radio_get_rng_seed());

  if (!SPIFFS.begin(true)) {
    ESP_LOGE(TAG, "SPIFFS init failed");
    if (ready_binary_sensor_ != nullptr) {
      ready_binary_sensor_->publish_state(false);
    }
    mark_failed();
    return;
  }
  SPIFFS.mkdir("/identity");

  if (!load_or_create_identity_()) {
    ESP_LOGE(TAG, "MeshCore identity init failed");
    if (ready_binary_sensor_ != nullptr) {
      ready_binary_sensor_->publish_state(false);
    }
    mark_failed();
    return;
  }

  sensors.begin();
  mesh_->begin(&SPIFFS);
  mesh_->setLoggingOn(packet_logging_enabled_);

  if (advertise_on_boot_) {
    mesh_->sendSelfAdvertisement(16000, false);
  }

  ready_ = true;
  publish_static_state_();
  publish_stats_();
  last_publish_ms_ = millis();

  BaseType_t task_created = xTaskCreate(
      mesh_task_trampoline_, "meshcore", task_stack_size_, this, task_priority_, &mesh_task_handle_);
  if (task_created != pdPASS) {
    ESP_LOGE(TAG, "Failed to start MeshCore task");
    ready_ = false;
    if (ready_binary_sensor_ != nullptr) {
      ready_binary_sensor_->publish_state(false);
    }
    mark_failed();
    return;
  }

  ESP_LOGI(TAG, "MeshCore repeater task started");
}

void MeshcoreRepeaterComponent::loop() {
  if (!ready_) {
    return;
  }
  const uint32_t now = millis();
  if ((uint32_t) (now - last_publish_ms_) >= update_interval_ms_) {
    last_publish_ms_ = now;
    publish_stats_();
  }
}

void MeshcoreRepeaterComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "MeshCore Repeater:");
  ESP_LOGCONFIG(TAG, "  Mesh name: %s", mesh_name_);
  ESP_LOGCONFIG(TAG, "  Radio: %.3f MHz, BW %.1f kHz, SF%u, CR 4/%u, TX %d dBm", lora_frequency_,
                lora_bandwidth_, lora_spreading_factor_, lora_coding_rate_, lora_tx_power_);
  ESP_LOGCONFIG(TAG, "  Advertise on boot: %s", advertise_on_boot_ ? "YES" : "NO");
  ESP_LOGCONFIG(TAG, "  Packet logging: %s", packet_logging_enabled_ ? "YES" : "NO");
  ESP_LOGCONFIG(TAG, "  Task: stack=%u priority=%u delay=%ums", task_stack_size_, task_priority_, task_delay_ms_);
}

float MeshcoreRepeaterComponent::get_setup_priority() const { return setup_priority::HARDWARE; }

void MeshcoreRepeaterComponent::mesh_task_trampoline_(void *arg) {
  static_cast<MeshcoreRepeaterComponent *>(arg)->mesh_task_();
}

void MeshcoreRepeaterComponent::mesh_task_() {
  const TickType_t delay_ticks = pdMS_TO_TICKS(std::max<uint32_t>(task_delay_ms_, 1));
  while (true) {
    if (ready_ && mesh_ != nullptr && take_mesh_mutex_(portMAX_DELAY)) {
      mesh_->loop();
      sensors.loop();
      rtc_clock.tick();
      xSemaphoreGive(mesh_mutex_);
    }
    vTaskDelay(delay_ticks);
  }
}

void MeshcoreRepeaterComponent::apply_config_defaults_() {
  if (mesh_ == nullptr) {
    return;
  }
  NodePrefs *prefs = mesh_->getNodePrefs();
  copy_cstr(prefs->node_name, sizeof(prefs->node_name), mesh_name_);
  copy_cstr(prefs->password, sizeof(prefs->password), admin_password_);
  prefs->freq = lora_frequency_;
  prefs->bw = lora_bandwidth_;
  prefs->sf = lora_spreading_factor_;
  prefs->cr = lora_coding_rate_;
  prefs->tx_power_dbm = lora_tx_power_;
  prefs->bridge_enabled = 0;
}

bool MeshcoreRepeaterComponent::load_or_create_identity_() {
  IdentityStore store(SPIFFS, "/identity");
  store.begin();
  if (store.load("_main", mesh_->self_id)) {
    char node_id[PUB_KEY_SIZE * 2 + 1];
    mesh::Utils::toHex(node_id, mesh_->self_id.pub_key, PUB_KEY_SIZE);
    ESP_LOGI(TAG, "Repeater ID: %s", node_id);
    return true;
  }

  ESP_LOGI(TAG, "Generating new MeshCore identity");
  mesh_->self_id = radio_new_identity();
  int count = 0;
  while (count < 10 && (mesh_->self_id.pub_key[0] == 0x00 || mesh_->self_id.pub_key[0] == 0xFF)) {
    mesh_->self_id = radio_new_identity();
    count++;
  }

  if (!store.save("_main", mesh_->self_id)) {
    return false;
  }

  char node_id[PUB_KEY_SIZE * 2 + 1];
  mesh::Utils::toHex(node_id, mesh_->self_id.pub_key, PUB_KEY_SIZE);
  ESP_LOGI(TAG, "Repeater ID: %s", node_id);
  return true;
}

bool MeshcoreRepeaterComponent::take_mesh_mutex_(TickType_t timeout_ticks) {
  if (mesh_mutex_ == nullptr) {
    return true;
  }
  return xSemaphoreTake(mesh_mutex_, timeout_ticks) == pdTRUE;
}

void MeshcoreRepeaterComponent::publish_static_state_() {
  if (ready_binary_sensor_ != nullptr) {
    ready_binary_sensor_->publish_state(ready_);
  }
  if (role_text_sensor_ != nullptr && mesh_ != nullptr) {
    role_text_sensor_->publish_state(mesh_->getRole());
  }
}

void MeshcoreRepeaterComponent::publish_stats_() {
  if (mesh_ == nullptr) {
    if (ready_binary_sensor_ != nullptr) {
      ready_binary_sensor_->publish_state(false);
    }
    return;
  }

  RepeaterStats stats{};
  char node_id[PUB_KEY_SIZE * 2 + 1] = {};
  char node_name[32] = {};

  if (!take_mesh_mutex_(pdMS_TO_TICKS(50))) {
    return;
  }
  mesh_->getStats(stats);
  mesh::Utils::toHex(node_id, mesh_->self_id.pub_key, PUB_KEY_SIZE);
  copy_cstr(node_name, sizeof(node_name), mesh_->getNodeName());
  xSemaphoreGive(mesh_mutex_);

  if (ready_binary_sensor_ != nullptr) {
    ready_binary_sensor_->publish_state(ready_);
  }
  if (node_id_text_sensor_ != nullptr) {
    node_id_text_sensor_->publish_state(node_id);
  }
  if (node_name_text_sensor_ != nullptr) {
    node_name_text_sensor_->publish_state(node_name);
  }
  if (role_text_sensor_ != nullptr) {
    role_text_sensor_->publish_state(mesh_->getRole());
  }

  publish_sensor(battery_voltage_sensor_, stats.batt_milli_volts);
  publish_sensor(uptime_sensor_, stats.total_up_time_secs);
  publish_sensor(queue_length_sensor_, stats.curr_tx_queue_len);
  publish_sensor(noise_floor_sensor_, stats.noise_floor);
  publish_sensor(last_rssi_sensor_, stats.last_rssi);
  publish_sensor(last_snr_sensor_, stats.last_snr / 4.0f);
  publish_sensor(packets_received_sensor_, stats.n_packets_recv);
  publish_sensor(packets_sent_sensor_, stats.n_packets_sent);
  publish_sensor(packet_errors_sensor_, stats.n_recv_errors);
  publish_sensor(flood_packets_received_sensor_, stats.n_recv_flood);
  publish_sensor(flood_packets_sent_sensor_, stats.n_sent_flood);
  publish_sensor(direct_packets_received_sensor_, stats.n_recv_direct);
  publish_sensor(direct_packets_sent_sensor_, stats.n_sent_direct);
  publish_sensor(tx_air_time_sensor_, stats.total_air_time_secs);
  publish_sensor(rx_air_time_sensor_, stats.total_rx_air_time_secs);
  publish_sensor(error_flags_sensor_, stats.err_events);
}

bool MeshcoreRepeaterComponent::get_forwarding_enabled() {
  if (mesh_ == nullptr) {
    return true;
  }
  bool enabled = true;
  if (take_mesh_mutex_(pdMS_TO_TICKS(50))) {
    enabled = mesh_->getNodePrefs()->disable_fwd == 0;
    xSemaphoreGive(mesh_mutex_);
  }
  return enabled;
}

void MeshcoreRepeaterComponent::set_forwarding_enabled(bool enabled) {
  if (mesh_ == nullptr) {
    return;
  }
  if (take_mesh_mutex_(pdMS_TO_TICKS(1000))) {
    mesh_->getNodePrefs()->disable_fwd = enabled ? 0 : 1;
    mesh_->savePrefs();
    xSemaphoreGive(mesh_mutex_);
  }
}

void MeshcoreRepeaterComponent::set_runtime_packet_logging_enabled(bool enabled) {
  packet_logging_enabled_ = enabled;
  if (mesh_ == nullptr) {
    return;
  }
  if (take_mesh_mutex_(pdMS_TO_TICKS(1000))) {
    mesh_->setLoggingOn(enabled);
    xSemaphoreGive(mesh_mutex_);
  }
}

void MeshcoreForwardingSwitch::setup() {
  if (parent_ != nullptr) {
    publish_state(parent_->get_forwarding_enabled());
  }
}

void MeshcoreForwardingSwitch::write_state(bool state) {
  if (parent_ == nullptr) {
    publish_state(false);
    return;
  }
  parent_->set_forwarding_enabled(state);
  publish_state(parent_->get_forwarding_enabled());
}

void MeshcorePacketLoggingSwitch::setup() {
  if (parent_ != nullptr) {
    publish_state(parent_->get_packet_logging_enabled());
  }
}

void MeshcorePacketLoggingSwitch::write_state(bool state) {
  if (parent_ == nullptr) {
    publish_state(false);
    return;
  }
  parent_->set_runtime_packet_logging_enabled(state);
  publish_state(parent_->get_packet_logging_enabled());
}

}  // namespace meshcore_repeater
}  // namespace esphome
