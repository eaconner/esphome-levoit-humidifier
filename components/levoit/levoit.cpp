#include "levoit.h"
#include "esphome/components/network/util.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/util.h"
#include "esphome.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit";

void Levoit::setup() {
  ESP_LOGI(TAG, "Setting up Levoit %s", device_model_ == LevoitDeviceModel::A451S ? "OasisMist 450S" : "Unknown");

  rx_queue_ = xQueueCreate(256, sizeof(uint8_t));
  if (rx_queue_ == NULL) {
      ESP_LOGE(TAG, "Failed to create rx queue");
      return;
  }

  tx_queue_ = xQueueCreate(8, sizeof(LevoitCommand));
  if (tx_queue_ == NULL) {
      ESP_LOGE(TAG, "Failed to create tx queue");
      return;
  }

  stateChangeMutex_ = xSemaphoreCreateMutex();
  if (stateChangeMutex_ == NULL) {
      ESP_LOGE(TAG, "Failed to create stateChangeMutex");
      return;
  }

  xTaskCreatePinnedToCore(
      [](void *param) { static_cast<Levoit *>(param)->rx_queue_task_(); },
      "RxQueueTask", 2048, this, 4, NULL, tskNO_AFFINITY);


  xTaskCreatePinnedToCore(
      [](void *param) { static_cast<Levoit *>(param)->process_tx_queue_task_(); },
      "TxQueueTask", 4096, this, 3, &procTxQueueTaskHandle_, tskNO_AFFINITY);

  xTaskCreatePinnedToCore(
      [](void *param) { static_cast<Levoit *>(param)->process_rx_queue_task_(); },
      "ProcRxQueueTask", 4096, this, 2, NULL, tskNO_AFFINITY);

  xTaskCreatePinnedToCore(
      [](void *param) { static_cast<Levoit *>(param)->maint_task_(); },
      "MaintTask", 4096, this, 1, &maintTaskHandle_, tskNO_AFFINITY);
}

