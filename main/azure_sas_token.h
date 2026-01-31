#ifndef AZURE_SAS_TOKEN_H
#define AZURE_SAS_TOKEN_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Generate an Azure IoT Hub SAS token for MQTT authentication.
 *
 * @param host      IoT Hub hostname (e.g. "myhub.azure-devices.net")
 * @param device_id Device ID registered in IoT Hub
 * @param key       Base64-encoded shared access key from connection string
 * @param expiry_s  Token lifetime in seconds from now
 * @param out       Output buffer for the SAS token string
 * @param out_len   Size of output buffer
 * @return 0 on success, -1 on failure
 */
int azure_sas_token_generate(const char *host,
                             const char *device_id,
                             const char *key,
                             unsigned long expiry_s,
                             char *out,
                             size_t out_len);

#ifdef __cplusplus
}
#endif

#endif // AZURE_SAS_TOKEN_H
