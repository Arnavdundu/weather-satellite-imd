#include "weather_record.h"
#include "validation.h"
#include <string.h>
AirQualityLevel_t classifyAirQuality(double co2Ppm)
{
    if (co2Ppm <= 450.0)
    {
        return AIR_GOOD;
    }
    if (co2Ppm <= 700.0)
    {
        return AIR_MODERATE;
    }
    if (co2Ppm <= 1000.0)
    {
        return AIR_POOR;
    }
    if (co2Ppm <= 2000.0)
    {
        return AIR_VERY_POOR;
    }
    return AIR_SEVERE;
}
WeatherCondition_t determineWeatherCondition(double tempMaxC, double humidityPct, double rainfallMm, double windSpeedKmph)
{
    if (rainfallMm >= 64.5 && windSpeedKmph >= 40.0)
    {
        return COND_THUNDERSTORM;
    }
    if (rainfallMm >= 64.5)
    {
        return COND_HEAVY_RAIN;
    }
    if (rainfallMm > 0.0)
    {
        return COND_LIGHT_RAIN;
    }
    if (tempMaxC >= 40.0)
    {
        return COND_HEATWAVE;
    }
    if (humidityPct >= 90.0 && tempMaxC <= 22.0)
    {
        return COND_FOG;
    }
    if (humidityPct >= 75.0)
    {
        return COND_OVERCAST;
    }
    if (humidityPct >= 50.0)
    {
        return COND_PARTLY_CLOUDY;
    }
    return COND_CLEAR;
}
int findRecordByStationId(const WeatherRecord_t *records, int count, const char *stationId)
{
    int i = 0;
    if (records == NULL || stationId == NULL || count <= 0)
    {
        return -1;
    }
    for (i = 0; i < count; i++)
    {
        if (strcmp(records[i].stationId, stationId) == 0)
        {
            return i;
        }
    }
    return -1;
}
Status_t addWeatherRecord(WeatherRecord_t *records, int *count, int maxCount, const WeatherRecord_t *newRecord)
{
    Status_t status = STATUS_SUCCESS;
    WeatherRecord_t recordCopy;
    if (records == NULL || count == NULL || newRecord == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }
    if (*count < 0 || maxCount <= 0)
    {
        return STATUS_ERR_INVALID_INPUT;
    }
    if (*count >= maxCount)
    {
        return STATUS_ERR_FULL;
    }
    status = validateWeatherRecord(newRecord);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    if (findRecordByStationId(records, *count, newRecord->stationId) >= 0)
    {
        return STATUS_ERR_DUPLICATE;
    }
    recordCopy = *newRecord;
    recordCopy.condition = determineWeatherCondition( recordCopy.tempMaxC, recordCopy.humidityPct, recordCopy.rainfallMm, recordCopy.windSpeedKmph);
    recordCopy.airQuality = classifyAirQuality(recordCopy.co2Ppm);
    records[*count] = recordCopy;
    (*count)++;
    return STATUS_SUCCESS;
}
Status_t updateWeatherRecord(WeatherRecord_t *records, int count, const char *stationId, const WeatherRecord_t *updated)
{
    int idx = -1;
    Status_t status = STATUS_SUCCESS;
    WeatherRecord_t recordCopy;
    if (records == NULL || stationId == NULL || updated == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }

    idx = findRecordByStationId(records, count, stationId);
    if (idx < 0)
    {
        return STATUS_ERR_NOT_FOUND;
    }
    status = validateWeatherRecord(updated);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    recordCopy = *updated;
    recordCopy.condition = determineWeatherCondition( recordCopy.tempMaxC, recordCopy.humidityPct, recordCopy.rainfallMm, recordCopy.windSpeedKmph);
    recordCopy.airQuality = classifyAirQuality(recordCopy.co2Ppm);
    records[idx] = recordCopy;
    return STATUS_SUCCESS;
}
Status_t deleteWeatherRecord(WeatherRecord_t *records, int *count, const char *stationId)
{
    int idx = -1;
    int i = 0;
    if (records == NULL || count == NULL || stationId == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }
    if (*count <= 0)
    {
        return STATUS_ERR_EMPTY;
    }
    idx = findRecordByStationId(records, *count, stationId);
    if (idx < 0)
    {
        return STATUS_ERR_NOT_FOUND;
    }
    for (i = idx; i < (*count - 1); i++)
    {
        records[i] = records[i + 1];
    }
    (*count)--;
    return STATUS_SUCCESS;
}