void Levoit::maint_task_() {
  uint32_t lastStatusPollTime = 0;

  while (true) {
    // wait with timeout for notification
    while (ulTaskNotifyTake(pdFALSE, pdMS_TO_TICKS(1000)) > 0) {
      if (xSemaphoreTake(stateChangeMutex_, portMAX_DELAY) == pdTRUE) {
        command_sync_();
        xSemaphoreGive(stateChangeMutex_);
      }
    }
    if (xSemaphoreTake(stateChangeMutex_, portMAX_DELAY) == pdTRUE) {
      uint32_t previousState = current_state_;

      bool wifiConnected = wifi::global_wifi_component->is_connected();
      // ESPHome makes some "preprocessor symbols" available during compilation time and the compiler can access and use those vars to make decisions.
      // In this case, define haConnected depending on whether the API or MQTT is being used.
      #if defined(USE_API)
         // If the API component is present, that will be used to define the haConnected variable.
         bool haConnected = wifiConnected && esphome::api::global_api_server != nullptr && api::global_api_server->is_connected();
      #elif defined(USE_MQTT)
         // If the API component is not present, and the MQTT component is present, the MQTT component will be used to define the haConnected variable.
         bool haConnected = wifiConnected && esphome::mqtt::global_mqtt_client && esphome::mqtt::global_mqtt_client->is_connected();
      #else
         // And this catches the edge case of having neither the API or MQTT component.
         bool haConnected = false;
      #endif
      bool wifiSolid = wifiConnected && haConnected;
      bool wifiFlash = wifiConnected && !haConnected;
      bool wifiOff = !wifiConnected && !haConnected;

      set_bit_(current_state_, wifiConnected, LevoitState::WIFI_CONNECTED);
      set_bit_(current_state_, haConnected, LevoitState::HA_CONNECTED);
      set_bit_(current_state_, wifiSolid, LevoitState::WIFI_LIGHT_SOLID);
      set_bit_(current_state_, wifiFlash, LevoitState::WIFI_LIGHT_FLASH);
      set_bit_(current_state_, wifiOff, LevoitState::WIFI_LIGHT_OFF);


      if (previousState != current_state_) {
        ESP_LOGV(TAG, "State Changed from %lu to %lu", previousState, current_state_);

        uint32_t wifiLights =
          static_cast<uint32_t>(LevoitState::WIFI_LIGHT_SOLID) |
          static_cast<uint32_t>(LevoitState::WIFI_LIGHT_FLASH) |
          static_cast<uint32_t>(LevoitState::WIFI_LIGHT_OFF);

        // check if lights need to be changed
        if ((previousState & wifiLights) != (current_state_ & wifiLights)) {
          if (wifiConnected || haConnected) {
            if (haConnected) {
              // send solid
              send_command_(LevoitCommand {
                .payloadType = LevoitPayloadType::SET_WIFI_STATUS_LED,
                .packetType = LevoitPacketType::SEND_MESSAGE,
                .payload = {0x00, 0x01, 0x7D, 0x00, 0x7D, 0x00, 0x00},
                .payload_len = 7
              });
            } else {
              // Blink
              send_command_(LevoitCommand {
                .payloadType = LevoitPayloadType::SET_WIFI_STATUS_LED,
                .packetType = LevoitPacketType::SEND_MESSAGE,
                .payload = {0x00, 0x02, 0xF4, 0x01, 0xF4, 0x01, 0x00},
                .payload_len = 7
              });
            }
          } else {
            // Off
            send_command_(LevoitCommand {
              .payloadType = LevoitPayloadType::SET_WIFI_STATUS_LED,
              .packetType = LevoitPacketType::SEND_MESSAGE,
              .payload = {0x00, 0x00, 0xF4, 0x01, 0xF4, 0x01, 0x00},
              .payload_len = 7
            });
          }
        }
      }

      uint32_t removeBits = current_state_ & req_on_state_;
      if (removeBits)
        req_on_state_ &= ~removeBits;

      removeBits = ~current_state_ & req_off_state_;
      if (removeBits)
          req_off_state_ &= ~removeBits;

      xSemaphoreGive(stateChangeMutex_);
    }
    if ( lastStatusPollTime == 0 ||
       (this->status_poll_seconds > 0 && (xTaskGetTickCount() - lastStatusPollTime) >= pdMS_TO_TICKS(this->status_poll_seconds * 1000))) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::STATUS_REQUEST,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00},
        .payload_len = 1
      });
      lastStatusPollTime = xTaskGetTickCount();
    }
  }
}

