/*
 * CSV File Storage Implementation
 * Purpose: Simple write-only CSV storage for ESP32-S3
 */

#include "csv_handler.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>

static const char *TAG = "CSV_STORAGE";

// Storage base path from SPIFFS
#define STORAGE_BASE_PATH "/storage"

esp_err_t save_csv(const char* file_data, size_t data_size, const char* custom_filename)
{
    // Validate input parameters
    if (file_data == NULL || custom_filename == NULL || data_size == 0) {
        ESP_LOGE(TAG, "Invalid parameters: file_data=%p, filename=%p, size=%d", 
                 file_data, custom_filename, data_size);
        return ESP_ERR_INVALID_ARG;
    }

    // Construct full file path
    char filepath[280];  // Increased buffer size
    snprintf(filepath, sizeof(filepath), "%s/%s", STORAGE_BASE_PATH, custom_filename);

    ESP_LOGI(TAG, "Saving CSV to: %s (size: %d bytes)", filepath, data_size);

    // Open file for writing (overwrites if exists)
    FILE* f = fopen(filepath, "w");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for writing: %s", filepath);
        return ESP_FAIL;
    }

    // Write raw data to file (no processing, no parsing)
    size_t written = fwrite(file_data, 1, data_size, f);
    fclose(f);

    // Verify write operation
    if (written != data_size) {
        ESP_LOGE(TAG, "Write error: wrote %d of %d bytes", written, data_size);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "CSV file saved successfully: %s (%d bytes)", filepath, written);
    return ESP_OK;
}

esp_err_t save_csv_default(const char* file_data, size_t data_size, const char* default_filename)
{
    // Validate default filename
    if (default_filename == NULL) {
        ESP_LOGE(TAG, "Default filename is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    // Use the same save function with default/original filename
    ESP_LOGI(TAG, "Using default filename: %s", default_filename);
    return save_csv(file_data, data_size, default_filename);
}

esp_err_t log_csv_header(const char* filename)
{
    if (filename == NULL) {
        ESP_LOGE(TAG, "Filename is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    // Construct full file path
    char filepath[280];
    snprintf(filepath, sizeof(filepath), "%s/%s", STORAGE_BASE_PATH, filename);

    ESP_LOGI(TAG, "Previewing CSV file header: %s", filepath);

    // Open file for reading
    FILE* f = fopen(filepath, "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for reading: %s", filepath);
        return ESP_FAIL;
    }

    // Get file size
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    ESP_LOGI(TAG, "=== CSV Header Preview (First 10 lines) ===");
    ESP_LOGI(TAG, "Filename: %s", filename);
    ESP_LOGI(TAG, "File size: %ld bytes", file_size);
    ESP_LOGI(TAG, "--- Begin Header ---");

    // Read and print first 10 lines only
    char line[256];
    int line_num = 1;
    const int MAX_PREVIEW_LINES = 10;
    
    while (fgets(line, sizeof(line), f) != NULL && line_num <= MAX_PREVIEW_LINES) {
        // Remove newline
        line[strcspn(line, "\n")] = 0;
        ESP_LOGI(TAG, "[%02d] %s", line_num++, line);
    }

    // Check if there are more lines
    if (fgets(line, sizeof(line), f) != NULL) {
        ESP_LOGI(TAG, "... (more lines available, %ld bytes total)", file_size);
    }

    ESP_LOGI(TAG, "--- End Header ---");
    fclose(f);

    return ESP_OK;
}

esp_err_t list_all_files(void)
{
    ESP_LOGI(TAG, "=== Listing all files in %s ===", STORAGE_BASE_PATH);

    DIR* dir = opendir(STORAGE_BASE_PATH);
    if (dir == NULL) {
        ESP_LOGE(TAG, "Failed to open directory");
        return ESP_FAIL;
    }

    struct dirent* entry;
    int file_count = 0;
    size_t total_size = 0;

    while ((entry = readdir(dir)) != NULL) {
        char filepath[280];  // Increased buffer size: 9 (/storage/) + 255 (max filename) + margin
        snprintf(filepath, sizeof(filepath), "%s/%s", STORAGE_BASE_PATH, entry->d_name);

        struct stat st;
        if (stat(filepath, &st) == 0) {
            file_count++;
            total_size += st.st_size;
            ESP_LOGI(TAG, "[%d] %s - %ld bytes", file_count, entry->d_name, st.st_size);
        }
    }

    closedir(dir);

    ESP_LOGI(TAG, "=== Total: %d files, %d bytes ===", file_count, total_size);
    return ESP_OK;
}

esp_err_t get_file_size(const char* filename, size_t* file_size)
{
    if (filename == NULL || file_size == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    char filepath[280];  // Increased buffer size
    snprintf(filepath, sizeof(filepath), "%s/%s", STORAGE_BASE_PATH, filename);

    struct stat st;
    if (stat(filepath, &st) == 0) {
        *file_size = st.st_size;
        ESP_LOGI(TAG, "File %s: %d bytes", filename, *file_size);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "File not found: %s", filename);
    return ESP_FAIL;
}
