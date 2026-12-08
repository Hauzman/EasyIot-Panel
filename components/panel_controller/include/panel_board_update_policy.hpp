#pragma once

#include <cstring>

#include "easyiot_protocol.h"
#include "easyiot_session.h"
#include "panel_board_catalog.hpp"

namespace panel_board_update {

enum class Phase { idle, requested, updating, unconfirmed, updated, rejected, timed_out };
enum class Dispatch { accepted, uncertain, rejected };

constexpr int64_t request_timeout_us = 180LL * 1000000;
constexpr int64_t verification_timeout_us = 300LL * 1000000;

struct State {
    Phase phase = Phase::idle;
    uint32_t attempt = 0;
    char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1]{};
    char variant[sizeof(easyiot_board_firmware_t::variant)]{};
    char target[sizeof(easyiot_board_firmware_t::installed)]{};
    bool other_version_observed = false;
    int64_t requested_us = 0;
    int64_t dispatched_us = -1;
};

inline bool active(const State &state)
{
    return state.phase == Phase::requested || state.phase == Phase::updating ||
           state.phase == Phase::unconfirmed;
}

inline bool begin(State &state, const char *id, const char *installed, const char *variant,
                  const char *target, int64_t now_us)
{
    if (active(state) || now_us < 0 || !id || !id[0] ||
        strnlen(id, sizeof(state.hardware_id)) == sizeof(state.hardware_id) ||
        !variant || panel_board_catalog::find(variant) == panel_board_catalog::count ||
        std::strlen(variant) >= sizeof(state.variant) ||
        !target || strnlen(target, sizeof(state.target)) == sizeof(state.target) ||
        !panel_board_release_newer(target, installed)) return false;

    State next{};
    next.phase = Phase::requested;
    next.attempt = state.attempt + 1;
    if (!next.attempt) next.attempt = 1;
    std::strcpy(next.hardware_id, id);
    std::strcpy(next.variant, variant);
    std::strcpy(next.target, target);
    next.requested_us = now_us;
    state = next;
    return true;
}

inline void dispatched(State &state, uint32_t attempt, Dispatch result, int64_t now_us)
{
    // A delayed worker notification may arrive after the queue timeout. An
    // explicit retry has a new attempt number, so it cannot consume it.
    const bool awaiting_result = state.phase == Phase::requested ||
        (state.phase == Phase::timed_out && state.dispatched_us < 0);
    if (!awaiting_result || state.attempt != attempt || now_us < state.requested_us) return;
    state.dispatched_us = now_us;
    switch (result) {
    case Dispatch::accepted: state.phase = Phase::updating; break;
    case Dispatch::uncertain: state.phase = Phase::unconfirmed; break;
    case Dispatch::rejected: state.phase = Phase::rejected; break;
    }
}

inline void tick(State &state, int64_t now_us)
{
    if (!active(state)) return;
    const bool waiting_for_dispatch = state.phase == Phase::requested;
    const int64_t since = waiting_for_dispatch ? state.requested_us : state.dispatched_us;
    const int64_t limit = waiting_for_dispatch ? request_timeout_us : verification_timeout_us;
    if (now_us >= since && now_us - since >= limit) state.phase = Phase::timed_out;
}

// Only an authenticated /config GET supplies this timestamp, taken when the
// request started. Re-reading an old cached response cannot advance an update.
inline void observe(State &state, const char *id, const char *installed, const char *variant,
                    int64_t config_started_us, int64_t now_us)
{
    tick(state, now_us);
    if (state.phase != Phase::updating && state.phase != Phase::unconfirmed &&
        state.phase != Phase::timed_out) return;
    if (state.dispatched_us < 0 || config_started_us <= state.dispatched_us ||
        config_started_us > now_us || !id || !installed || !variant) return;
    if (std::strcmp(id, state.hardware_id) != 0 || std::strcmp(variant, state.variant) != 0 ||
        !installed[0]) return;
    if (std::strcmp(installed, state.target) == 0)
        state.phase = Phase::updated;
    else
        state.other_version_observed = true;
}

}
