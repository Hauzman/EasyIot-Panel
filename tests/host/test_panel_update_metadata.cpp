#include "panel_board_catalog.hpp"

#include <cassert>
#include <string>

namespace {
std::string firmware_asset(const std::string &version)
{
    return "{\"state\":\"uploaded\",\"name\":\"ONOFRE_EASYIOT_PANEL_" +
           version + "_2026-12-07.bin\"}";
}

std::string release_with_assets(const std::string &assets,
                                const char *tag = "v0.3.3",
                                bool draft = false)
{
    return std::string("[{\"tag_name\":\"") + tag +
           "\",\"prerelease\":true,\"draft\":" + (draft ? "true" : "false") +
           ",\"assets\":[" + assets + "]}]";
}

panel_update_result_t parse(const std::string &payload,
                            const char *installed = "0.3.3+51")
{
    return panel_update_parse_release(payload.data(), payload.size(), installed);
}
}

int main()
{
    char latest[PANEL_UPDATE_VERSION_SIZE];
    const std::string board_version = " 9.249\r\n";
    assert(panel_board_release_parse(board_version.data(), board_version.size(), latest));
    assert(std::string(latest) == "9.249");
    assert(panel_board_release_newer(latest, "9.248"));
    assert(panel_board_release_newer("9.100", "9.99"));
    assert(!panel_board_release_newer("9.249", "9.249.0"));
    assert(!panel_board_release_newer("9.249", "10.1"));
    assert(!panel_board_release_newer("9.249", "unknown"));
    // Before saving, an ESP8266 scan may be either a normal or a HAN build.
    static const char *releases[panel_board_catalog::count] = {};
    auto lookup = [](size_t index) { return releases[index]; };
    auto discovery = [&](const char *mcu) {
        return panel_board_catalog::discovery_offer("9.248", mcu, lookup);
    };
    releases[panel_board_catalog::find("ESP8266")] = "9.249";
    const auto han = panel_board_catalog::find("ESP8266-HAN");
    assert(!discovery("ESP8266"));
    releases[han] = "9.248";
    assert(!discovery("ESP8266"));
    releases[han] = "9.250";
    assert(discovery("ESP8266") && discovery("ESP8266-HAN"));
    assert(!discovery("ESP") && !discovery("") && !discovery(nullptr));
    assert(!discovery("ESP32"));
    assert(!panel_board_catalog::discovery_offer("unknown", "ESP8266", lookup));
    for (auto &entry : releases) entry = "9.249";
    assert(discovery("ESP32"));
    releases[panel_board_catalog::find("ESP32-C6-DEYE-8M")] = nullptr;
    assert(!discovery("ESP32") && !discovery("ESP32-C6"));
    assert(discovery("ESP32-C3"));

    const std::string invalid_releases[] = {
        "", " ", "9", "9.", "9.249-beta", "9.249.0.0.1", "9.249 text", "<html>",
        "4294967296.1", std::string("9.249\0bad", 9), std::string(100, '9')
    };
    for (const auto &body : invalid_releases) {
        assert(!panel_board_release_parse(body.data(), body.size(), latest));
        assert(!latest[0]);
    }

    const std::string published = release_with_assets(
        "{\"state\":\"uploaded\",\"name\":\"BUILD_INFO.txt\"}," +
        firmware_asset("0.3.3+46"));
    const std::string ota = R"({"state":"uploaded","name":"EasyIot-Panel_0.3.3+52.ota","browser_download_url":"https://example.test/firmware.ota"})";
    auto offer = parse(release_with_assets(ota));
    assert(offer.state == PANEL_UPDATE_NEWER && offer.asset_url[0] && offer.preview);
    assert(parse(release_with_assets(ota + "," + ota)).state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(ota + "," + firmware_asset("0.3.3+53"))).state ==
           PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(ota), "0.3.3+53").state == PANEL_UPDATE_AHEAD);
    assert(!panel_update_is_newer("0.3.3+51", "0.3.3+52"));
    assert(!panel_update_is_newer("0.3.3+52", "0.3.3+52"));
    assert(panel_update_is_newer("0.3.4+1", "0.3.3+52"));
    const panel_update_result_t ahead = parse(published);
    assert(ahead.state == PANEL_UPDATE_AHEAD);
    assert(std::string(ahead.version) == "0.3.3+46");
    assert(ahead.preview);
    assert(parse(published, "0.3.3+46").state == PANEL_UPDATE_CURRENT);
    assert(parse(published, "0.3.3+9").state == PANEL_UPDATE_NEWER);
    assert(parse(published, "0.3.4+1").state == PANEL_UPDATE_AHEAD);
    assert(parse(published, "0.3.2+999").state == PANEL_UPDATE_NEWER);
    assert(parse(release_with_assets(firmware_asset("0.3.4+1"), "v0.3.4"))
               .state == PANEL_UPDATE_NEWER);
    assert(parse(published + " \n").state == PANEL_UPDATE_AHEAD);
    assert(parse("[]").state == PANEL_UPDATE_NO_RELEASE);
    assert(parse(release_with_assets("")).state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(firmware_asset("0.3.4+46")))
               .state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(firmware_asset("0.3.3+4294967296")))
               .state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(firmware_asset("0.3.3+46"), "v0.3.3", true))
               .state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(release_with_assets(firmware_asset("0.3.3+46") + "," +
                                    firmware_asset("0.3.3+47")))
               .state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(published + "garbage").state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(published + '\0').state == PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(std::string(20, '[') + std::string(20, ']')).state ==
           PANEL_UPDATE_INVALID_RELEASE);
    assert(parse(std::string(PANEL_UPDATE_MAX_RESPONSE + 1, ' ')).state ==
           PANEL_UPDATE_INVALID_RELEASE);
}