void Levoit::command_sync_() {
  if (req_on_state_ || req_off_state_) {
    // switches
    if (req_on_state_ & static_cast<uint32_t>(LevoitState::POWER) || req_off_state_ & static_cast<uint32_t>(LevoitState::POWER)) {
      bool commandState = req_on_state_ & static_cast<uint32_t>(LevoitState::POWER);
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_POWER_STATE,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, commandState},
        .payload_len = 2
      });
    }

    if (req_on_state_ & static_cast<uint32_t>(LevoitState::DISPLAY) || req_off_state_ & static_cast<uint32_t>(LevoitState::DISPLAY)) {
        bool commandState = req_on_state_ & static_cast<uint32_t>(LevoitState::DISPLAY);
        send_command_(LevoitCommand {
          .payloadType = LevoitPayloadType::SET_DISPLAY_STATE,
          .packetType = LevoitPacketType::SEND_MESSAGE,
          .payload = {0x00, commandState ? (uint8_t) 0x64 : (uint8_t) 0x00},
          .payload_len = 2
        });
    }

    if (req_on_state_ & static_cast<uint32_t>(LevoitState::AUTO_OFF) || req_off_state_ & static_cast<uint32_t>(LevoitState::AUTO_OFF)) {
      bool commandState = req_on_state_ & static_cast<uint32_t>(LevoitState::AUTO_OFF);
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_AUTO_OFF,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, commandState},
        .payload_len = 2
      });
    }

    // RGB Light
    if (req_on_state_ & static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON) || req_off_state_ & static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON)) {
      bool commandState = req_on_state_ & static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON);
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_RGB_LIGHT,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, commandState ? (uint8_t) 0x01 : (uint8_t) 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        .payload_len = 7
      });
    }

    // Mist Level
    if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_1)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x01},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_2)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x02},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_3)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x03},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_4)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x04},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_5)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x05},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_6)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x06},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_7)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x07},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_8)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x08},
        .payload_len = 4
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::MIST_LEVEL_9)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_MIST_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x01, 0x09},
        .payload_len = 4
      });
    }

    // Warm Level
    if (req_on_state_ & static_cast<uint32_t>(LevoitState::WARM_LEVEL_0)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_WARM_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        .payload_len = 6
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::WARM_LEVEL_1)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_WARM_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x01, 0x00, 0x00, 0x00, 0x00},
        .payload_len = 6
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::WARM_LEVEL_2)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_WARM_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x02, 0x00, 0x00, 0x00, 0x00},
        .payload_len = 6
      });
    } else if (req_on_state_ & static_cast<uint32_t>(LevoitState::WARM_LEVEL_3)) {
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_WARM_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x03, 0x00, 0x00, 0x00, 0x00},
        .payload_len = 6
      });
    }

    // Target Humidity
    if (req_on_state_ & static_cast<uint32_t>(LevoitState::TARGET_HUMIDITY_CHANGE)) {
      // Use the stored target humidity value
      uint8_t humidity = this->target_humidity;
      send_command_(LevoitCommand {
        .payloadType = LevoitPayloadType::SET_HUMIDITY_LEVEL,
        .packetType = LevoitPacketType::SEND_MESSAGE,
        .payload = {0x00, 0x00, humidity},
        .payload_len = 3
      });
      // Clear the change flag after sending the command
      current_state_ &= ~static_cast<uint32_t>(LevoitState::TARGET_HUMIDITY_CHANGE);
    }

    if (req_off_state_ & static_cast<uint32_t>(LevoitState::TANK_INSTALLED))
      current_state_ &= ~static_cast<uint32_t>(LevoitState::TANK_INSTALLED);

    if (req_off_state_ & static_cast<uint32_t>(LevoitState::WATER_LEVEL))
      current_state_ &= ~static_cast<uint32_t>(LevoitState::WATER_LEVEL);

  }
}

