#ifndef VALIDATION_H
#define VALIDATION_H
#include "weather_types.h"

#ifdef __cplusplus
extern "C"
{
    #endif
    Status_t validateStationId(const char *stationId);
    Status_t validateTemperatureRange(double tempMinC, double tempMaxC);
    Status_t validateHumidity(double humidityPct);
    Status_t validatePressure(double pressureHpa);
    Status_t validateWindSpeed(double windSpeedKmph);
    Status_t validateRainfall(double rainfallMm);
    Status_t validateCo2Ppm(double co2Ppm);
    Status_t validateUvIndex(double uvIndex);
    Status_t validateWeatherRecord(const WeatherRecord_t *record);
#ifdef __cplusplus
}
#endif
#endif /* VALIDATION_H */