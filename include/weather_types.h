#ifndef WEATHER_TYPES_H
#define WEATHER_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_RECORDS 100
#define MAX_STATION_LEN 32
#define MAX_CITY_LEN 48
#define MAX_DATE_LEN 16
#define MAX_LINE_LEN 256

#define MIN_TEMP_C -60.0
#define MAX_TEMP_C 60.0
#define MIN_HUMIDITY_PCT 0.0
#define MAX_HUMIDITY_PCT 100.0
#define MIN_PRESSURE_HPA 850.0
#define MAX_PRESSURE_HPA 1085.0
#define MIN_WIND_KMPH 0.0
#define MAX_WIND_KMPH 350.0
#define MIN_RAINFALL_MM 0.0
#define MAX_RAINFALL_MM 1500.0
#define MIN_PPM 0.0
#define MAX_PPM 5000.0
#define MIN_UV_INDEX 0.0
#define MAX_UV_INDEX 15.0

typedef enum {
    STATUS_SUCCESS = 0,
    STATUS_ERR_NULL_PTR = -1,
    STATUS_ERR_INVALID_INPUT = -2,
    STATUS_ERR_OUT_OF_RANGE = -3,
    STATUS_ERR_DUPLICATE = -4,
    STATUS_ERR_NOT_FOUND = -5,
    STATUS_ERR_FULL = -6,
    STATUS_ERR_EMPTY = -7,
    STATUS_ERR_FILE_OPEN = -8,
    STATUS_ERR_FILE_IO = -9
} Status_t;

typedef enum {
    COND_CLEAR = 0,
    COND_PARTLY_CLOUDY = 1,
    COND_OVERCAST = 2,
    COND_LIGHT_RAIN = 3,
    COND_HEAVY_RAIN = 4,
    COND_THUNDERSTORM = 5,
    COND_FOG = 6,
    COND_HEATWAVE = 7
} WeatherCondition_t;

typedef enum {
    AIR_GOOD = 0,
    AIR_MODERATE = 1,
    AIR_POOR = 2,
    AIR_VERY_POOR = 3,
    AIR_SEVERE = 4
} AirQualityLevel_t;

typedef struct {
    char stationId[MAX_STATION_LEN];
    char city[MAX_CITY_LEN];
    char date[MAX_DATE_LEN];
    double tempMinC;
    double tempMaxC;
    double humidityPct;
    double pressureHpa;
    double windSpeedKmph;
    double rainfallMm;
    double co2Ppm;
    double uvIndex;
    WeatherCondition_t condition;
    AirQualityLevel_t airQuality;
} WeatherRecord_t;

typedef struct {
    int recordCount;
    double avgTempMinC;
    double avgTempMaxC;
    double lowestTempC;
    double highestTempC;
    double avgHumidityPct;
    double totalRainfallMm;
    double avgCo2Ppm;
    double maxCo2Ppm;
    int alertCount;
} WeatherSummary_t;

#ifdef __cplusplus
}
#endif

#endif /* WEATHER_TYPES_H */