void Levoit::rx_queue_task_() {
  uint8_t c;
  while (true) {
    while (this->available()) {
      this->read_byte(&c);
      if (xQueueSend(rx_queue_, &c, pdMS_TO_TICKS(10)) != pdTRUE) {
        ESP_LOGW(TAG, "Failed to send data to rx queue.");
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void Levoit::process_rx_queue_task_() {
  uint8_t c;
  while (xQueueReceive(rx_queue_, &c, portMAX_DELAY) == pdPASS) {
    this->rx_message_.push_back(c);
    if (!this->validate_message_()) {
      this->rx_message_.clear();
    } else {
      this->last_rx_char_timestamp_ = millis();
    }
  }
}

void Levoit::dump_config() {
    ESP_LOGCONFIG(TAG, "Levoit!");
    ESP_LOGCONFIG(TAG, "  Command Delay: %lu ms", this->command_delay_);
    ESP_LOGCONFIG(TAG, "  Command Timeout: %lu ms", this->command_timeout_);
    ESP_LOGCONFIG(TAG, "  Status Poll Seconds: %lu s", this->status_poll_seconds);
}

bool Levoit::validate_message_() {
  uint32_t at = this->rx_message_.size() - 1;
  auto *data = &this->rx_message_[0];
  uint8_t new_byte = data[at];

  if (at == 0)
    return new_byte == 0xA5;

  if (at == 1) {
    if (new_byte == 0x52) {
      ESP_LOGE(TAG, "Received error response, ignoring packet");
      if (xSemaphoreTake(stateChangeMutex_, portMAX_DELAY) == pdTRUE) {
        req_off_state_ = 0;
        req_on_state_ = 0;
        xSemaphoreGive(stateChangeMutex_);
      }
      return false;
    }
    return (new_byte == 0x12) || (new_byte == 0x22) || (new_byte == 0x02);
  }

  uint8_t sequenceNumber = data[2];
  if (at == 2)
    return true;

  uint8_t payloadLength = data[3];
  if (at == 3) {
    return true;
  }

  if (at == 4)
    return (new_byte == 0x00);

  uint8_t payloadChecksum = data[5];
  if (at == 5) {
    return true;
  }

  if (at - 5 < payloadLength) {
    return true;
  }

  uint8_t calc_checksum = 255;
  for (uint8_t i = 0; i < 6 + payloadLength; i++) {
    if (i != 5) {
      calc_checksum -= data[i];
    }
  }

  if (payloadChecksum != calc_checksum) {
    ESP_LOGE(TAG, "Received invalid message checksum, ignoring packet");
    return false;
  }

  // valid message
  const uint8_t *message_data = data + 6;

  LevoitPayloadType payloadType =
    (LevoitPayloadType) (message_data[2] | (message_data[1] << 8) | (message_data[0] << 16) | (0x00 << 24));

  uint8_t *payload_data = data + 9;

  // If it's not a 1-byte ACK response, handle the payload.
  if (data[1] != 0x12 || payloadLength - 3 != 1) {
    this->handle_payload_(payloadType, payload_data, payloadLength - 3);
  } else if (data[1] == 0x12) {
    ESP_LOGV(TAG, "Received ACK (%06lx)", (unsigned long) payloadType);
  }

  // acknowledge packet if required
  if (data[1] == 0x22) {
    LevoitCommand acknowledgeResponse = {
        .payloadType = payloadType, .packetType = LevoitPacketType::ACK_MESSAGE, .payload = {0x00},.payload_len = 1};
    this->send_raw_command(acknowledgeResponse);
  } else if (data[1] == 0x12) {
    // notify wait for ACK
    xTaskNotifyGive(procTxQueueTaskHandle_);
  }

  this->sequenceNumber_ = sequenceNumber + 1;

  // return false to reset rx buffer
  return false;
}

void Levoit::handle_payload_(LevoitPayloadType type, uint8_t *payload, size_t len) {
  LevoitPayloadType payloadType = static_cast<LevoitPayloadType>(get_model_specific_payload_type(type));

  ESP_LOGV(TAG, "Received command (%06lx): %s", (uint32_t) payloadType, format_hex_pretty(payload, len).c_str());

  if (payloadType == static_cast<LevoitPayloadType>(get_model_specific_payload_type(LevoitPayloadType::STATUS_REQUEST))
        || payloadType == static_cast<LevoitPayloadType>(get_model_specific_payload_type(LevoitPayloadType::AUTO_STATUS))) {
    if (xSemaphoreTake(stateChangeMutex_, portMAX_DELAY) == pdTRUE) {
      uint32_t previousState = current_state_;

      // Parse humidifier status frame
      // Byte layout (from decoder.html):
      // 10-13: Firmware version
      // 14: Power (0x01 = ON, 0x00 = OFF)
      // 15: Water tank (0x01 = INSTALLED, 0x00 = REMOVED)
      // 16: Display config
      // 17: Auto stop status
      // 18: Water level (0x01 = EMPTY, 0x00 = NOT EMPTY)
      // 19: Target humidity (%)
      // 20: Current humidity (%)
      // 21: Current temperature (°C)
      // 22: Mode
      // 23: Current mist level (1-9)
      // 24: Warm level (0-3)
      // 25: Other exceptions
      // 26: RGB light switch
      // 27: RGB light mode
      // 28-30: RGB color

      bool power = payload[5] == 0x01;  // payload[5] = frame byte 14
      bool tank_installed = payload[6] == 0x01;  // payload[6] = frame byte 15
      bool water_level_ok = payload[9] == 0x00;  // payload[9] = frame byte 18 (0x00 = NOT EMPTY)

      uint8_t new_target_humidity = payload[10];  // payload[10] = frame byte 19
      uint8_t new_current_humidity = payload[11];  // payload[11] = frame byte 20
      uint8_t new_temperature = payload[12];  // payload[12] = frame byte 21

      uint8_t mist_level = payload[14];  // payload[14] = frame byte 23
      uint8_t warm_level = payload[15];  // payload[15] = frame byte 24

      bool rgb_light_on = payload[17] == 0x01;  // payload[17] = frame byte 26

      // Extract RGB color from payload[19-21] (frame bytes 28-30)
      uint8_t new_rgb_color[3] = {payload[19], payload[20], payload[21]};

      // Set binary state bits
      set_bit_(current_state_, power, LevoitState::POWER);
      set_bit_(current_state_, tank_installed, LevoitState::TANK_INSTALLED);
      set_bit_(current_state_, water_level_ok, LevoitState::WATER_LEVEL);
      set_bit_(current_state_, rgb_light_on, LevoitState::RGB_LIGHT_ON);

      // Set one-hot level bits for mist level (1-9)
      uint32_t mist_level_bits = 0;
      switch (mist_level) {
        case 1: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_1); break;
        case 2: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_2); break;
        case 3: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_3); break;
        case 4: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_4); break;
        case 5: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_5); break;
        case 6: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_6); break;
        case 7: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_7); break;
        case 8: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_8); break;
        case 9: mist_level_bits = static_cast<uint32_t>(LevoitState::MIST_LEVEL_9); break;
      }
      // Clear all mist level bits and set the new one
      current_state_ &= ~(static_cast<uint32_t>(LevoitState::MIST_LEVEL_1) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_2) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_3) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_4) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_5) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_6) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_7) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_8) |
                          static_cast<uint32_t>(LevoitState::MIST_LEVEL_9));
      current_state_ |= mist_level_bits;

      // Set one-hot level bits for warm level (0-3)
      uint32_t warm_level_bits = 0;
      switch (warm_level) {
        case 0: warm_level_bits = static_cast<uint32_t>(LevoitState::WARM_LEVEL_0); break;
        case 1: warm_level_bits = static_cast<uint32_t>(LevoitState::WARM_LEVEL_1); break;
        case 2: warm_level_bits = static_cast<uint32_t>(LevoitState::WARM_LEVEL_2); break;
        case 3: warm_level_bits = static_cast<uint32_t>(LevoitState::WARM_LEVEL_3); break;
      }
      // Clear all warm level bits and set the new one
      current_state_ &= ~(static_cast<uint32_t>(LevoitState::WARM_LEVEL_0) |
                          static_cast<uint32_t>(LevoitState::WARM_LEVEL_1) |
                          static_cast<uint32_t>(LevoitState::WARM_LEVEL_2) |
                          static_cast<uint32_t>(LevoitState::WARM_LEVEL_3));
      current_state_ |= warm_level_bits;

      // Check if analog values changed and set change flags
      bool target_humidity_changed = (new_target_humidity != this->target_humidity);
      bool current_humidity_changed = (new_current_humidity != this->current_humidity);
      bool temperature_changed = (new_temperature != this->temperature);

      // Store analog values
      this->target_humidity = new_target_humidity;
      this->current_humidity = new_current_humidity;
      this->temperature = new_temperature;

      // Set change flag bits
      set_bit_(current_state_, target_humidity_changed, LevoitState::TARGET_HUMIDITY_CHANGE);
      set_bit_(current_state_, current_humidity_changed, LevoitState::CURRENT_HUMIDITY_CHANGE);
      set_bit_(current_state_, temperature_changed, LevoitState::TEMPERATURE_CHANGE);

      // Store RGB color
      this->rgb_color[0] = new_rgb_color[0];
      this->rgb_color[1] = new_rgb_color[1];
      this->rgb_color[2] = new_rgb_color[2];

      if (previousState != current_state_) {
        ESP_LOGV(TAG, "State Changed from %lu to %lu", previousState, current_state_);

        // Run through listeners
        for (auto &listener : this->state_listeners_) {
          uint32_t currentBits = (current_state_ & listener.mask);
          if ((previousState & listener.mask) != currentBits) {
            listener.func(currentBits);
          }
        }
        ESP_LOGV(TAG,
         "Current State: %lu, Requested On: %lu, Request Off: %lu",
         (unsigned long) current_state_,
         (unsigned long) req_on_state_,
         (unsigned long) req_off_state_);
      }
      xSemaphoreGive(stateChangeMutex_);
      xTaskNotifyGive(maintTaskHandle_);
    }
  }
}

