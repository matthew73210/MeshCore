from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, sensor, switch, text_sensor
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL

AUTO_LOAD = ["binary_sensor", "sensor", "switch", "text_sensor"]
DEPENDENCIES = ["esp32"]

meshcore_repeater_ns = cg.esphome_ns.namespace("meshcore_repeater")
MeshcoreRepeaterComponent = meshcore_repeater_ns.class_(
    "MeshcoreRepeaterComponent", cg.Component
)
MeshcoreForwardingSwitch = meshcore_repeater_ns.class_(
    "MeshcoreForwardingSwitch", switch.Switch, cg.Component
)
MeshcorePacketLoggingSwitch = meshcore_repeater_ns.class_(
    "MeshcorePacketLoggingSwitch", switch.Switch, cg.Component
)

CONF_ADVERTISE_ON_BOOT = "advertise_on_boot"
CONF_ADMIN_PASSWORD = "admin_password"
CONF_BANDWIDTH = "bandwidth"
CONF_BATTERY_VOLTAGE = "battery_voltage"
CONF_CODING_RATE = "coding_rate"
CONF_DIRECT_PACKETS_RECEIVED = "direct_packets_received"
CONF_DIRECT_PACKETS_SENT = "direct_packets_sent"
CONF_ERROR_FLAGS = "error_flags"
CONF_FLOOD_PACKETS_RECEIVED = "flood_packets_received"
CONF_FLOOD_PACKETS_SENT = "flood_packets_sent"
CONF_FORWARDING = "forwarding"
CONF_FREQUENCY = "frequency"
CONF_LAST_RSSI = "last_rssi"
CONF_LAST_SNR = "last_snr"
CONF_MAX_NEIGHBOURS = "max_neighbours"
CONF_MESH_DEBUG = "mesh_debug"
CONF_MESH_NAME = "mesh_name"
CONF_NODE_ID = "node_id"
CONF_NODE_NAME = "node_name"
CONF_NOISE_FLOOR = "noise_floor"
CONF_PACKET_ERRORS = "packet_errors"
CONF_PACKET_LOGGING = "packet_logging"
CONF_PACKET_LOGGING_SWITCH = "packet_logging_switch"
CONF_PACKETS_RECEIVED = "packets_received"
CONF_PACKETS_SENT = "packets_sent"
CONF_QUEUE_LENGTH = "queue_length"
CONF_READY = "ready"
CONF_ROLE = "role"
CONF_RX_AIR_TIME = "rx_air_time"
CONF_SPREADING_FACTOR = "spreading_factor"
CONF_TASK_DELAY = "task_delay"
CONF_TASK_PRIORITY = "task_priority"
CONF_TASK_STACK_SIZE = "task_stack_size"
CONF_TX_AIR_TIME = "tx_air_time"
CONF_TX_POWER = "tx_power"
CONF_UPTIME = "uptime"


def _component_dir():
    return Path(__file__).resolve().parent


def _repo_root():
    return _component_dir().parent.parent


def _add_include(path):
    cg.add_build_flag(f"-I{path}")


