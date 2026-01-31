#include "azure_sas_token.h"
#include <string.h>
#include <stdio.h>
#include <time.h>
#include "esp_log.h"
#include "esp_sntp.h"
#include "mbedtls/md.h"
#include "mbedtls/base64.h"

static const char *TAG = "AzureSAS";

// URL-encode a string (only the chars Azure SAS needs encoded)
static int url_encode(const char *src, char *dst, size_t dst_len)
{
    size_t pos = 0;
    for (const char *p = src; *p; p++) {
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
            (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
            if (pos + 1 >= dst_len) return -1;
            dst[pos++] = *p;
        } else {
            if (pos + 3 >= dst_len) return -1;
            snprintf(dst + pos, 4, "%%%02X", (unsigned char)*p);
            pos += 3;
        }
    }
    dst[pos] = '\0';
    return 0;
}

int azure_sas_token_generate(const char *host,
                             const char *device_id,
                             const char *key,
                             unsigned long expiry_s,
                             char *out,
                             size_t out_len)
{
    // Get current time (requires SNTP to be synced)
    time_t now = time(NULL);
    if (now < 1000000) {
        ESP_LOGE(TAG, "System time not set, SAS token will have invalid expiry");
    }
    unsigned long expiry = (unsigned long)now + expiry_s;

    // Build resource URI: <host>/devices/<device_id>
    char resource_uri[256];
    snprintf(resource_uri, sizeof(resource_uri), "%s/devices/%s", host, device_id);

    // URL-encode the resource URI
    char encoded_uri[512];
    if (url_encode(resource_uri, encoded_uri, sizeof(encoded_uri)) != 0) {
        ESP_LOGE(TAG, "URL encode failed");
        return -1;
    }

    // Build string to sign: <encoded_uri>\n<expiry>
    char to_sign[600];
    snprintf(to_sign, sizeof(to_sign), "%s\n%lu", encoded_uri, expiry);

    // Decode the base64 key
    unsigned char decoded_key[64];
    size_t decoded_key_len = 0;
    int ret = mbedtls_base64_decode(decoded_key, sizeof(decoded_key),
                                     &decoded_key_len,
                                     (const unsigned char *)key, strlen(key));
    if (ret != 0) {
        ESP_LOGE(TAG, "Base64 decode of device key failed: %d", ret);
        return -1;
    }

    // HMAC-SHA256
    unsigned char hmac[32];
    ret = mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                          decoded_key, decoded_key_len,
                          (const unsigned char *)to_sign, strlen(to_sign),
                          hmac);
    if (ret != 0) {
        ESP_LOGE(TAG, "HMAC-SHA256 failed: %d", ret);
        return -1;
    }

    // Base64-encode the HMAC result
    unsigned char b64_hmac[64];
    size_t b64_hmac_len = 0;
    ret = mbedtls_base64_encode(b64_hmac, sizeof(b64_hmac), &b64_hmac_len,
                                 hmac, sizeof(hmac));
    if (ret != 0) {
        ESP_LOGE(TAG, "Base64 encode of HMAC failed: %d", ret);
        return -1;
    }

    // URL-encode the signature
    char encoded_sig[128];
    if (url_encode((const char *)b64_hmac, encoded_sig, sizeof(encoded_sig)) != 0) {
        ESP_LOGE(TAG, "URL encode of signature failed");
        return -1;
    }

    // Build the SAS token
    int written = snprintf(out, out_len,
                           "SharedAccessSignature sr=%s&sig=%s&se=%lu",
                           encoded_uri, encoded_sig, expiry);
    if (written < 0 || (size_t)written >= out_len) {
        ESP_LOGE(TAG, "SAS token buffer too small");
        return -1;
    }

    ESP_LOGI(TAG, "SAS token generated, expires in %lu seconds", expiry_s);
    return 0;
}
