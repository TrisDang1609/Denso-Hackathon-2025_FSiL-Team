# DENSO Factory Hacks 2025 - FSiL Team Solution

## Executive Summary

### Problem Statement
Field surveys conducted at DENSO Factory revealed that 70-80% of production lines lack automated data transfer capabilities due to legacy system constraints, including Windows compatibility issues and insufficient network infrastructure (LAN/WLAN connectivity). However, in this era of IoT and AI, the inability to automatically collect data presents a significant operational challenge. The FSiL Team has developed an easy-to-use device that solves this problem without requiring hardware upgrades, device replacements, or system modifications. Simply plug it in, and automated data collection begins immediately.

### Solution Overview
This document describes a hardware-based data acquisition and transfer system designed to bridge the gap between legacy production equipment and modern data infrastructure.

---

## Hardware Specifications

### Core Components
- **Microcontroller**: ESP32-S3 N16R8
  - Flash Memory: 16 MB
  - RAM: 8 MB PSRAM
  - USB Host capability
- **Connectivity**: USB-C to USB-A cable
- **Storage**: SD Card with protective case (optional for extended storage)

---

## System Architecture

The solution is structured into two complementary subsystems:

### 1. IoT Data Acquisition System
### 2. AI-Driven Analytics Platform

---

## IoT Subsystem Implementation

The IoT subsystem comprises three functional modules operating in sequence:

### Module 1: PC Interface - Virtual HID Controller

**Status**: Production Ready

**Implementation Details**

The system implements USB Human Interface Device (HID) protocol using ESP-IDF framework (espressif/esp_tinyusb v1.1+). The ESP32-S3 presents itself as a virtual keyboard to Windows-based production PCs.

**Key Features**:
- Character-to-HID scancode mapping engine
- Automated data extraction via Windows command execution
- COM port communication bridge

**Technical Reference**: See `main/keyboard_handler.h` for API documentation.

**Windows Command Interface**

The following PowerShell commands establish COM port communication and transfer CSV data:

```powershell
# Configure and open serial port
$port = New-Object System.IO.Ports.SerialPort COMX,115200,None,8,one
$port.Open()

# Transmit CSV data
$port.WriteLine($csvData)

# Close connection
$port.Close()
```

**Platform Compatibility**:
- Windows 10: Verified
- Windows 11: Verified
- Windows 7/XP: Under development, not validated

---

### Module 2: Data Storage - SPIFFS Persistent Storage

**Status**: In Development

**Implementation Details**

The ESP32-S3 functions as a storage device using the SPIFFS (SPI Flash File System) framework from ESP-IDF. Incoming data streams are buffered and persisted to the dedicated "storage" partition.

**Architecture**:
- Real-time data reception via Virtual COM interface
- Automatic chunked data processing
- SPIFFS-based persistent storage in flash memory
- Custom partition table with dedicated storage partition

**Technical Reference**: 
- Storage implementation: `main/spiffs_storage.h`, `main/spiffs_storage.cpp`
- CSV handling utilities: `main/csv_handler.h`, `main/csv_handler.cpp`

**Verification Tools**

Development utilities are included for data integrity verification:
- `read_csv()`: Display file contents
- `list_all_files()`: Enumerate stored files
- `get_file_size()`: Query file metadata

---

### Module 3: Data Transmission - Server Integration

**Status**: Under Development

Cloud connectivity and server synchronization implementation in progress.

---

## Development Guide

### Prerequisites

**Development Environment**:
- Visual Studio Code
- ESP-IDF Extension for VS Code
- Minimum 4 GB available storage

**Setup Instructions**:

For first-time setup, refer to official ESP-IDF installation guide:
- Video tutorial: https://www.youtube.com/watch?v=XDDcS7HQNlI&t=535s
- Official documentation: https://docs.espressif.com/projects/esp-idf/en/latest/

### Build and Flash Procedure

Execute the following commands in sequence:

```bash
# Optional: Clean previous build artifacts
idf.py clean

# Optional: Clean all build artifacts including component dependencies
idf.py fullclean

# Build firmware
idf.py build

# Flash to device
idf.py flash

# Monitor serial output
idf.py monitor
```

**Build Targets**:
- `clean`: Remove build artifacts (incremental clean)
- `fullclean`: Remove all build artifacts including downloaded components
- `build`: Compile source code and generate binary images
- `flash`: Program device flash memory
- `monitor`: Open serial monitor for debugging

### Partition Table Configuration

The system uses a custom partition table (`partitions.csv`):

```csv
# Name,   Type, SubType, Offset,  Size, Flags
nvs,      data, nvs,     0x9000,  0x6000,
phy_init, data, phy,     0xf000,  0x1000,
factory,  app,  factory, 0x10000, 4M,
storage,  data, spiffs,  ,        11M,
```

**Partition Allocation**:
- NVS: 24 KB (Non-volatile storage for system configuration)
- PHY Init: 4 KB (RF calibration data)
- Factory App: 4 MB (Firmware image)
- Storage: 11 MB (SPIFFS for CSV data)

---

## Deployment Instructions

### Field Installation

1. Flash firmware to ESP32-S3 device following build procedure
2. Connect ESP32-S3 to production PC via USB-A port
3. System will auto-enumerate as HID device and initialize storage subsystem
4. Data acquisition begins automatically upon successful enumeration

### Operational Notes

- No manual configuration required post-deployment
- Device operates autonomously once connected
- LED indicators (if present) show operational status
- Serial monitor available for debugging via secondary USB connection

---

## API Reference

### CSV Storage Functions

```c
// Save CSV with custom filename
esp_err_t save_csv(const char* file_data, size_t data_size, const char* custom_filename);

// Save CSV with original filename
esp_err_t save_csv_default(const char* file_data, size_t data_size, const char* default_filename);

// Read and display CSV content
esp_err_t read_csv(const char* filename);

// List all stored files
esp_err_t list_all_files(void);

// Get file size
esp_err_t get_file_size(const char* filename, size_t* file_size);
```

### SPIFFS Functions

```c
// Initialize SPIFFS filesystem
esp_err_t init_spiffs(void);

// File operations
esp_err_t write_file(const char* path, const char* data);
esp_err_t read_file(const char* path, char* buffer, size_t buffer_size);
esp_err_t append_file(const char* path, const char* data);
esp_err_t delete_file(const char* path);
bool file_exists(const char* path);
```

---

## Project Status

| Module | Status | Completion |
|--------|--------|------------|
| PC Interface (HID) | Production Ready | 100% |
| Data Storage (SPIFFS) | Development | 90% |
| Server Integration | Planning | 10% |
| AI Analytics | Planning | 5% |

---

## Technical Support

For implementation details and API documentation, refer to source code header files in `main/` directory.

**Key Files**:
- `main/keyboard_handler.h` - HID interface
- `main/spiffs_storage.h` - Storage subsystem
- `main/csv_handler.h` - CSV utilities
- `partitions.csv` - Partition configuration
- `sdkconfig` - ESP-IDF configuration

---

<div align="center">

Made by FSiL Team with ❤️

</div>

---

*Document Version: 1.0*  
*Last Updated: November 16, 2025*

