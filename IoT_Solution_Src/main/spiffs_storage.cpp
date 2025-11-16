/*
 * SPIFFS Storage Example
 */

#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_spiffs.h"

static const char *TAG = "SPIFFS";

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize SPIFFS file system
 */
esp_err_t init_spiffs(void)
{
    ESP_LOGI(TAG, "Initializing SPIFFS");

    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/storage",
        .partition_label = "storage",
        .max_files = 5,
        .format_if_mount_failed = true
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);

    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount or format filesystem");
        } else if (ret == ESP_ERR_NOT_FOUND) {
            ESP_LOGE(TAG, "Failed to find SPIFFS partition");
        } else {
            ESP_LOGE(TAG, "Failed to initialize SPIFFS (%s)", esp_err_to_name(ret));
        }
        return ret;
    }

    size_t total = 0, used = 0;
    ret = esp_spiffs_info("storage", &total, &used);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get SPIFFS partition information (%s)", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "Partition size: total: %d, used: %d", total, used);
    }

    return ESP_OK;
}

/**
 * @brief Write data to file
 */
esp_err_t write_file(const char* path, const char* data)
{
    ESP_LOGI(TAG, "Writing file: %s", path);
    
    FILE* f = fopen(path, "w");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for writing");
        return ESP_FAIL;
    }
    
    fprintf(f, "%s", data);
    fclose(f);
    
    ESP_LOGI(TAG, "File written successfully");
    return ESP_OK;
}

/**
 * @brief Read data from file
 */
esp_err_t read_file(const char* path, char* buffer, size_t buffer_size)
{
    ESP_LOGI(TAG, "Reading file: %s", path);
    
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for reading");
        return ESP_FAIL;
    }
    
    fgets(buffer, buffer_size, f);
    fclose(f);
    
    ESP_LOGI(TAG, "Read from file: %s", buffer);
    return ESP_OK;
}

/**
 * @brief Append data to file
 */
esp_err_t append_file(const char* path, const char* data)
{
    ESP_LOGI(TAG, "Appending to file: %s", path);
    
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for appending");
        return ESP_FAIL;
    }
    
    fprintf(f, "%s", data);
    fclose(f);
    
    ESP_LOGI(TAG, "Data appended successfully");
    return ESP_OK;
}

/**
 * @brief Delete file
 */
esp_err_t delete_file(const char* path)
{
    ESP_LOGI(TAG, "Deleting file: %s", path);
    
    if (unlink(path) == 0) {
        ESP_LOGI(TAG, "File deleted successfully");
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "Failed to delete file");
        return ESP_FAIL;
    }
}

/**
 * @brief Check if file exists
 */
bool file_exists(const char* path)
{
    struct stat st;
    return (stat(path, &st) == 0);
}

#ifdef __cplusplus
}
#endif
