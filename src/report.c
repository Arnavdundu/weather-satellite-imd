#include "report.h"
#include <stdio.h>
const char *conditionToString(WeatherCondition_t condition)
{
    switch (condition) {
        case COND_CLEAR:         return "Clear Sky";
        case COND_PARTLY_CLOUDY: return "Partly Cloudy";
        case COND_OVERCAST:      return "Overcast";
        case COND_LIGHT_RAIN:    return "Light Rain";
        case COND_HEAVY_RAIN:    return "Heavy Rain";
        case COND_THUNDERSTORM:  return "Thunderstorm Alert";
        case COND_FOG:           return "Fog / Mist";
        case COND_HEATWAVE:      return "Heatwave Alert";
        default:                 return "Unknown";
    }
}
const char *airQualityToString(AirQualityLevel_t level)
{
    switch (level) {
        case AIR_GOOD:      return "Good";
        case AIR_MODERATE:  return "Moderate";
        case AIR_POOR:      return "Poor";
        case AIR_VERY_POOR: return "Very Poor";
        case AIR_SEVERE:    return "Severe";
        default:            return "Unknown";
    }
}
const char *statusToString(Status_t status)
{
    switch (status)
    {
        case STATUS_SUCCESS:           return "Success";
        case STATUS_ERR_NULL_PTR:      return "Null pointer argument";
        case STATUS_ERR_INVALID_INPUT: return "Invalid input format or value";
        case STATUS_ERR_OUT_OF_RANGE:  return "Value out of allowed range";
        case STATUS_ERR_DUPLICATE:     return "Duplicate station identifier";
        case STATUS_ERR_NOT_FOUND:     return "Record not found";
        case STATUS_ERR_FULL:          return "Storage capacity reached";
        case STATUS_ERR_EMPTY:         return "No weather records available";
        case STATUS_ERR_FILE_OPEN:     return "Failed to open file";
        case STATUS_ERR_FILE_IO:       return "File read/write error";
        default:                       return "Unknown error";
    }
}
Status_t calculateWeatherSummary(const WeatherRecord_t *records, int count, WeatherSummary_t *summary)
{
    int i = 0;
    double sumMin = 0.0;
    double sumMax = 0.0;
    double sumHum = 0.0;
    double sumRain = 0.0;
    double sumPpm = 0.0;
    if (records == NULL || summary == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }
    if (count <= 0)
    {
        return STATUS_ERR_EMPTY;
    }
    summary->recordCount = count;
    summary->lowestTempC = records[0].tempMinC;
    summary->highestTempC = records[0].tempMaxC;
    summary->maxCo2Ppm = records[0].co2Ppm;
    summary->alertCount = 0;

    for (i = 0; i < count; i++)
    {
        const WeatherRecord_t *r = &records[i];
        sumMin += r->tempMinC;
        sumMax += r->tempMaxC;
        sumHum += r->humidityPct;
        sumRain += r->rainfallMm;
        sumPpm += r->co2Ppm;

        if (r->tempMinC < summary->lowestTempC)
        {
            summary->lowestTempC = r->tempMinC;
        }
        if (r->tempMaxC > summary->highestTempC)
        {
            summary->highestTempC = r->tempMaxC;
        }
        if (r->co2Ppm > summary->maxCo2Ppm)
        {
            summary->maxCo2Ppm = r->co2Ppm;
        }
        if (r->condition == COND_THUNDERSTORM || r->condition == COND_HEATWAVE || r->condition == COND_HEAVY_RAIN || r->airQuality >= AIR_VERY_POOR)
        {
            summary->alertCount++;
        }
    }
    summary->avgTempMinC = sumMin / count;
    summary->avgTempMaxC = sumMax / count;
    summary->avgHumidityPct = sumHum / count;
    summary->totalRainfallMm = sumRain;
    summary->avgCo2Ppm = sumPpm / count;
    return STATUS_SUCCESS;
}
Status_t exportImdReport(const char *filepath, const WeatherRecord_t *records, int count, const WeatherSummary_t *summary)
{
    FILE *fp = NULL;
    int i = 0;

    if (filepath == NULL || records == NULL || summary == NULL)
    {
        return STATUS_ERR_NULL_PTR;
    }
    if (count <= 0)
    {
        return STATUS_ERR_EMPTY;
    }
    fp = fopen(filepath, "w");
    if (fp == NULL)
    {
        return STATUS_ERR_FILE_OPEN;
    }

    fprintf(fp, "=== IMD-STYLE SATELLITE WEATHER BULLETIN ===\n");
    fprintf(fp, "Stations Reported : %d\n", summary->recordCount);
    fprintf(fp, "Temp Range (C)    : %.2f (Min) to %.2f (Max)\n", summary->lowestTempC, summary->highestTempC);
    fprintf(fp, "Avg Temp Min/Max  : %.2f / %.2f C\n", summary->avgTempMinC, summary->avgTempMaxC);
    fprintf(fp, "Avg Humidity      : %.2f %%\n", summary->avgHumidityPct);
    fprintf(fp, "Total Rainfall    : %.2f mm\n", summary->totalRainfallMm);
    fprintf(fp, "Avg / Max CO2     : %.2f / %.2f ppm\n", summary->avgCo2Ppm, summary->maxCo2Ppm);
    fprintf(fp, "Active Alerts     : %d\n\n", summary->alertCount);
    fprintf(fp, "%-10s %-14s %-12s %-8s %-8s %-7s %-8s %-8s %-8s %-18s %-10s\n", "Station", "City", "Date", "TMin", "TMax", "Hum%", "Pres", "Rain", "PPM", "Condition", "AirQual");
    for (i = 0; i < count; i++)
    {
        const WeatherRecord_t *r = &records[i];
        fprintf(fp, "%-10s %-14s %-12s %-8.1f %-8.1f %-7.1f %-8.1f %-8.1f %-8.1f %-18s %-10s\n", r->stationId, r->city, r->date, r->tempMinC, r->tempMaxC,
        r->humidityPct, r->pressureHpa, r->rainfallMm, r->co2Ppm, conditionToString(r->condition), airQualityToString(r->airQuality));
    }
    if (fclose(fp) != 0)
    {
        return STATUS_ERR_FILE_IO;
    }
    return STATUS_SUCCESS;
}
