/*
 * SPDX-FileCopyrightText: 2022-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 * 
 * ============================================================================
 * DENSO Factory Hacks 2025 - SEQUENTIAL USB MODE SWITCHING
 * ============================================================================
 * 
 * CRITICAL: Single-Cable Operation with USB Mode Switching
 * 
 * The ESP32-S3 has ONE USB PHY that can operate in EITHER:
 *   1. USB Device mode (TinyUSB) - Acts as USB keyboard/mouse/etc
 *   2. USB Host mode - Connects to USB devices (flash drives, keyboards, etc)
 * 
 * You CANNOT use both modes SIMULTANEOUSLY on the same PHY!
 * 
 * This Application's Design (ONE CABLE, TWO MODES):
 * --------------------------------------------------
 * Phase 1-3: USB Device Mode (HID Keyboard) - 20 seconds
 *   - ESP32-S3 USB-C connected to Windows PC
 *   - Acts as virtual keyboard to automate PowerShell commands
 *   - Uses TinyUSB stack in Device mode
 * 
 * Phase 3.5: USB Mode Switching - 2 seconds
 *   - Uninstalls TinyUSB driver (releases USB PHY)
 *   - Waits for clean disconnect
 *   - USB PHY now available for Host mode
 *   - **USER ACTION**: Unplug from PC, plug in USB-to-UART device
 * 
 * Phase 4: USB Host Mode (CDC-ACM VCP) - Continuous reception
 *   - Same USB-C port, now in HOST mode
 *   - Connects to USB-to-UART converter (CP2102/FTDI/CH340)
 *   - Receives CSV data from factory equipment
 * 
 * Hardware Setup (ONE USB-C CABLE, TWO DEVICES):
 * ------------------------------------------------
 * Initial (Keyboard Phase):
 *   [Windows PC] ←─ USB-C Cable ─→ [ESP32-S3]
 * 
 * After Switch (Data Reception Phase):
 *   [Factory Equipment] → [USB-to-UART] ←─ USB-C Cable ─→ [ESP32-S3]
 * 
 * User Workflow:
 * --------------
 * 1. Flash firmware
 * 2. Connect ESP32-S3 to PC via USB-C
 * 3. Watch keyboard commands execute (20 seconds)
 * 4. Serial monitor shows: "Please unplug from PC and connect USB-to-UART"
 * 5. Unplug from PC
 * 6. Plug USB-to-UART device into ESP32-S3
 * 7. CSV data received automatically
 * 
 * ============================================================================
 */

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "usb/cdc_acm_host.h"
#include "usb/vcp_ch34x.hpp"
#include "usb/vcp_cp210x.hpp"
#include "usb/vcp_ftdi.hpp"
#include "usb/vcp.hpp"
#include "usb/usb_host.h"
#include "spiffs_storage.h"
#include "csv_handler.h"
#include "tinyusb.h"
#include "class/hid/hid_device.h"
#include "keyboard_handler.h"

using namespace esp_usb;

// Change these values to match your needs
#define EXAMPLE_BAUDRATE     (115200)
#define EXAMPLE_STOP_BITS    (0)      // 0: 1 stopbit, 1: 1.5 stopbits, 2: 2 stopbits
#define EXAMPLE_PARITY       (0)      // 0: None, 1: Odd, 2: Even, 3: Mark, 4: Space
#define EXAMPLE_DATA_BITS    (8)

/************* TinyUSB HID Descriptors ****************/

#define TUSB_DESC_TOTAL_LEN (TUD_CONFIG_DESC_LEN + CFG_TUD_HID * TUD_HID_DESC_LEN)

/**
 * @brief HID report descriptor for keyboard
 */
const uint8_t hid_report_descriptor[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_ITF_PROTOCOL_KEYBOARD))
};

/**
 * @brief String descriptor for HID device
 */
const char* hid_string_descriptor[5] = {
    (char[]){0x09, 0x04},           // 0: Language (English 0x0409)
    "Espressif",                     // 1: Manufacturer
    "ESP32-S3 Data Bridge",         // 2: Product
    "DENSO2025",                     // 3: Serial Number
    "HID Keyboard Interface",       // 4: HID Interface
};

/**
 * @brief Configuration descriptor
 */
static const uint8_t hid_configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUSB_DESC_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_HID_DESCRIPTOR(0, 4, true, sizeof(hid_report_descriptor), 0x81, 8, 10),
};