/// @brief Request state changes for the device
/// @param onMask Bits to turn on
/// @param offMask Bits to turn off
/// @param acquireMutex Set to false ONLY if caller already holds stateChangeMutex_
void Levoit::set_request_state(uint32_t onMask, uint32_t offMask, bool acquireMutex) {
  bool gotMutex = false;
  if (acquireMutex) {
    if (xSemaphoreTake(stateChangeMutex_, portMAX_DELAY) != pdTRUE) {
      ESP_LOGE(TAG, "Failed to take stateChangeMutex_");
      return;
    }
    gotMutex = true;
  }

  if ((onMask & offMask) != 0) {
    ESP_LOGE(TAG, "set_request_state - tried to set same bit on and off");
    if (gotMutex)
      xSemaphoreGive(stateChangeMutex_);
    return;
  }

  // Filter out bits in onMask that are already on in current_state_
  onMask &= ~current_state_;
  // Filter out bits in offMask that are already off in current_state_
  offMask &= current_state_;

  if (onMask) {
    req_on_state_ |= onMask;
    req_off_state_ &= ~onMask;
  }
  if (offMask) {
    req_off_state_ |= offMask;
    req_on_state_ &= ~offMask;
  }

  ESP_LOGV(TAG,
         "Current State: %lu, Requested On: %lu, Request Off: %lu",
         (unsigned long) current_state_,
         (unsigned long) req_on_state_,
         (unsigned long) req_off_state_);

  if (gotMutex)
    xSemaphoreGive(stateChangeMutex_);

  xTaskNotifyGive(maintTaskHandle_);
}

