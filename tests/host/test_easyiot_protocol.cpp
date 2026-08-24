#include <cassert>
#include <string>
#include "easyiot_protocol.h"

int main()
{
    assert(easyiot_config_payload_kind(nullptr, 0) ==
           EASYIOT_CONFIG_PAYLOAD_EMPTY);
    assert(easyiot_config_payload_kind(" \r\n\t", 4) ==
           EASYIOT_CONFIG_PAYLOAD_EMPTY);
    assert(easyiot_config_payload_kind("  {\"ok\":true}", 13) ==
           EASYIOT_CONFIG_PAYLOAD_JSON_OBJECT);
    assert(easyiot_config_payload_kind("<!doctype html>", 15) ==
           EASYIOT_CONFIG_PAYLOAD_OTHER);

    const std::string valid = R"({"chipId":"device-1","nodeId":"office","unknown":true,"features":[
      {"group":"ACTUATOR","id":"relay-1","name":"Desk","family":"SWITCH","driver":"SWITCH_PUSH","state":100},
      {"group":"ACTUATOR","id":"light-1","name":"Ceiling","family":"LIGHT","driver":"LIGHT_PUSH","state":0},
      {"group":"ACTUATOR","id":"legacy-light","name":"Legacy","family":"LIGTH","driver":"LIGHT_LATCH","state":100},
      {"group":"SENSOR","id":"temp-1","name":"Temperature","family":"CLIMATE","driver":"TEMPERATURE","state":"22.5"},
      {"group":"ACTUATOR","id":"cover-1","name":"Blind","family":"CLIMATE","driver":"COVER_DUAL_PUSH","state":50}]})";
    easyiot_config_t config{};
    assert(easyiot_parse_config(valid.data(), valid.size(), &config) == EASYIOT_PARSE_OK);
    assert(config.feature_count == 5);
    assert(std::string(config.features[0].id) == "relay-1");
    assert(config.features[0].milestone_binary_control);
    assert(config.features[1].milestone_binary_control);
    assert(config.features[2].milestone_binary_control);
    assert(!config.features[3].milestone_binary_control);
    assert(!config.features[4].milestone_binary_control);

    const std::string garden = R"({"chipId":"garden-board","nodeId":"garden","features":[
      {"group":"ACTUATOR","id":"valve-1","name":"Valve 1","family":"GARDEN","driver":"GARDEN_VALVE","state":0},
      {"group":"ACTUATOR","id":"valve-2","name":"Valve 2","family":"GARDEN","driver":"GARDEN_VALVE","state":100},
      {"group":"ACTUATOR","id":"valve-3","name":"Valve 3","family":"GARDEN","driver":"GARDEN_VALVE","state":0},
      {"group":"ACTUATOR","id":"valve-4","name":"Valve 4","family":"GARDEN","driver":"GARDEN_VALVE","state":100}]})";
    assert(easyiot_parse_config(garden.data(), garden.size(), &config) ==
           EASYIOT_PARSE_OK);
    assert(config.feature_count == 4);
    for (size_t index = 0; index < config.feature_count; ++index)
        assert(config.features[index].milestone_binary_control);

    const std::string duplicate = R"({"chipId":"d","nodeId":"n","features":[
      {"group":"ACTUATOR","id":"same","name":"A","family":"SWITCH","driver":"X","state":0},
      {"group":"SENSOR","id":"same","name":"B","family":"SENSOR","driver":"Y"}]})";
    assert(easyiot_parse_config(duplicate.data(), duplicate.size(), &config) == EASYIOT_PARSE_DUPLICATE_ID);
    const std::string missing = R"({"chipId":"d","nodeId":"n","features":[
      {"group":"ACTUATOR","name":"A","family":"SWITCH","driver":"X","state":0}]})";
    assert(easyiot_parse_config(missing.data(), missing.size(), &config) == EASYIOT_PARSE_INVALID_SCHEMA);
    const std::string trailing = R"({"chipId":"d","nodeId":"n","features":[]}x)";
    assert(easyiot_parse_config(trailing.data(), trailing.size(), &config) == EASYIOT_PARSE_MALFORMED_JSON);
    std::string deep(17, '['); deep.append(17, ']');
    assert(easyiot_parse_config(deep.data(), deep.size(), &config) == EASYIOT_PARSE_TOO_DEEP);
    std::string oversized(EASYIOT_CONFIG_MAX_BYTES + 1, ' ');
    assert(easyiot_parse_config(oversized.data(), oversized.size(), &config) == EASYIOT_PARSE_TOO_LARGE);

    const std::string long_id = std::string("{\"chipId\":\"d\",\"nodeId\":\"n\",\"features\":[{") +
        "\"group\":\"ACTUATOR\",\"id\":\"" + std::string(24, 'x') +
        "\",\"name\":\"A\",\"family\":\"SWITCH\",\"driver\":\"X\",\"state\":0}]}";
    assert(easyiot_parse_config(long_id.data(), long_id.size(), &config) == EASYIOT_PARSE_FIELD_TOO_LONG);

    std::string too_many = "{\"chipId\":\"d\",\"nodeId\":\"n\",\"features\":[";
    for (int index = 0; index < EASYIOT_FEATURE_MAX + 1; ++index) {
        if (index) too_many += ',';
        too_many += "{\"group\":\"SENSOR\",\"id\":\"s" + std::to_string(index) +
                    "\",\"name\":\"S\",\"family\":\"SENSOR\",\"driver\":\"X\"}";
    }
    too_many += "]}";
    assert(easyiot_parse_config(too_many.data(), too_many.size(), &config) == EASYIOT_PARSE_TOO_MANY_FEATURES);
}
