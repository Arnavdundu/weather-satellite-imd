#include <gtest/gtest.h>
#include "validation.h"
#include "weather_record.h"
#include "report.h"

static WeatherRecord_t makeSampleRecord(const char *id, double tMin, double tMax, double hum, double pres, double wind, double rain, double ppm, double uv) {
    WeatherRecord_t r = {};
    snprintf(r.stationId, sizeof(r.stationId), "%s", id);
    snprintf(r.city, sizeof(r.city), "Pune");
    snprintf(r.date, sizeof(r.date), "2026-12-18");
    r.tempMinC = tMin;
    r.tempMaxC = tMax;
    r.humidityPct = hum;
    r.pressureHpa = pres;
    r.windSpeedKmph = wind;
    r.rainfallMm = rain;
    r.co2Ppm = ppm;
    r.uvIndex = uv;
    return r;
}
TEST(ValidationTests, ValidStationIdPasses)
{
    EXPECT_EQ(validateStationId("IMD-PNQ"), STATUS_SUCCESS);
}
TEST(ValidationTests, NullStationIdFails)
{
    EXPECT_EQ(validateStationId(nullptr), STATUS_ERR_NULL_PTR);
}
TEST(ValidationTests, ShortStationIdFails)
{
    EXPECT_EQ(validateStationId("IN"), STATUS_ERR_INVALID_INPUT);
}
TEST(ValidationTests, TemperatureMinGreaterThanMaxFails)
{
    EXPECT_EQ(validateTemperatureRange(35.0, 20.0), STATUS_ERR_INVALID_INPUT);
}
TEST(ValidationTests, HumidityBoundaryValuesPass)
{
    EXPECT_EQ(validateHumidity(0.0), STATUS_SUCCESS);
    EXPECT_EQ(validateHumidity(100.0), STATUS_SUCCESS);
}
TEST(ValidationTests, HumidityOutOfRangeFails)
{
    EXPECT_EQ(validateHumidity(105.0), STATUS_ERR_OUT_OF_RANGE);
}
TEST(WeatherRecordTests, AddAndFindRecordSucceeds)
{
    WeatherRecord_t list[5] = {};
    int count = 0;
    WeatherRecord_t rec = makeSampleRecord("IMD-PNQ", 14.0, 31.0, 58.0, 1012.0, 12.0, 0.0, 420.0, 6.0);
    EXPECT_EQ(addWeatherRecord(list, &count, 5, &rec), STATUS_SUCCESS);
    EXPECT_EQ(count, 1);
    EXPECT_EQ(findRecordByStationId(list, count, "IMD-PNQ"), 0);
}
TEST(WeatherRecordTests, DuplicateStationIdRejected)
{
    WeatherRecord_t list[5] = {};
    int count = 0;
    WeatherRecord_t rec = makeSampleRecord("IMD-MUM", 22.0, 32.0, 78.0, 1010.0, 18.0, 10.0, 550.0, 7.0);
    ASSERT_EQ(addWeatherRecord(list, &count, 5, &rec), STATUS_SUCCESS);
    EXPECT_EQ(addWeatherRecord(list, &count, 5, &rec), STATUS_ERR_DUPLICATE);
}
TEST(WeatherRecordTests, ClassifyAirQualityBoundaries)
{
    EXPECT_EQ(classifyAirQuality(450.0), AIR_GOOD);
    EXPECT_EQ(classifyAirQuality(700.0), AIR_MODERATE);
    EXPECT_EQ(classifyAirQuality(1200.0), AIR_VERY_POOR);
    EXPECT_EQ(classifyAirQuality(2500.0), AIR_SEVERE);
}
TEST(WeatherRecordTests, DetermineWeatherConditions)
{
    EXPECT_EQ(determineWeatherCondition(42.0, 30.0, 0.0, 10.0), COND_HEATWAVE);
    EXPECT_EQ(determineWeatherCondition(28.0, 88.0, 80.0, 45.0), COND_THUNDERSTORM);
    EXPECT_EQ(determineWeatherCondition(27.0, 40.0, 0.0, 8.0), COND_CLEAR);
}
TEST(ReportTests, SummaryCalculationsCorrect)
{
    WeatherRecord_t list[2] = {};
    int count = 0;
    WeatherRecord_t r1 = makeSampleRecord("IMD-01", 15.0, 30.0, 50.0, 1012.0, 10.0, 5.0, 400.0, 5.0);
    WeatherRecord_t r2 = makeSampleRecord("IMD-02", 25.0, 42.0, 70.0, 1004.0, 20.0, 15.0, 2100.0, 9.0);
    ASSERT_EQ(addWeatherRecord(list, &count, 2, &r1), STATUS_SUCCESS);
    ASSERT_EQ(addWeatherRecord(list, &count, 2, &r2), STATUS_SUCCESS);

    WeatherSummary_t summary = {};
    EXPECT_EQ(calculateWeatherSummary(list, count, &summary), STATUS_SUCCESS);
    EXPECT_EQ(summary.recordCount, 2);
    EXPECT_DOUBLE_EQ(summary.lowestTempC, 15.0);
    EXPECT_DOUBLE_EQ(summary.highestTempC, 42.0);
    EXPECT_DOUBLE_EQ(summary.totalRainfallMm, 20.0);
    EXPECT_EQ(summary.alertCount, 1);
}
TEST(ReportTests, SummaryOnEmptyCollectionFails)
{
    WeatherRecord_t list[1] = {};
    WeatherSummary_t summary = {};
    EXPECT_EQ(calculateWeatherSummary(list, 0, &summary), STATUS_ERR_EMPTY);
}