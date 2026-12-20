#include "validation.h"
#include <ctype.h>
#include <string.h>
Status_t validateStationId(const char *stationId)
{
    size_t len = 0;
    size_t i = 0;

    if (stationId == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }

    len = strlen(stationId);
    if (len < 3 || len >= MAX_STATION_LEN)
    {
        return STATUS_ERR_INVALID_INPUT;
    }

    for (i = 0; i < len; i++)
    {
        unsigned char ch = (unsigned char)stationId[i];
        if (!isalnum(ch) && ch != '-' && ch != '_')
        {
            return STATUS_ERR_INVALID_INPUT;
        }
    }
    return STATUS_SUCCESS;
}
Status_t validateTemperatureRange(double tempMinC, double tempMaxC)
{
    if (tempMinC < MIN_TEMP_C || tempMinC > MAX_TEMP_C)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    if (tempMaxC < MIN_TEMP_C || tempMaxC > MAX_TEMP_C)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    if (tempMinC > tempMaxC)
    {
        return STATUS_ERR_INVALID_INPUT;
    }
    return STATUS_SUCCESS;
}
Status_t validateHumidity(double humidityPct)
{
    if (humidityPct < MIN_HUMIDITY_PCT || humidityPct > MAX_HUMIDITY_PCT)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validatePressure(double pressureHpa)
{
    if (pressureHpa < MIN_PRESSURE_HPA || pressureHpa > MAX_PRESSURE_HPA)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validateWindSpeed(double windSpeedKmph)
{
    if (windSpeedKmph < MIN_WIND_KMPH || windSpeedKmph > MAX_WIND_KMPH)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validateRainfall(double rainfallMm)
{
    if (rainfallMm < MIN_RAINFALL_MM || rainfallMm > MAX_RAINFALL_MM)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validateCo2Ppm(double co2Ppm)
{
    if (co2Ppm < MIN_PPM || co2Ppm > MAX_PPM)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validateUvIndex(double uvIndex)
{
    if (uvIndex < MIN_UV_INDEX || uvIndex > MAX_UV_INDEX)
    {
        return STATUS_ERR_OUT_OF_RANGE;
    }
    return STATUS_SUCCESS;
}
Status_t validateWeatherRecord(const WeatherRecord_t *record)
{
    Status_t status = STATUS_SUCCESS;
    if (record == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }
    status = validateStationId(record->stationId);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    if (strlen(record->city) == 0 || strlen(record->date) == 0)
    {
        return STATUS_ERR_INVALID_INPUT;
    }
    status = validateTemperatureRange(record->tempMinC, record->tempMaxC);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    status = validateHumidity(record->humidityPct);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    status = validatePressure(record->pressureHpa);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    status = validateWindSpeed(record->windSpeedKmph);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    status = validateRainfall(record->rainfallMm);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    status = validateCo2Ppm(record->co2Ppm);
    if (status != STATUS_SUCCESS)
    {
        return status;
    }
    return validateUvIndex(record->uvIndex);
}
