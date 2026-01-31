#include "mqtt_wrapper.h"
#include "credentials.h"
#include <mqtt_client.h>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include <string.h>
#include <stdio.h>

#if CLOUD_PROVIDER == CLOUD_PROVIDER_AZURE
#include "azure_sas_token.h"
#endif

static const char *TAG = "MqttClient";

// MQTT client handle
static esp_mqtt_client_handle_t mqtt_client = NULL;
static const char* publish_topic = NULL;
static bool is_connected = false;

// Embedded certificates
#if CLOUD_PROVIDER == CLOUD_PROVIDER_AWS
extern const uint8_t aws_root_ca_pem_start[] asm("_binary_aws_root_ca_pem_start");
extern const uint8_t device_cert_pem_start[] asm("_binary_device_cert_pem_start");
extern const uint8_t device_key_pem_start[] asm("_binary_device_key_pem_start");
#elif CLOUD_PROVIDER == CLOUD_PROVIDER_AZURE
extern const uint8_t azure_root_ca_pem_start[] asm("_binary_azure_root_ca_pem_start");
#endif

/**
 * MQTT Event Handler
 */
static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT Connected!");
            is_connected = true;
            esp_mqtt_client_subscribe(mqtt_client, publish_topic, 0);
            ESP_LOGI(TAG, "Subscribed to topic: %s", publish_topic);
            break;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT Disconnected");
            is_connected = false;
            break;

        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGI(TAG, "MQTT Subscribed, msg_id=%d", event->msg_id);
            break;

        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "MQTT Published, msg_id=%d", event->msg_id);
            break;

        case MQTT_EVENT_DATA:
            ESP_LOGI(TAG, "MQTT Data received:");
            ESP_LOGI(TAG, "  Topic: %.*s", event->topic_len, event->topic);
            ESP_LOGI(TAG, "  Data: %.*s", event->data_len, event->data);
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "MQTT Error!");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "  Last errno: %d", event->error_handle->esp_transport_sock_errno);
            }
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
                ESP_LOGE(TAG, "  Connection refused");
            }
            break;

        default:
            ESP_LOGD(TAG, "MQTT Event: %d", event->event_id);
            break;
    }
}

void mqtt_client_init(const char* broker_uri, const char* topic)
{
    ESP_LOGI(TAG, "Initializing MQTT client...");
    ESP_LOGI(TAG, "  Broker: %s", broker_uri);
    ESP_LOGI(TAG, "  Topic: %s", topic);

    publish_topic = topic;

    esp_mqtt_client_config_t mqtt_cfg = {};

    mqtt_cfg.broker.address.hostname = broker_uri;
    mqtt_cfg.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
    mqtt_cfg.broker.address.port = 8883;
    mqtt_cfg.broker.verification.skip_cert_common_name_check = false;
    mqtt_cfg.network.timeout_ms = 10000;
    mqtt_cfg.network.refresh_connection_after_ms = 60000;
    mqtt_cfg.session.keepalive = 60;
    mqtt_cfg.session.disable_clean_session = false;

#if CLOUD_PROVIDER == CLOUD_PROVIDER_AWS
    ESP_LOGI(TAG, "Cloud provider: AWS IoT Core");

    mqtt_cfg.broker.verification.certificate = (const char*)aws_root_ca_pem_start;
    mqtt_cfg.credentials.authentication.certificate = (const char*)device_cert_pem_start;
    mqtt_cfg.credentials.authentication.key = (const char*)device_key_pem_start;
    mqtt_cfg.credentials.client_id = "ESP32-SensorIoT";

#elif CLOUD_PROVIDER == CLOUD_PROVIDER_AZURE
    ESP_LOGI(TAG, "Cloud provider: Azure IoT Hub");

    mqtt_cfg.broker.verification.certificate = (const char*)azure_root_ca_pem_start;
    mqtt_cfg.credentials.client_id = AZURE_DEVICE_ID;

    // Azure IoT Hub MQTT username format
    static char azure_username[256];
    snprintf(azure_username, sizeof(azure_username),
             "%s/%s/?api-version=2021-04-12",
             AZURE_IOT_HUB_HOST, AZURE_DEVICE_ID);
    mqtt_cfg.credentials.username = azure_username;

    // Generate SAS token for password (valid for 1 hour)
    static char sas_token[512];
    if (azure_sas_token_generate(AZURE_IOT_HUB_HOST, AZURE_DEVICE_ID,
                                  AZURE_DEVICE_KEY, 3600,
                                  sas_token, sizeof(sas_token)) == 0) {
        mqtt_cfg.credentials.authentication.password = sas_token;
    } else {
        ESP_LOGE(TAG, "Failed to generate SAS token!");
        return;
    }
#endif

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client!");
        return;
    }

    esp_mqtt_client_register_event(mqtt_client,
                                   (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID,
                                   mqtt_event_handler,
                                   NULL);

    esp_mqtt_client_start(mqtt_client);
    ESP_LOGI(TAG, "MQTT client started");
}

bool mqtt_client_publish_sensor_data(const SensorData& data)
{
    if (!is_connected) {
        ESP_LOGW(TAG, "MQTT not connected, cannot publish");
        return false;
    }

    char payload[128];
    snprintf(payload, sizeof(payload),
             "{\"temperature\":%.1f,\"humidity\":%.1f,\"timestamp\":%lu}",
             data.temperature,
             data.humidity,
             (unsigned long)(esp_timer_get_time() / 1000));

    int msg_id = esp_mqtt_client_publish(mqtt_client,
                                         publish_topic,
                                         payload,
                                         0,
                                         1,
                                         0);

    if (msg_id >= 0) {
        ESP_LOGI(TAG, "Published: %s", payload);
        return true;
    } else {
        ESP_LOGE(TAG, "Publish failed!");
        return false;
    }
}

bool mqtt_client_is_connected(void)
{
    return is_connected;
}
