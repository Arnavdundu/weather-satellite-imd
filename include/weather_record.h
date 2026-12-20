#ifndef WEATHER_RECORD_H
#define WEATHER_RECORD_H

#include "weather_types.h"
#ifdef __cplusplus
extern "C"
{
    #endif
    AirQualityLevel_t classifyAirQuality(double co2Ppm);
    WeatherCondition_t determineWeatherCondition(double tempMaxC, double humidityPct, double rainfallMm, double windSpeedKmph);
    Status_t addWeatherRecord(WeatherRecord_t *records, int *count, int maxCount, const WeatherRecord_t *newRecord);
    int findRecordByStationId(const WeatherRecord_t *records, int count, const char *stationId);
    Status_t updateWeatherRecord(WeatherRecord_t *records, int count, const char *stationId, const WeatherRecord_t *updated);
    Status_t deleteWeatherRecord(WeatherRecord_t *records, int *count, const char *stationId);
    #ifdef __cplusplus
}
#endif
#endif /* WEATHER_RECORD_H */
