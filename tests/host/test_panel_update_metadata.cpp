#include "panel_updates.h"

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
    const std::string published = release_with_assets(
        "{\"state\":\"uploaded\",\"name\":\"BUILD_INFO.txt\"}," +
        firmware_asset("0.3.3+46"));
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
