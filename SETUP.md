# ESP32-S3 WiFi LED Clock - Setup Guide

This guide explains how to set up this project on a new computer.

## Prerequisites

### 1. Install ESP-IDF
The project requires ESP-IDF v5.5.1. Install it using one of these methods:

**Option A: Official Installer (Recommended)**
- Download from: https://github.com/espressif/esp-idf/releases
- Follow: https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/windows-setup.html

**Option B: Manual Installation**
```bash
git clone --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
git checkout v5.5.1
./install.bat
./export.bat
```

### 2. Install Git
Required for component management
- Download: https://git-scm.com/download/win

### 3. Install Python 3.11+
The ESP-IDF environment uses Python
- Download: https://www.python.org/downloads/
- Ensure "Add Python to PATH" is checked during installation

## Building the Project

### Using VS Code (Easiest)

1. **Open the project folder** in VS Code
2. **Install ESP-IDF Extension** if not already installed
   - Search for "Espressif IDF" in Extensions
3. **Open Command Palette** (`Ctrl+Shift+P`)
4. **Run**: `ESP-IDF: Configure ESP-IDF extension`
   - Let it auto-detect your ESP-IDF installation
5. **Run**: `ESP-IDF: Build` to compile

### Using Command Line

```bash
# Initialize ESP-IDF environment
C:\path\to\esp-idf\export.bat

# Build the project
cd C:\path\to\Clock_ESP32S3
idf.py build

# Flash to device
idf.py -p COM8 flash

# Monitor output
idf.py -p COM8 monitor
```

## Project Structure

- **`main/`** - Application code (WiFi, NTP, LED clock loop)
- **`components/ws2818_7seg/`** - WS2818 7-segment LED driver
- **`build/`** - Compiled output (auto-generated)
- **`sdkconfig`** - Project configuration (auto-generated)

## Troubleshooting

### Build fails with "cmake not found"
- Ensure ESP-IDF export script was run: `esp-idf\export.bat`

### Python dependency errors
- Run: `esp-idf\install.bat all`

### Can't connect to ESP32
- Check port in `.vscode/settings.json` (or auto-detect)
- Verify USB-to-Serial driver is installed
- Use: `idf.py -p COM8 flash` (replace COM8 with your port)

## Porting to Another Computer

When moving this project to another computer:

1. **Copy the entire folder** (including hidden `.vscode` and `.git` folders)
2. **Run**: `idf.py fullclean` to remove build artifacts
3. **Delete** `sdkconfig` and `build/` directory if present
4. **Open in VS Code** and let the ESP-IDF extension configure paths automatically
5. **Build**: `idf.py build`

No manual path configuration should be needed!
