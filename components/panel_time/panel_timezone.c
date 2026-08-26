#include "panel_time.h"

typedef struct {
    const char *label;
    const char *posix;
} timezone_definition_t;

// Newlib consumes POSIX TZ rules rather than the IANA zoneinfo database.
// These rules include the current daylight-saving transitions for each named
// region. They are deliberately bounded presets, not a claim to cover every
// historical or future political timezone change.
static const timezone_definition_t TIMEZONES[PANEL_TIMEZONE_COUNT] = {
    [PANEL_TIMEZONE_UTC] = {"UTC", "UTC0"},
    [PANEL_TIMEZONE_BUCHAREST] = {
        "Europe / Bucharest", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    [PANEL_TIMEZONE_LONDON] = {
        "Europe / London", "GMT0BST,M3.5.0/1,M10.5.0"},
    [PANEL_TIMEZONE_BERLIN] = {
        "Europe / Berlin", "CET-1CEST,M3.5.0/2,M10.5.0/3"},
    [PANEL_TIMEZONE_NEW_YORK] = {
        "America / New York", "EST5EDT,M3.2.0/2,M11.1.0/2"},
    [PANEL_TIMEZONE_LOS_ANGELES] = {
        "America / Los Angeles", "PST8PDT,M3.2.0/2,M11.1.0/2"},
};

bool panel_timezone_valid(panel_timezone_t timezone)
{
    return (unsigned)timezone < (unsigned)PANEL_TIMEZONE_COUNT;
}

const char *panel_timezone_label(panel_timezone_t timezone)
{
    return panel_timezone_valid(timezone) ? TIMEZONES[timezone].label : NULL;
}

const char *panel_timezone_posix(panel_timezone_t timezone)
{
    return panel_timezone_valid(timezone) ? TIMEZONES[timezone].posix : NULL;
}