void Levoit::set_bit_(uint32_t &state, bool condition, LevoitState bit) {
    if (condition)
        state |= static_cast<uint32_t>(bit);
    else
        state &= ~static_cast<uint32_t>(bit);
}

void Levoit::register_state_listener(uint32_t changeMask, const std::function<void(uint32_t currentBits)> &func) {
  auto listener = LevoitStateListener{
      .mask = changeMask,
      .func = func,
  };
  this->state_listeners_.push_back(listener);
}

void Levoit::process_tx_queue_task_() {
  LevoitCommand command;
  while (xQueueReceive(tx_queue_, &command, portMAX_DELAY) == pdPASS) {
    process_raw_command_(command);
    vTaskDelay(pdMS_TO_TICKS(command_delay_));
  }
}

void Levoit::send_raw_command(LevoitCommand command) {
  if (xQueueSend(tx_queue_, &command, pdMS_TO_TICKS(10)) != pdTRUE) {
    ESP_LOGE(TAG, "Failed to send data to tx queue.");
  }
}

void Levoit::process_raw_command_(LevoitCommand command) {
  if (command.payload_len > MAX_PAYLOAD_SIZE) {
    ESP_LOGE(TAG, "payload_len overflow (%u)", command.payload_len);
    return;
  }

  this->last_command_timestamp_ = millis();

  sequenceNumber_++;

  uint8_t payloadTypeByte1 = ((uint32_t) command.payloadType >> 16) & 0xff;
  uint8_t payloadTypeByte2 = ((uint32_t) command.payloadType >> 8) & 0xff;
  uint8_t payloadTypeByte3 = (uint32_t) command.payloadType & 0xff;

  // Initialize the outgoing packet
  std::vector<uint8_t> rawPacket = {
    0xA5,
    (uint8_t) command.packetType,
    sequenceNumber_,
    (uint8_t) (command.payload_len + 3),
    0x00,
    0x00,
    payloadTypeByte1,
    payloadTypeByte2,
    payloadTypeByte3
  };

  for (uint8_t i = 0; i < command.payload_len; i++)
    rawPacket.push_back(command.payload[i]);

  // Calculate checksum & insert into packet
  uint8_t checksum = 255;
  for (uint8_t i = 0; i < rawPacket.size(); i++) {
    if (i != 5) {
      checksum -= rawPacket[i];
    }
  }
  rawPacket[5] = checksum;

  const char *packetTypeStr = (command.packetType == LevoitPacketType::ACK_MESSAGE)
                                  ? "ACK"
                                  : ((command.packetType == LevoitPacketType::SEND_MESSAGE) ? "CMD" : "UNKNOWN");
  this->write_array(rawPacket);
  ESP_LOGV(TAG, "Sending %s (%06lx): %s", packetTypeStr, (uint32_t) command.payloadType,
           format_hex_pretty(rawPacket.data(), rawPacket.size()).c_str());

  // await ACK, not really needed but helps with pacing commands
  // command will retry if state is not achieved
  if (command.packetType != LevoitPacketType::ACK_MESSAGE && ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(command_timeout_)) == 0) {
    ESP_LOGW(TAG, "Timeout waiting for ACK for command %s (%06lx): %s", packetTypeStr, (unsigned long) command.payloadType,
          format_hex_pretty(rawPacket.data(), rawPacket.size()).c_str());
  }
}

