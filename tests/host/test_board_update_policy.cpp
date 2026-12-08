#include "panel_board_update_policy.hpp"

#include <cassert>
#include <string>

namespace update = panel_board_update;

int main()
{
    update::State s;
    constexpr char id[] = "board-a";
    constexpr char mcu[] = "ESP8266";
    assert(!update::active(s));
    assert(!update::begin(s, "", "9.248", mcu, "9.249", 100));
    assert(!update::begin(s, std::string(33, 'a').c_str(), "9.248", mcu, "9.249", 100));
    assert(!update::begin(s, id, "9.248", "", "9.249", 100));
    assert(!update::begin(s, id, "9.248", "unknown", "9.249", 100));
    assert(!update::begin(s, id, "9.248", mcu, "9.248", 100));
    assert(!update::begin(s, id, "9.248", mcu, "9.247", 100));
    assert(!update::begin(s, id, "9.248", mcu, "10.0000000000.0000000000", 100));
    assert(!update::begin(s, id, "9.248", mcu, "9.249", -1));
    assert(update::begin(s, id, "9.248", mcu, "9.249", 100));
    const uint32_t first = s.attempt;
    assert(update::active(s) && s.phase == update::Phase::requested);
    assert(!update::begin(s, "board-b", "9.248", mcu, "9.249", 101));
    update::observe(s, id, "9.249", mcu, 150, 151);
    update::dispatched(s, first + 1, update::Dispatch::accepted, 200);
    update::dispatched(s, first, update::Dispatch::accepted, 99);
    assert(s.phase == update::Phase::requested);

    update::dispatched(s, first, update::Dispatch::accepted, 200);
    assert(s.phase == update::Phase::updating);
    update::observe(s, id, "9.249", mcu, 199, 205);
    update::observe(s, id, "9.249", mcu, 200, 205);
    update::observe(s, id, "9.249", mcu, 301, 300);
    update::observe(s, "board-b", "9.249", mcu, 250, 300);
    update::observe(s, id, "9.249", "ESP8266-HAN", 250, 300);
    update::observe(s, id, "", mcu, 250, 300);
    update::observe(s, id, "9.248", mcu, 199, 300);
    assert(!s.other_version_observed);
    update::observe(s, id, "9.248", mcu, 250, 300);
    assert(s.other_version_observed);
    update::observe(s, id, "9.250", mcu, 250, 300);
    update::observe(s, id, "9.249.0", mcu, 250, 300);
    update::dispatched(s, first, update::Dispatch::rejected, 205);
    assert(s.phase == update::Phase::updating);
    update::observe(s, id, "9.249", mcu, 250, 300);
    assert(!update::active(s) && s.phase == update::Phase::updated);
    update::tick(s, INT64_MAX);
    assert(s.phase == update::Phase::updated);

    // A lost response leaves the operation pending. Verify by reading the
    // target firmware, including when a powered-off board comes back late.
    assert(update::begin(s, id, "9.249", mcu, "9.250", 500));
    assert(!s.other_version_observed);
    update::dispatched(s, s.attempt, update::Dispatch::uncertain, 510);
    assert(update::active(s) && s.phase == update::Phase::unconfirmed);
    assert(!update::begin(s, id, "9.249", mcu, "9.250", 520));
    const int64_t deadline = 510 + update::verification_timeout_us;
    update::tick(s, deadline - 1);
    assert(update::active(s));
    update::tick(s, deadline);
    assert(s.phase == update::Phase::timed_out && !update::active(s));
    update::observe(s, id, "9.250", mcu, deadline + 1, deadline + 10);
    assert(s.phase == update::Phase::updated);

    assert(update::begin(s, id, "9.248", mcu, "9.249", deadline + 30));
    const uint32_t rejected = s.attempt;
    update::dispatched(s, rejected, update::Dispatch::rejected, deadline + 40);
    update::observe(s, id, "9.249", mcu, deadline + 50, deadline + 60);
    assert(s.phase == update::Phase::rejected);

    const int64_t queued = deadline + 100;
    assert(update::begin(s, id, "9.248", mcu, "9.249", queued));
    const uint32_t expired = s.attempt;
    update::tick(s, queued + update::request_timeout_us - 1);
    assert(s.phase == update::Phase::requested);
    update::tick(s, queued + update::request_timeout_us);
    assert(s.phase == update::Phase::timed_out);
    update::observe(s, id, "9.249", mcu, queued + 1, queued + update::request_timeout_us);
    assert(s.phase == update::Phase::timed_out);
    const int64_t retry = queued + update::request_timeout_us + 1;
    assert(update::begin(s, id, "9.248", mcu, "9.249", retry));
    update::dispatched(s, expired, update::Dispatch::uncertain, retry);
    assert(s.phase == update::Phase::requested && s.attempt != expired);
    update::dispatched(s, s.attempt, update::Dispatch::uncertain, retry + 1);
    update::observe(s, id, "9.249", mcu, queued + 1, retry + 3);
    assert(s.phase == update::Phase::unconfirmed);
    update::observe(s, id, "9.249", mcu, retry + 2, retry + 3);
    assert(s.phase == update::Phase::updated);

    // A worker can record its reply before a stalled UI receives it. If the
    // user hasn't started another attempt, the original dispatch time stands.
    const int64_t last = retry + 20;
    assert(update::begin(s, id, "9.249", mcu, "9.250", last));
    update::tick(s, last + update::request_timeout_us);
    update::dispatched(s, s.attempt, update::Dispatch::accepted, last + 10);
    assert(s.phase == update::Phase::updating);
    update::observe(s, id, "9.250", mcu, last + 11, last + update::request_timeout_us + 1);
    assert(s.phase == update::Phase::updated);
}
