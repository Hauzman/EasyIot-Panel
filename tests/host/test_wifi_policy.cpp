#include <cassert>
#include <cstdint>

#include "wifi_policy.h"

int main()
{
    assert(wifi_policy_backoff_ms(0, 0) == 1000);
    assert(wifi_policy_backoff_ms(0, 500) == 1500);
    assert(wifi_policy_backoff_ms(1, 0) == 2000);
    assert(wifi_policy_backoff_ms(4, 0) == 16000);
    assert(wifi_policy_backoff_ms(5, 0) == 30000);
    assert(wifi_policy_backoff_ms(20, UINT32_MAX) == 30000);

    assert(wifi_policy_is_auth_failure(2));
    assert(wifi_policy_is_auth_failure(15));
    assert(wifi_policy_is_auth_failure(202));
    assert(wifi_policy_is_auth_failure(204));
    assert(!wifi_policy_is_auth_failure(200));
    assert(!wifi_policy_is_auth_failure(201));
    assert(!wifi_policy_is_auth_failure(203));

    assert(!wifi_policy_auth_failure_is_terminal(2, false, 1));
    assert(!wifi_policy_auth_failure_is_terminal(2, false, 2));
    assert(wifi_policy_auth_failure_is_terminal(2, false, 3));
    assert(wifi_policy_auth_failure_is_terminal(2, false, UINT8_MAX));
    assert(!wifi_policy_auth_failure_is_terminal(2, true, 1));
    assert(!wifi_policy_auth_failure_is_terminal(2, true, 2));
    assert(wifi_policy_auth_failure_is_terminal(2, true, 3));
    assert(!wifi_policy_auth_failure_is_terminal(202, false, 1));
    assert(wifi_policy_auth_failure_is_terminal(202, false, 2));
    assert(wifi_policy_auth_failure_is_terminal(202, true, 1));
    assert(!wifi_policy_auth_failure_is_terminal(15, false, 1));
    assert(wifi_policy_auth_failure_is_terminal(15, false, 2));
    assert(wifi_policy_auth_failure_is_terminal(15, true, 1));
    assert(!wifi_policy_auth_failure_is_terminal(204, false, 1));
    assert(wifi_policy_auth_failure_is_terminal(204, false, 2));
    assert(wifi_policy_auth_failure_is_terminal(204, true, 1));
    assert(!wifi_policy_auth_failure_is_terminal(202, true, 0));
    assert(!wifi_policy_auth_failure_is_terminal(200, true, 9));
    for (uint32_t reason = 0; reason <= UINT16_MAX; ++reason) {
        const bool recognized = reason == 2 || reason == 15 ||
                                reason == 202 || reason == 204;
        assert(wifi_policy_is_auth_failure(static_cast<uint16_t>(reason)) ==
               recognized);
        if (!recognized) {
            assert(!wifi_policy_auth_failure_is_terminal(
                static_cast<uint16_t>(reason), false, UINT8_MAX));
            assert(!wifi_policy_auth_failure_is_terminal(
                static_cast<uint16_t>(reason), true, UINT8_MAX));
        }
    }

    assert(!wifi_policy_retry_should_scan_saved(false, 0, 0));
    assert(!wifi_policy_retry_should_scan_saved(true, 0, UINT32_MAX));
    assert(wifi_policy_retry_should_scan_saved(false, 1, 0));
    assert(wifi_policy_retry_should_scan_saved(false, 4, UINT32_MAX));
    assert(!wifi_policy_retry_should_scan_saved(true, 1, 0));
    assert(!wifi_policy_retry_should_scan_saved(true, 1, UINT32_MAX));
    assert(!wifi_policy_retry_should_scan_saved(true, 2, 0));
    assert(!wifi_policy_retry_should_scan_saved(true, 4, 1));
    assert(wifi_policy_retry_should_scan_saved(true, 2, 2));
    assert(wifi_policy_retry_should_scan_saved(true, 4, UINT32_MAX));

    assert(wifi_policy_next_scan_generation(0) == 1);
    assert(wifi_policy_next_scan_generation(41) == 42);
    assert(wifi_policy_next_scan_generation(UINT32_MAX) == 1);
    assert(!wifi_policy_scan_result_is_current(0, 0));
    assert(wifi_policy_scan_result_is_current(7, 7));
    assert(!wifi_policy_scan_result_is_current(7, 8));

    assert(wifi_policy_network_id(nullptr) == 0);
    assert(wifi_policy_network_id("") == 0);
    const uint64_t office = wifi_policy_network_id("office-network");
    const uint64_t home = wifi_policy_network_id("home-network");
    assert(office != 0 && home != 0 && office != home);
    assert(wifi_policy_network_id("office-network") == office);
    assert(wifi_policy_can_forget_network(home, home, "home-network"));
    assert(!wifi_policy_can_forget_network(home, office, "office-network"));
    assert(!wifi_policy_can_forget_network(home, home, "office-network"));
    assert(!wifi_policy_can_forget_network(home, 0, "home-network"));
    assert(!wifi_policy_can_forget_network(home, home, nullptr));
    assert(!wifi_policy_can_forget_network(0, 0, nullptr));
    return 0;
}
