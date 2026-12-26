# Smart Energy Meter & Bill Analyzer

A C++ console application that cleans raw smart meter readings, analyzes appliance-level power consumption, and calculates electricity bills using slab-based tariffs.

## Features

- **Data Cleaning:** Processes raw meter readings (`meter_readings_raw.csv`) and outputs a cleaned dataset (`meter_readings_cleaned.csv`).
- **Appliance Consumption Analysis:** Tracks and analyzes power usage across appliances listed in `appliances.csv`.
- **Tariff-Based Bill Calculation:** Computes electricity bills using customizable slab rates defined in `tariff.txt`.
- **Console Interface:** Menu-driven C++ program with file handling—no external libraries required.

## Project Structure

```text
Smart Energy Meter & Bill Analyzer/
├── SmartEnergyMeter.cpp        # Main C++ source code
├── SmartEnergyMeter.exe        # Compiled Windows executable
├── appliances.csv              # Appliance list and power ratings
├── meter_readings_raw.csv      # Raw meter readings input
├── meter_readings_cleaned.csv  # Cleaned meter readings output
└── tariff.txt                  # Slab-based electricity tariff rates