def _add_define(name, value=None):
    if value is None:
        cg.add_build_flag(f"-D{name}")
    else:
        cg.add_build_flag(f"-D{name}={value}")


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MeshcoreRepeaterComponent),
        cv.Optional(CONF_MESH_NAME, default="Unit C6L Repeater"): cv.All(
            cv.string_strict, cv.Length(min=1, max=31)
        ),
        cv.Optional(CONF_ADMIN_PASSWORD, default="password"): cv.All(
            cv.string_strict, cv.Length(min=1, max=15)
        ),
        cv.Optional(CONF_FREQUENCY, default=915.0): cv.float_,
        cv.Optional(CONF_BANDWIDTH, default=62.5): cv.float_,
        cv.Optional(CONF_SPREADING_FACTOR, default=8): cv.int_range(min=5, max=12),
        cv.Optional(CONF_CODING_RATE, default=5): cv.int_range(min=5, max=8),
        cv.Optional(CONF_TX_POWER, default=22): cv.int_range(min=-9, max=30),
        cv.Optional(CONF_MAX_NEIGHBOURS, default=50): cv.int_range(min=0, max=255),
        cv.Optional(CONF_PACKET_LOGGING, default=False): cv.boolean,
        cv.Optional(CONF_MESH_DEBUG, default=False): cv.boolean,
        cv.Optional(CONF_ADVERTISE_ON_BOOT, default=True): cv.boolean,
        cv.Optional(CONF_UPDATE_INTERVAL, default="30s"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_TASK_STACK_SIZE, default=12288): cv.int_range(min=4096, max=32768),
        cv.Optional(CONF_TASK_PRIORITY, default=5): cv.int_range(min=1, max=24),
        cv.Optional(CONF_TASK_DELAY, default="2ms"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_READY): binary_sensor.binary_sensor_schema(
            device_class="connectivity",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_NODE_ID): text_sensor.text_sensor_schema(
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_NODE_NAME): text_sensor.text_sensor_schema(
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_ROLE): text_sensor.text_sensor_schema(
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_BATTERY_VOLTAGE): sensor.sensor_schema(
            unit_of_measurement="mV",
            accuracy_decimals=0,
            device_class="voltage",
            state_class="measurement",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_UPTIME): sensor.sensor_schema(
            unit_of_measurement="s",
            accuracy_decimals=0,
            icon="mdi:timer-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_QUEUE_LENGTH): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:tray-full",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_NOISE_FLOOR): sensor.sensor_schema(
            unit_of_measurement="dBm",
            accuracy_decimals=0,
            device_class="signal_strength",
            state_class="measurement",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_LAST_RSSI): sensor.sensor_schema(
            unit_of_measurement="dBm",
            accuracy_decimals=0,
            device_class="signal_strength",
            state_class="measurement",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_LAST_SNR): sensor.sensor_schema(
            unit_of_measurement="dB",
            accuracy_decimals=2,
            state_class="measurement",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_PACKETS_RECEIVED): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:download-network-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_PACKETS_SENT): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:upload-network-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_PACKET_ERRORS): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:alert-circle-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_FLOOD_PACKETS_RECEIVED): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:download-network",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_FLOOD_PACKETS_SENT): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:upload-network",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_DIRECT_PACKETS_RECEIVED): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:download-lock-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_DIRECT_PACKETS_SENT): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:upload-lock-outline",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_TX_AIR_TIME): sensor.sensor_schema(
            unit_of_measurement="s",
            accuracy_decimals=0,
            icon="mdi:radio-tower",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_RX_AIR_TIME): sensor.sensor_schema(
            unit_of_measurement="s",
            accuracy_decimals=0,
            icon="mdi:radio-tower",
            state_class="total_increasing",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_ERROR_FLAGS): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:alert-outline",
            entity_category="diagnostic",
        ),
        cv.Optional(CONF_FORWARDING): switch.switch_schema(
            MeshcoreForwardingSwitch,
            entity_category="config",
            icon="mdi:transit-connection-variant",
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_PACKET_LOGGING_SWITCH): switch.switch_schema(
            MeshcorePacketLoggingSwitch,
            entity_category="config",
            icon="mdi:file-document-outline",
        ).extend(cv.COMPONENT_SCHEMA),
    }
).extend(cv.COMPONENT_SCHEMA)


async def _new_sensor(config, key, var, setter):
    if key in config:
        sens = await sensor.new_sensor(config[key])
        cg.add(getattr(var, setter)(sens))


async def _new_text_sensor(config, key, var, setter):
    if key in config:
        sens = await text_sensor.new_text_sensor(config[key])
        cg.add(getattr(var, setter)(sens))