/********* TinyUSB HID Callbacks (Must have C linkage) ***************/

extern "C" {

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    return hid_report_descriptor;
}

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) bufsize;
}

// Mount/Unmount callbacks for debugging
void tud_mount_cb(void)
{
    ESP_LOGI("TinyUSB", "USB Device MOUNTED - Windows recognized HID keyboard!");
}

void tud_umount_cb(void)
{
    ESP_LOGI("TinyUSB", "USB Device UNMOUNTED");
}

} // extern "C"

namespace {
static const char *TAG = "VCP example";
static SemaphoreHandle_t device_disconnected_sem;

/**
 * @brief Data received callback
 *
 * Receives CSV data from VCP interface, saves to SPIFFS, and logs header for verification
 *
 * @param[in] data     Pointer to received data
 * @param[in] data_len Length of received data in bytes
 * @param[in] arg      Argument we passed to the device open function
 * @return
 *   true:  We have processed the received data
 *   false: We expect more data
 */
static bool handle_rx(const uint8_t *data, size_t data_len, void *arg)
{
    // Print received data to console for debugging
    printf("%.*s", data_len, data);
    
    // Save CSV data to SPIFFS with timestamped filename
    static int file_counter = 0;
    char filename[64];
    snprintf(filename, sizeof(filename), "received_%03d.csv", file_counter++);
    
    esp_err_t ret = save_csv((const char*)data, data_len, filename);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "CSV file saved: %s (%d bytes)", filename, data_len);
        
        // Immediately verify file integrity by logging header (first 10 lines)
        log_csv_header(filename);
    } else {
        ESP_LOGE(TAG, "Failed to save CSV file: %s", filename);
    }
    
    return true;
}

/**
 * @brief Device event callback
 *
 * Apart from handling device disconnection it doesn't do anything useful
 *
 * @param[in] event    Device event type and data
 * @param[in] user_ctx Argument we passed to the device open function
 */
static void handle_event(const cdc_acm_host_dev_event_data_t *event, void *user_ctx)
{
    switch (event->type) {
    case CDC_ACM_HOST_ERROR:
        ESP_LOGE(TAG, "CDC-ACM error has occurred, err_no = %d", event->data.error);
        break;
    case CDC_ACM_HOST_DEVICE_DISCONNECTED:
        ESP_LOGI(TAG, "Device suddenly disconnected");
        xSemaphoreGive(device_disconnected_sem);
        break;
    case CDC_ACM_HOST_SERIAL_STATE:
        ESP_LOGI(TAG, "Serial state notif 0x%04X", event->data.serial_state.val);
        break;
    case CDC_ACM_HOST_NETWORK_CONNECTION:
    default: break;
    }
}

/**
 * @brief USB Host library handling task
 *
 * @param arg Unused
 */
static void usb_lib_task(void *arg)
{
    while (1) {
        // Start handling system events
        uint32_t event_flags;
        usb_host_lib_handle_events(portMAX_DELAY, &event_flags);
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            ESP_ERROR_CHECK(usb_host_device_free_all());
        }
        if (event_flags & USB_HOST_LIB_EVENT_FLAGS_ALL_FREE) {
            ESP_LOGI(TAG, "USB: All devices freed");
            // Continue handling USB events to allow device reconnection
        }
    }
}

/**
 * @brief Initialize USB HID keyboard interface
 */
static esp_err_t initialize_hid_keyboard(void)
{
    ESP_LOGI(TAG, "Initializing USB HID Keyboard");
    
    tinyusb_config_t tusb_cfg = {};
    tusb_cfg.device_descriptor = NULL;
    tusb_cfg.string_descriptor = hid_string_descriptor;
    tusb_cfg.string_descriptor_count = sizeof(hid_string_descriptor) / sizeof(hid_string_descriptor[0]);
    tusb_cfg.external_phy = false;
    
#if (TUD_OPT_HIGH_SPEED)
    tusb_cfg.fs_configuration_descriptor = hid_configuration_descriptor;
    tusb_cfg.hs_configuration_descriptor = hid_configuration_descriptor;
    tusb_cfg.qualifier_descriptor = NULL;
#else
    tusb_cfg.configuration_descriptor = hid_configuration_descriptor;
#endif

    esp_err_t ret = tinyusb_driver_install(&tusb_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize TinyUSB HID: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "USB HID Keyboard initialized successfully");
    ESP_LOGI(TAG, "Waiting for Windows to recognize HID device...");
    return ESP_OK;
}

