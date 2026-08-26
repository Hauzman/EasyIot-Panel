#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "panel_portal_form.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static bool parse(const char *body, panel_portal_credentials_t *credentials)
{
    return panel_portal_parse_form(body, std::strlen(body), credentials);
}

int main()
{
    panel_portal_credentials_t credentials{};
    require(parse("ssid=Office+WiFi&password=test%21pass", &credentials),
            "valid encoded credentials must parse");
    require(std::strcmp(credentials.ssid, "Office WiFi") == 0,
            "plus must decode as a space");
    require(std::strcmp(credentials.password, "test!pass") == 0,
            "percent encoding must decode");
    panel_portal_clear_credentials(&credentials);
    for (unsigned char byte : credentials.password)
        require(byte == 0, "credential clearing must erase password storage");

    require(parse("password=&ssid=OpenNet", &credentials),
            "an open network may use an empty password");
    require(credentials.password[0] == '\0',
            "empty password must remain empty");
    require(parse("ssid=OpenNet", &credentials),
            "password field may be absent for an open network");
    require(!parse("password=value", &credentials),
            "missing SSID must fail");
    require(!parse("ssid=&password=value", &credentials),
            "empty SSID must fail");
    require(!parse("ssid=one&ssid=two", &credentials),
            "duplicate SSID must fail");
    require(!parse("ssid=one&password=a&password=b", &credentials),
            "duplicate password must fail");
    require(!parse("ssid=bad%2", &credentials),
            "truncated percent encoding must fail");
    require(!parse("ssid=bad%GG", &credentials),
            "invalid percent encoding must fail");
    require(!parse("ssid=bad%00name", &credentials),
            "embedded NUL must fail");

    const std::string long_ssid = "ssid=" + std::string(33, 's');
    require(!panel_portal_parse_form(long_ssid.c_str(), long_ssid.size(),
                                     &credentials),
            "overlong SSID must fail");
    const std::string long_password =
        "ssid=ok&password=" + std::string(65, 'p');
    require(!panel_portal_parse_form(long_password.c_str(),
                                     long_password.size(), &credentials),
            "overlong password must fail");
    const std::string oversized(PANEL_PORTAL_FORM_MAX + 1, 'x');
    std::memset(&credentials, 0x5a, sizeof(credentials));
    require(!panel_portal_parse_form(oversized.c_str(), oversized.size(),
                                     &credentials),
            "oversized form must fail before parsing");
    for (unsigned char byte : credentials.password)
        require(byte == 0, "rejected input must erase prior password storage");
    std::memset(&credentials, 0x5a, sizeof(credentials));
    require(!panel_portal_parse_form(nullptr, 1, &credentials),
            "null input must fail");
    for (unsigned char byte : credentials.password)
        require(byte == 0, "null input must erase prior password storage");
    return 0;
}
