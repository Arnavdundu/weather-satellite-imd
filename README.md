# Satellite Weather Report & Detection System (IMD-Style)

A modular C11 engineering application that ingests satellite-style meteorological CSV data and produces India Meteorological Department (IMD) style station bulletins covering minimum/maximum temperature, humidity, atmospheric pressure, wind speed, rainfall, CO2 (ppm), UV index, weather condition classification, and air-quality categorization.

## Build, Run, and Test
- `make all` — Compile with `-Wall -Wextra -Wpedantic`
- `make run` — Launch the interactive CLI application
- `make test` — Build and execute the 12 GoogleTest unit tests
- `make clean` — Remove object files, executables, and generated reports