/**
 * @brief Execute keyboard command sequence
 * 
 * Sends predefined commands to Windows PC via HID keyboard interface
 */
static void execute_keyboard_commands(void)
{
    ESP_LOGI(TAG, "Starting keyboard command sequence");
    
    // Wait for USB enumeration to complete (up to 10 seconds)
    int retry_count = 0;
    while (!tud_mounted() && retry_count < 100) {
        vTaskDelay(pdMS_TO_TICKS(100));
        retry_count++;
        if (retry_count % 10 == 0) {
            ESP_LOGI(TAG, "Waiting for USB mount... (%d seconds)", retry_count / 10);
        }
    }
    
    if (!tud_mounted()) {
        ESP_LOGW(TAG, "USB device not mounted, skipping keyboard commands");
        return;
    }
    
    ESP_LOGI(TAG, "USB device mounted, ready to send commands");
    
    // Step 1: Open Run dialog with Windows+R keystroke
    ESP_LOGI(TAG, "Sending Windows+R to open Run dialog");
    send_win_key(HID_KEY_R);
    vTaskDelay(pdMS_TO_TICKS(800));  // Wait for Run dialog to open
    
    // Command sequence payloads for Windows automation
    const char* commands[] = {
        "powershell\n",                                                            // 1. Open PowerShell in Run dialog
        "cd \"D:\\2.PROJECT_MANAGEMENT\\8.Denso_Factory_Hacks_2025\\4.Src\\file_test\"\n",  // 2. Change directory
        "$port = New-Object System.IO.Ports.SerialPort COM4,115200,None,8,one\n", // 3. Create SerialPort object
        "$port.Open()\n",                                                          // 4. Open serial port
        "$port.WriteLine(\"csv_test.csv\")\n",                                    // 5. Write CSV filename
        "$port.Close()\n",                                                         // 6. Close port
    };
    
    const int num_commands = sizeof(commands) / sizeof(commands[0]);
    
    // Send each command with 50ms inter-command delay
    for (int i = 0; i < num_commands; i++) {
        ESP_LOGI(TAG, "Sending command %d: %s", i + 1, commands[i]);
        send_string(commands[i]);
        vTaskDelay(pdMS_TO_TICKS(50));  // 50ms delay between commands
    }
    
    ESP_LOGI(TAG, "Keyboard command sequence completed");
}

}

/**
 * @brief Main application
 *
 * This function shows how you can use Virtual COM Port drivers
 */
