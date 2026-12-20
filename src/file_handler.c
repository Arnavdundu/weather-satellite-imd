#include "file_handler.h"
#include "validation.h"
#include "weather_record.h"
#include <stdio.h>
#include <string.h>

Status_t loadRecordsFromFile(const char *filepath, WeatherRecord_t *records, int *count, int maxCount)
{
    FILE *fp = NULL;
    char line[MAX_LINE_LEN];
    int loaded = 0;

    if (filepath == NULL || records == NULL || count == NULL) {
        return STATUS_ERR_NULL_PTR;
    }
    if (maxCount <= 0) {
        return STATUS_ERR_INVALID_INPUT;
    }

    fp = fopen(filepath, "r");
    if (fp == NULL) {
        return STATUS_ERR_FILE_OPEN;
    }

    *count = 0;
    while (fgets(line, sizeof(line), fp) != NULL && loaded < maxCount) {
        WeatherRecord_t rec;
        int parsed = 0;

        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }

        memset(&rec, 0, sizeof(rec));
        parsed = sscanf(
            line,
            "%31[^,],%47[^,],%15[^,],%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf",
            rec.stationId,
            rec.city,
            rec.date,
            &rec.tempMinC,
            &rec.tempMaxC,
            &rec.humidityPct,
            &rec.pressureHpa,
            &rec.windSpeedKmph,
            &rec.rainfallMm,
            &rec.co2Ppm,
            &rec.uvIndex
        );

        if (parsed == 11) {
            if (addWeatherRecord(records, count, maxCount, &rec) == STATUS_SUCCESS) {
                loaded++;
            }
        }
    }

    if (ferror(fp)) {
        fclose(fp);
        return STATUS_ERR_FILE_IO;
    }

    if (fclose(fp) != 0) {
        return STATUS_ERR_FILE_IO;
    }

    return STATUS_SUCCESS;
}

Status_t saveRecordsToFile(const char *filepath, const WeatherRecord_t *records, int count)
{
    FILE *fp = NULL;
    int i = 0;

    if (filepath == NULL || records == NULL) {
        return STATUS_ERR_NULL_PTR;
    }
    if (count < 0) {
        return STATUS_ERR_INVALID_INPUT;
    }

    fp = fopen(filepath, "w");
    if (fp == NULL) {
        return STATUS_ERR_FILE_OPEN;
    }

    fprintf(fp, "#stationId,city,date,tempMinC,tempMaxC,humidityPct,pressureHpa,windKmph,rainfallMm,co2Ppm,uvIndex\n");
    for (i = 0; i < count; i++) {
        const WeatherRecord_t *r = &records[i];
        int written = fprintf(
            fp,
            "%s,%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
            r->stationId,
            r->city,
            r->date,
            r->tempMinC,
            r->tempMaxC,
            r->humidityPct,
            r->pressureHpa,
            r->windSpeedKmph,
            r->rainfallMm,
            r->co2Ppm,
            r->uvIndex
        );
        if (written < 0)
        {
            fclose(fp);
            return STATUS_ERR_FILE_IO;
        }
    }
    if (fclose(fp) != 0)
    {
        return STATUS_ERR_FILE_IO;
    }
    return STATUS_SUCCESS;
}
