#include "file_handler.h"
#include "report.h"
#include "validation.h"
#include "weather_record.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live_weather.h"
#define DATA_FILE "data/sample_data.txt"
#define REPORT_FILE "data/imd_report.txt"

static void trimNewline(char *str)
{
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r'))
    {
        str[len - 1] = '\0';
        len--;
    }
}
static int readStringLine(const char *prompt, char *buffer, size_t size)
{
    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL)
    {
        return 0;
    }
    trimNewline(buffer);
    return 1;
}
static int readDoubleValue(const char *prompt, double *outVal)
{
    char buf[64];
    char *endPtr = NULL;

    if (!readStringLine(prompt, buf, sizeof(buf)))
    {
        return 0;
    }
    *outVal = strtod(buf, &endPtr);
    if (endPtr == buf || *endPtr != '\0')
    {
        return 0;
    }
    return 1;
}
static void printAllRecords(const WeatherRecord_t *records, int count)
{
    int i = 0;
    if (count <= 0) {
        printf("No weather records available.\n");
        return;
    }
    printf("\n%-10s %-14s %-12s %-7s %-7s %-6s %-8s %-7s %-8s %-18s %-10s\n",
           "Station", "City", "Date", "TMin", "TMax", "Hum%", "Pres", "Rain", "PPM",
           "Condition", "AirQual");
    for (i = 0; i < count; i++)
    {
        const WeatherRecord_t *r = &records[i];
        printf("%-10s %-14s %-12s %-7.1f %-7.1f %-6.1f %-8.1f %-7.1f %-8.1f %-18s %-10s\n", r->stationId, r->city, r->date, r->tempMinC, r->tempMaxC,
        r->humidityPct, r->pressureHpa, r->rainfallMm, r->co2Ppm, conditionToString(r->condition), airQualityToString(r->airQuality));
    }
}
static int promptWeatherRecord(WeatherRecord_t *rec)
{
    memset(rec, 0, sizeof(*rec));
    if (!readStringLine("Station ID (e.g. IMD-PNQ): ", rec->stationId, sizeof(rec->stationId))) return 0;
    if (!readStringLine("City: ", rec->city, sizeof(rec->city))) return 0;
    if (!readStringLine("Date (YYYY-MM-DD): ", rec->date, sizeof(rec->date))) return 0;
    if (!readDoubleValue("Min Temperature (C): ", &rec->tempMinC)) return 0;
    if (!readDoubleValue("Max Temperature (C): ", &rec->tempMaxC)) return 0;
    if (!readDoubleValue("Humidity (%): ", &rec->humidityPct)) return 0;
    if (!readDoubleValue("Pressure (hPa): ", &rec->pressureHpa)) return 0;
    if (!readDoubleValue("Wind Speed (km/h): ", &rec->windSpeedKmph)) return 0;
    if (!readDoubleValue("Rainfall (mm): ", &rec->rainfallMm)) return 0;
    if (!readDoubleValue("CO2 / Gas (ppm): ", &rec->co2Ppm)) return 0;
    if (!readDoubleValue("UV Index (0-15): ", &rec->uvIndex)) return 0;
    return 1;
}
int main(void)
{
    WeatherRecord_t records[MAX_RECORDS];
    int count = 0;
    int running = 1;
    char choiceBuf[16];

    if (loadRecordsFromFile(DATA_FILE, records, &count, MAX_RECORDS) == STATUS_SUCCESS)
    {
        printf("Loaded %d satellite weather record(s) from %s.\n", count, DATA_FILE);
    } else
    {
        printf("Starting with empty dataset (could not load %s).\n", DATA_FILE);
    }

    while (running)
    {
        int choice = 0;
        printf("\n=== IMD Satellite Weather Report & Detection System ===\n");
        printf("1. View all station records\n");
        printf("2. Add new satellite weather record\n");
        printf("3. Search record by Station ID\n");
        printf("4. Update record by Station ID\n");
        printf("5. Delete record by Station ID\n");
        printf("6. Display summary & export IMD report\n");
        printf("7. Save data and exit\n");
        printf("8. Fetch live weather (Open-Meteo)\n");
        if (!readStringLine("Select option: ", choiceBuf, sizeof(choiceBuf)))
        {
            break;
        }
        choice = (int)strtol(choiceBuf, NULL, 10);
        if (choice == 1)
        {
            printAllRecords(records, count);
        }
        else if (choice == 2)
        {
            WeatherRecord_t rec;
            Status_t st;
            if (!promptWeatherRecord(&rec))
            {
                printf("Error: Invalid numeric/text input.\n");
                continue;
            }
            st = addWeatherRecord(records, &count, MAX_RECORDS, &rec);
            printf("%s\n", statusToString(st));
        }
        else if (choice == 3)
        {
            char id[MAX_STATION_LEN];
            int idx;
            if (readStringLine("Enter Station ID: ", id, sizeof(id)))
            {
                idx = findRecordByStationId(records, count, id);
                if (idx >= 0)
                {
                    printAllRecords(&records[idx], 1);
                } else
                {
                    printf("Station ID not found.\n");
                }
            }
        }
        else if (choice == 4)
        {
            char id[MAX_STATION_LEN];
            WeatherRecord_t rec;
            if (readStringLine("Enter Station ID to update: ", id, sizeof(id)) && promptWeatherRecord(&rec))
            {
                Status_t st = updateWeatherRecord(records, count, id, &rec);
                printf("%s\n", statusToString(st));
            }
            else
            {
                printf("Error: Invalid input.\n");
            }
        }
        else if (choice == 5)
        {
            char id[MAX_STATION_LEN];
            if (readStringLine("Enter Station ID to delete: ", id, sizeof(id)))
            {
                Status_t st = deleteWeatherRecord(records, &count, id);
                printf("%s\n", statusToString(st));
            }
        }
        else if (choice == 6)
        {
            WeatherSummary_t summary;
            Status_t st = calculateWeatherSummary(records, count, &summary);
            if (st == STATUS_SUCCESS)
            {
                printf("\nStations: %d | Min/Max Temp: %.1f / %.1f C | Avg Hum: %.1f%% | Rain: %.1f mm | Avg PPM: %.1f | Alerts: %d\n",
                summary.recordCount, summary.lowestTempC, summary.highestTempC,
                summary.avgHumidityPct, summary.totalRainfallMm,
                summary.avgCo2Ppm, summary.alertCount);
                st = exportImdReport(REPORT_FILE, records, count, &summary);
                printf("Report export to %s: %s\n", REPORT_FILE, statusToString(st));
            }
            else
            {
                printf("%s\n", statusToString(st));
            }
        }
        else if (choice == 7)
        {
            Status_t st = saveRecordsToFile(DATA_FILE, records, count);
            printf("Save to %s: %s\n", DATA_FILE, statusToString(st));
            running = 0;
        }
        else if (choice == 8)
        {
            double lat = 18.58;
            double lon = 73.81;
            WeatherRecord_t liveRec;
            Status_t st = fetchLiveWeatherRecord(lat, lon, "IMD-PCMC", "Pimpri-Chinchwad", &liveRec);
            if (st == STATUS_SUCCESS)
            {
                st = addWeatherRecord(records, &count, MAX_RECORDS, &liveRec);
                if (st == STATUS_ERR_DUPLICATE)
                {
                    st = updateWeatherRecord(records, count, liveRec.stationId, &liveRec);
                }
                if (st == STATUS_SUCCESS)
                {
                    int idx = findRecordByStationId(records, count, liveRec.stationId);
                    if (idx >= 0) {
                        printAllRecords(&records[idx], 1);
                    }
                }
            }
            printf("Live fetch status: %s\n", statusToString(st));
        }
        else
        {
            printf("Unsupported menu choice. Please enter 1-7.\n");
        }
    }
    return 0;
}
