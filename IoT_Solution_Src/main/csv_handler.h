/*
 * CSV File Storage Handler
 * Purpose: Simple CSV file write-to-storage functionality for ESP32-S3
 */

#ifndef CSV_HANDLER_H
#define CSV_HANDLER_H

#include "esp_err.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Save CSV file with custom filename
 * 
 * This function saves raw CSV data to SPIFFS storage with a user-specified filename.
 * No processing or parsing is performed - data is written as-is.
 * 
 * @param file_data Pointer to CSV file data buffer (raw data)
 * @param data_size Size of data in bytes
 * @param custom_filename Custom filename (e.g., "sensor_log_001.csv")
 * @return ESP_OK on success, ESP_FAIL or other error code on failure
 * 
 * Example:
 *   const char* csv_content = "Time,Temp\n10:00,25.5\n";
 *   save_csv(csv_content, strlen(csv_content), "my_data.csv");
 */
esp_err_t save_csv(const char* file_data, size_t data_size, const char* custom_filename);

/**
 * @brief Save CSV file with default/original filename
 * 
 * This function saves raw CSV data using the original filename received.
 * If no custom filename is needed, this provides a default naming mechanism.
 * No processing or parsing is performed - data is written as-is.
 * 
 * @param file_data Pointer to CSV file data buffer (raw data)
 * @param data_size Size of data in bytes
 * @param default_filename Original filename from source (e.g., "received_data.csv")
 * @return ESP_OK on success, ESP_FAIL or other error code on failure
 * 
 * Example:
 *   save_csv_default(csv_content, strlen(csv_content), "original_name.csv");
 */
esp_err_t save_csv_default(const char* file_data, size_t data_size, const char* default_filename);

/**
 * @brief Log CSV file header (first 10 lines preview)
 * 
 * Reads and logs only the first 10 lines of a CSV file for quick verification.
 * Designed to be called immediately after file reception for data integrity check.
 * 
 * @param filename CSV filename (e.g., "sensor_log_001.csv")
 * @return ESP_OK on success
 * 
 * Example:
 *   // After saving CSV file
 *   save_csv(data, size, "sensor.csv");
 *   log_csv_header("sensor.csv");  // Preview first 10 lines
 */
esp_err_t log_csv_header(const char* filename);

/**
 * @brief List all CSV files in storage
 * 
 * Lists all files currently stored in the SPIFFS partition.
 * 
 * @return ESP_OK on success
 */
esp_err_t list_all_files(void);

/**
 * @brief Get file size
 * 
 * @param filename CSV filename
 * @param file_size Pointer to store file size in bytes
 * @return ESP_OK on success
 */
esp_err_t get_file_size(const char* filename, size_t* file_size);

#ifdef __cplusplus
}
#endif

#endif // CSV_HANDLER_H