async def to_code(config):
    root = _repo_root()
    _add_include(root / "src")
    _add_include(root / "src" / "helpers")
    _add_include(root / "examples" / "simple_repeater")
    _add_include(root / "variants" / "m5stack_unit_c6l")
    _add_include(root / "lib" / "ed25519")

    _add_define("NDEBUG")
    _add_define("RADIOLIB_STATIC_ONLY", 1)
    _add_define("RADIOLIB_GODMODE", 1)
    _add_define("ESP32_PLATFORM")
    _add_define("USE_SX1262")
    _add_define("RADIO_CLASS", "CustomSX1262")
    _add_define("WRAPPER_CLASS", "CustomSX1262Wrapper")
    _add_define("P_LORA_TX_LED", 15)
    _add_define("P_LORA_SCLK", 20)
    _add_define("P_LORA_MISO", 22)
    _add_define("P_LORA_MOSI", 21)
    _add_define("P_LORA_NSS", 23)
    _add_define("P_LORA_DIO_1", 7)
    _add_define("P_LORA_BUSY", 19)
    _add_define("P_LORA_RESET", -1)
    _add_define("PIN_BOARD_SDA", 16)
    _add_define("PIN_BOARD_SCL", 17)
    _add_define("SX126X_RXEN", 5)
    _add_define("SX126X_DIO2_AS_RF_SWITCH", "true")
    _add_define("SX126X_DIO3_TCXO_VOLTAGE", 1.8)
    _add_define("SX126X_CURRENT_LIMIT", 140)
    _add_define("SX126X_RX_BOOSTED_GAIN", 1)
    _add_define("DISABLE_WIFI_OTA", 1)
    _add_define("ENV_INCLUDE_GPS", 0)
    _add_define("MAX_NEIGHBOURS", config[CONF_MAX_NEIGHBOURS])
    _add_define("MESH_PACKET_LOGGING", 1 if config[CONF_PACKET_LOGGING] else 0)
    _add_define("MESH_DEBUG", 1 if config[CONF_MESH_DEBUG] else 0)
    _add_define("LORA_FREQ", config[CONF_FREQUENCY])
    _add_define("LORA_BW", config[CONF_BANDWIDTH])
    _add_define("LORA_SF", config[CONF_SPREADING_FACTOR])
    _add_define("LORA_CR", config[CONF_CODING_RATE])
    _add_define("LORA_TX_POWER", config[CONF_TX_POWER])
    for excluded in (
        "CC1101",
        "RF69",
        "SX1231",
        "SI443X",
        "RFM2X",
        "SX128X",
        "AFSK",
        "AX25",
        "HELLSCHREIBER",
        "MORSE",
        "APRS",
        "BELL",
        "RTTY",
        "SSTV",
    ):
        _add_define(f"RADIOLIB_EXCLUDE_{excluded}", 1)

    cg.add_library("jgromes/RadioLib", "^7.6.0")
    cg.add_library("rweather/Crypto", "^0.4.0")
    cg.add_library("adafruit/RTClib", "^2.1.3")
    cg.add_library("melopero/Melopero RV3028", "^1.1.0")
    cg.add_library("electroniccats/CayenneLPP", "1.6.1")

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_mesh_name(config[CONF_MESH_NAME]))
    cg.add(var.set_admin_password(config[CONF_ADMIN_PASSWORD]))
    cg.add(var.set_lora_frequency(config[CONF_FREQUENCY]))
    cg.add(var.set_lora_bandwidth(config[CONF_BANDWIDTH]))
    cg.add(var.set_lora_spreading_factor(config[CONF_SPREADING_FACTOR]))
    cg.add(var.set_lora_coding_rate(config[CONF_CODING_RATE]))
    cg.add(var.set_lora_tx_power(config[CONF_TX_POWER]))
    cg.add(var.set_packet_logging_enabled(config[CONF_PACKET_LOGGING]))
    cg.add(var.set_advertise_on_boot(config[CONF_ADVERTISE_ON_BOOT]))
    cg.add(var.set_update_interval_ms(config[CONF_UPDATE_INTERVAL].total_milliseconds))
    cg.add(var.set_task_stack_size(config[CONF_TASK_STACK_SIZE]))
    cg.add(var.set_task_priority(config[CONF_TASK_PRIORITY]))
    cg.add(var.set_task_delay_ms(config[CONF_TASK_DELAY].total_milliseconds))

    if CONF_READY in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_READY])
        cg.add(var.set_ready_binary_sensor(sens))

    await _new_text_sensor(config, CONF_NODE_ID, var, "set_node_id_text_sensor")
    await _new_text_sensor(config, CONF_NODE_NAME, var, "set_node_name_text_sensor")
    await _new_text_sensor(config, CONF_ROLE, var, "set_role_text_sensor")

    await _new_sensor(config, CONF_BATTERY_VOLTAGE, var, "set_battery_voltage_sensor")
    await _new_sensor(config, CONF_UPTIME, var, "set_uptime_sensor")
    await _new_sensor(config, CONF_QUEUE_LENGTH, var, "set_queue_length_sensor")
    await _new_sensor(config, CONF_NOISE_FLOOR, var, "set_noise_floor_sensor")
    await _new_sensor(config, CONF_LAST_RSSI, var, "set_last_rssi_sensor")
    await _new_sensor(config, CONF_LAST_SNR, var, "set_last_snr_sensor")
    await _new_sensor(config, CONF_PACKETS_RECEIVED, var, "set_packets_received_sensor")
    await _new_sensor(config, CONF_PACKETS_SENT, var, "set_packets_sent_sensor")
    await _new_sensor(config, CONF_PACKET_ERRORS, var, "set_packet_errors_sensor")
    await _new_sensor(config, CONF_FLOOD_PACKETS_RECEIVED, var, "set_flood_packets_received_sensor")
    await _new_sensor(config, CONF_FLOOD_PACKETS_SENT, var, "set_flood_packets_sent_sensor")
    await _new_sensor(config, CONF_DIRECT_PACKETS_RECEIVED, var, "set_direct_packets_received_sensor")
    await _new_sensor(config, CONF_DIRECT_PACKETS_SENT, var, "set_direct_packets_sent_sensor")
    await _new_sensor(config, CONF_TX_AIR_TIME, var, "set_tx_air_time_sensor")
    await _new_sensor(config, CONF_RX_AIR_TIME, var, "set_rx_air_time_sensor")
    await _new_sensor(config, CONF_ERROR_FLAGS, var, "set_error_flags_sensor")

    if CONF_FORWARDING in config:
        sw = await switch.new_switch(config[CONF_FORWARDING])
        await cg.register_component(sw, config[CONF_FORWARDING])
        cg.add(sw.set_parent(var))

    if CONF_PACKET_LOGGING_SWITCH in config:
        sw = await switch.new_switch(config[CONF_PACKET_LOGGING_SWITCH])
        await cg.register_component(sw, config[CONF_PACKET_LOGGING_SWITCH])
        cg.add(sw.set_parent(var))
