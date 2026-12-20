#ifndef FILE_HANDLER_H
#define FILE_HANDLER_H
#include "weather_types.h"
#ifdef __cplusplus
extern "C"
{
    #endif
    Status_t loadRecordsFromFile(const char *filepath, WeatherRecord_t *records, int *count, int maxCount);
    Status_t saveRecordsToFile(const char *filepath, const WeatherRecord_t *records, int count);
    #ifdef __cplusplus
}
#endif
#endif