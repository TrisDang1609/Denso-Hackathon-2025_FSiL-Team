/*
 * SPIFFS Storage Header
 */

#ifndef SPIFFS_STORAGE_H
#define SPIFFS_STORAGE_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize SPIFFS file system
 * 
 * @return ESP_OK on success
 */
esp_err_t init_spiffs(void);

/**
 * @brief Write data to file
 * 
 * @param path File path (e.g., "/storage/myfile.txt")
 * @param data Data to write
 * @return ESP_OK on success
 */
esp_err_t write_file(const char* path, const char* data);

/**
 * @brief Read data from file
 * 
 * @param path File path
 * @param buffer Buffer to store read data
 * @param buffer_size Size of buffer
 * @return ESP_OK on success
 */
esp_err_t read_file(const char* path, char* buffer, size_t buffer_size);

/**
 * @brief Append data to file
 * 
 * @param path File path
 * @param data Data to append
 * @return ESP_OK on success
 */
esp_err_t append_file(const char* path, const char* data);

/**
 * @brief Delete file
 * 
 * @param path File path
 * @return ESP_OK on success
 */
esp_err_t delete_file(const char* path);

/**
 * @brief Check if file exists
 * 
 * @param path File path
 * @return true if file exists, false otherwise
 */
bool file_exists(const char* path);

#ifdef __cplusplus
}
#endif

#endif // SPIFFS_STORAGE_H
