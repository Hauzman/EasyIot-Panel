#include "easyiot_protocol.h"

#include <string.h>

bool easyiot_feature_is_climate_sensor(const easyiot_feature_t *feature)
{
    if (!feature || feature->kind != EASYIOT_FEATURE_SENSOR ||
        strcmp(feature->family, "CLIMATE") != 0)
        return false;
    return strcmp(feature->driver, "DHT_11") == 0 ||
           strcmp(feature->driver, "DHT_21") == 0 ||
           strcmp(feature->driver, "DHT_22") == 0 ||
           strcmp(feature->driver, "SHT4X") == 0 ||
           strcmp(feature->driver, "DS18B20") == 0;
}