extern "C" void app_main(void)
{
    device_disconnected_sem = xSemaphoreCreateBinary();
    assert(device_disconnected_sem);

    // ========== PHASE 1: HID Keyboard Initialization ==========
    ESP_LOGI(TAG, "PHASE 1: Initializing USB HID Keyboard interface");
    esp_err_t hid_init_result = initialize_hid_keyboard();
    
    if (hid_init_result != ESP_OK) {
        ESP_LOGE(TAG, "HID initialization failed, continuing without keyboard functionality");
    }

    // ========== PHASE 2: Post-Init Idle Delay (10 seconds) ==========
    ESP_LOGI(TAG, "PHASE 2: Entering 10-second idle period for USB enumeration");
    ESP_LOGI(TAG, "Concurrent operation: Initializing SPIFFS storage partition");
    
    // Assessment: SPIFFS uses SPI flash interface, HID uses USB peripheral
    // These are independent hardware resources with no bus contention
    // Safe to initialize concurrently during idle window
    if (init_spiffs() == ESP_OK) {
        ESP_LOGI(TAG, "SPIFFS initialized successfully during idle window");
        
        // Verification: List storage status
        list_all_files();
    } else {
        ESP_LOGW(TAG, "SPIFFS initialization failed, storage disabled");
    }
    
    // Complete the 10-second idle delay for USB driver installation
    ESP_LOGI(TAG, "Completing 10-second stabilization period...");
    vTaskDelay(pdMS_TO_TICKS(10000));
    ESP_LOGI(TAG, "Idle period complete");

    // ========== PHASE 3: Keyboard Command Sequence Transmission ==========
    if (hid_init_result == ESP_OK) {
        ESP_LOGI(TAG, "PHASE 3: Executing keyboard command sequence");
        execute_keyboard_commands();
        ESP_LOGI(TAG, "Command sequence transmission complete");
        
        // ========== PHASE 3.5: Deinitialize USB Device Mode ==========
        ESP_LOGI(TAG, "PHASE 3.5: Shutting down USB Device mode (HID keyboard)");
        ESP_LOGI(TAG, "Preparing to switch to USB Host mode...");
        
        // Uninstall TinyUSB driver to free the USB PHY
        tinyusb_driver_uninstall();
        ESP_LOGI(TAG, "TinyUSB Device driver uninstalled");
        
        // Wait for USB to fully disconnect
        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_LOGI(TAG, "USB PHY released, ready for Host mode");
    } else {
        ESP_LOGI(TAG, "PHASE 3: Skipped (HID not initialized)");
    }

    // ========== PHASE 4: Return to Primary Operational State ==========
    ESP_LOGI(TAG, "PHASE 4: Transitioning to CSV data reception mode");
    ESP_LOGI(TAG, "System ready to receive CSV file data via CDC-ACM VCP");
    
    // IMPORTANT: USB Mode Switching Strategy
    // We've uninstalled TinyUSB Device, now we can use USB Host on the SAME port
    // The USB PHY is now free and can be claimed by USB Host
    
    // Install USB Host driver for CDC-ACM VCP functionality
    ESP_LOGI(TAG, "Installing USB Host for VCP interface");
    ESP_LOGI(TAG, "NOTE: Same USB-C cable, but now in HOST mode");
    ESP_LOGI(TAG, "Please unplug from PC and connect USB-to-UART device");
    
    usb_host_config_t host_config = {};
    host_config.skip_phy_setup = false;  // Now we CAN claim the PHY (TinyUSB is gone)
    host_config.intr_flags = ESP_INTR_FLAG_LEVEL1;
    ESP_ERROR_CHECK(usb_host_install(&host_config));

    // Create a task that will handle USB library events
    BaseType_t task_created = xTaskCreate(usb_lib_task, "usb_lib", 4096, NULL, 10, NULL);
    assert(task_created == pdTRUE);

    ESP_LOGI(TAG, "Installing CDC-ACM driver");
    ESP_ERROR_CHECK(cdc_acm_host_install(NULL));

    // Register VCP drivers to VCP service
    VCP::register_driver<FT23x>();
    VCP::register_driver<CP210x>();
    VCP::register_driver<CH34x>();

    // Do everything else in a loop, so we can demonstrate USB device reconnections
    while (true) {
        const cdc_acm_host_device_config_t dev_config = {
            .connection_timeout_ms = 5000, // 5 seconds, enough time to plug the device in or experiment with timeout
            .out_buffer_size = 512,
            .in_buffer_size = 512,
            .event_cb = handle_event,
            .data_cb = handle_rx,
            .user_arg = NULL,
        };

        // You don't need to know the device's VID and PID. Just plug in any device and the VCP service will load correct (already registered) driver for the device
        ESP_LOGI(TAG, "Opening any VCP device...");
        auto vcp = std::unique_ptr<CdcAcmDevice>(VCP::open(&dev_config));

        if (vcp == nullptr) {
            ESP_LOGI(TAG, "Failed to open VCP device");
            continue;
        }
        vTaskDelay(10);

        ESP_LOGI(TAG, "Setting up line coding");
        cdc_acm_line_coding_t line_coding = {
            .dwDTERate = EXAMPLE_BAUDRATE,
            .bCharFormat = EXAMPLE_STOP_BITS,
            .bParityType = EXAMPLE_PARITY,
            .bDataBits = EXAMPLE_DATA_BITS,
        };
        ESP_ERROR_CHECK(vcp->line_coding_set(&line_coding));

        /*
        Now the USB-to-UART converter is configured and receiving data.
        You can use standard CDC-ACM API to interact with it. E.g.

        ESP_ERROR_CHECK(vcp->set_control_line_state(false, true));
        ESP_ERROR_CHECK(vcp->tx_blocking((uint8_t *)"Test string", 12));
        */

        // Send some dummy data
        ESP_LOGI(TAG, "Sending data through CdcAcmDevice");
        uint8_t data[] = "test_string";
        ESP_ERROR_CHECK(vcp->tx_blocking(data, sizeof(data)));
        ESP_ERROR_CHECK(vcp->set_control_line_state(true, true));

        // We are done. Wait for device disconnection and start over
        ESP_LOGI(TAG, "Done. You can reconnect the VCP device to run again.");
        xSemaphoreTake(device_disconnected_sem, portMAX_DELAY);
    }
}
