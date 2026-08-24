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
    return 0;
}
