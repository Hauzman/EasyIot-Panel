#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "panel_device_metadata.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    require(panel_device_host_is_ipv4("192.168.2.113"),
            "a normal IPv4 endpoint must be classified as IP");
    require(panel_device_host_is_ipv4("0.0.0.0") &&
                panel_device_host_is_ipv4("255.255.255.255"),
            "IPv4 boundary octets must be accepted for display classification");
    require(!panel_device_host_is_ipv4("256.1.1.1") &&
                !panel_device_host_is_ipv4("192.168.1") &&
                !panel_device_host_is_ipv4("board.local") &&
                !panel_device_host_is_ipv4("192.168.1.1.local"),
            "invalid or named endpoints must not be labelled IP");

    char text[160]{};
    require(panel_device_metadata_format("192.168.2.113", 80, "v9.194",
                                         true, text, sizeof(text)) &&
                std::strcmp(text, "FW v9.194  |  IP 192.168.2.113") == 0,
            "current discovered firmware and numeric IP must be explicit");
    require(panel_device_metadata_format("office-board.local", 8080,
                                         "v9.198", false, text,
                                         sizeof(text)) &&
                std::strcmp(text,
                            "FW v9.198 last verified  |  "
                            "Hostname office-board.local:8080") == 0,
            "saved firmware and nonstandard hostname port must be qualified");
    require(panel_device_metadata_format("192.0.2.10", 80, "", false,
                                         text, sizeof(text)) &&
                std::strcmp(text, "FW unknown  |  IP 192.0.2.10") == 0,
            "migrated records without firmware must remain truthful");
    char too_small[8]{};
    require(!panel_device_metadata_format("192.0.2.10", 80, "v9.194",
                                          true, too_small,
                                          sizeof(too_small)),
            "metadata formatting must report truncation");
    require(!panel_device_metadata_format("", 80, "v9.194", true, text,
                                          sizeof(text)) &&
                !panel_device_metadata_format("192.0.2.10", 0, "v9.194",
                                              true, text, sizeof(text)),
            "unusable endpoints must fail closed");
    return 0;
}