void Levoit::send_command_(const LevoitCommand &command) {
  if (command.payload_len > MAX_PAYLOAD_SIZE) {
    ESP_LOGE(TAG, "payload_len overflow (%u)", command.payload_len);
    return;
  }
  auto modified_command = command;
  modified_command.payloadType = static_cast<LevoitPayloadType>(get_model_specific_payload_type(command.payloadType));
  if (xQueueSend(tx_queue_, &modified_command, pdMS_TO_TICKS(10)) != pdTRUE) {
    ESP_LOGE(TAG, "Failed to send data to tx queue.");
  }
}

void Levoit::set_command_delay(int delay) {
  command_delay_ = delay;
}

void Levoit::set_command_timeout(int timeout) {
  command_timeout_ = timeout;
}

void Levoit::set_status_poll_seconds(int interval) {
  status_poll_seconds = interval;
}

void Levoit::set_device_model(std::string model) {
  if (model == "lhu-a451s") {
    device_model_ = LevoitDeviceModel::A451S;
  } else {
    ESP_LOGW(TAG, "Unknown device model: %s", model.c_str());
  }
}

uint32_t Levoit::get_model_specific_payload_type(LevoitPayloadType type) {
  auto model_itr = MODEL_SPECIFIC_PAYLOAD_TYPES.find(device_model_);
  if (model_itr != MODEL_SPECIFIC_PAYLOAD_TYPES.end()) {
    auto payload_itr = model_itr->second.find(type);
    if (payload_itr != model_itr->second.end()) {
      return payload_itr->second;
    }
  }
  // If no override is found, return the default payload
  return static_cast<uint32_t>(type);
}

void Levoit::send_rgb_light_command(uint8_t r, uint8_t g, uint8_t b) {
  ESP_LOGV(TAG, "Setting RGB light: r=%d, g=%d, b=%d", r, g, b);

  // Send RGB light command
  // Payload format: {0x00, 0x01, r, g, b, 0x00, 0x00}
  // 0x00 = command prefix
  // 0x01 = light on
  // r, g, b = RGB values (0-255)
  // 0x00, 0x00 = unknown (possibly mode or reserved)

  send_command_(LevoitCommand {
    .payloadType = LevoitPayloadType::SET_RGB_LIGHT,
    .packetType = LevoitPacketType::SEND_MESSAGE,
    .payload = {0x00, 0x01, r, g, b, 0x00, 0x00},
    .payload_len = 7
  });
}

}  // namespace levoit
}  // namespace esphome