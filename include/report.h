#ifndef REPORT_H
#define REPORT_H
#include "weather_types.h"
#ifdef __cplusplus
extern "C"
{
    #endif
    const char *conditionToString(WeatherCondition_t condition);
    const char *airQualityToString(AirQualityLevel_t level);
    const char *statusToString(Status_t status);
    Status_t calculateWeatherSummary(const WeatherRecord_t *records, int count, WeatherSummary_t *summary);
    Status_t exportImdReport(const char *filepath, const WeatherRecord_t *records, int count, const WeatherSummary_t *summary);
    #ifdef __cplusplus
}
#endif
#endif /* REPORT_H */