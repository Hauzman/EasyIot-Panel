#include "panel_updates.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>

#include "cJSON.h"
#include "easyiot_protocol.h"

typedef struct {
    uint32_t part[4];
} version_t;

static bool read_number(const char **cursor, uint32_t *value)
{
    const char *text = *cursor;
    if (*text < '0' || *text > '9') return false;
    uint32_t number = 0;
    do {
        const unsigned digit = (unsigned)(*text++ - '0');
        if (number > (UINT32_MAX - digit) / 10) return false;
        number = number * 10 + digit;
    } while (*text >= '0' && *text <= '9');
    *cursor = text;
    *value = number;
    return true;
}

static bool read_version(const char **cursor, version_t *version, bool build)
{
    const char *text = *cursor;
    if (*text == 'v') ++text;
    if (!read_number(&text, &version->part[0]) || *text++ != '.' ||
        !read_number(&text, &version->part[1]) || *text++ != '.' ||
        !read_number(&text, &version->part[2]))
        return false;
    if (build &&
        (*text++ != '+' || !read_number(&text, &version->part[3])))
        return false;
    *cursor = text;
    return true;
}

static panel_update_state_t compare_versions(version_t available,
                                            version_t installed)
{
    for (size_t i = 0; i < 4; ++i) {
        if (available.part[i] > installed.part[i]) return PANEL_UPDATE_NEWER;
        if (available.part[i] < installed.part[i]) return PANEL_UPDATE_AHEAD;
    }
    return PANEL_UPDATE_CURRENT;
}


bool panel_update_is_newer(const char *candidate, const char *installed)
{
    version_t a = {0}, b = {0};
    return candidate && installed && read_version(&candidate, &a, true) &&
           !*candidate && read_version(&installed, &b, true) && !*installed &&
           compare_versions(a, b) == PANEL_UPDATE_NEWER;
}

static bool read_board_version(const char *text, version_t *version)
{
    if (!text) return false;
    for (size_t i = 0; i < 4; ++i) {
        if (!read_number(&text, &version->part[i])) return false;
        if (!*text) return i >= 1;
        if (*text++ != '.') return false;
    }
    return false;
}

bool panel_board_version_valid(const char *version)
{
    version_t parsed = {0};
    return read_board_version(version, &parsed);
}

bool panel_board_release_newer(const char *candidate, const char *installed)
{
    version_t a = {0}, b = {0};
    return read_board_version(candidate, &a) && read_board_version(installed, &b) &&
           compare_versions(a, b) == PANEL_UPDATE_NEWER;
}

bool panel_board_release_parse(const char *body, size_t length,
                               char latest[PANEL_UPDATE_VERSION_SIZE])
{
    latest[0] = 0;
    while (length && isspace((unsigned char)*body)) { ++body; --length; }
    while (length && isspace((unsigned char)body[length - 1])) --length;
    if (!length || length >= PANEL_UPDATE_VERSION_SIZE || memchr(body, 0, length))
        return false;
    char value[PANEL_UPDATE_VERSION_SIZE];
    memcpy(value, body, length);
    value[length] = 0;
    if (!panel_board_version_valid(value)) return false;
    memcpy(latest, value, length + 1);
    return true;
}

static const char asset_prefix[] = "ONOFRE_EASYIOT_PANEL_";

static size_t read_asset_version(const char *name, version_t tag,
                                 version_t *version)
{
    if (strncmp(name, asset_prefix, sizeof(asset_prefix) - 1) != 0) return 0;
    const char *start = name + sizeof(asset_prefix) - 1;
    const char *suffix = start;
    if (!read_version(&suffix, version, true) ||
        suffix - start >= PANEL_UPDATE_VERSION_SIZE ||
        memcmp(tag.part, version->part, 3 * sizeof(tag.part[0])) != 0)
        return 0;

    // The published USB image name carries the build revision.
    if (strlen(suffix) != 15 || suffix[0] != '_' || suffix[5] != '-' ||
        suffix[8] != '-' || strcmp(suffix + 11, ".bin") != 0)
        return 0;
    for (size_t i = 1; i < 11; ++i)
        if (i != 5 && i != 8 && (suffix[i] < '0' || suffix[i] > '9'))
            return 0;
    return (size_t)(suffix - start);
}

static panel_update_result_t parse_release(const cJSON *release,
                                           version_t installed)
{
    panel_update_result_t result = { .state = PANEL_UPDATE_INVALID_RELEASE };
    const char *tag_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(release, "tag_name"));
    const cJSON *draft = cJSON_GetObjectItemCaseSensitive(release, "draft");
    const cJSON *preview =
        cJSON_GetObjectItemCaseSensitive(release, "prerelease");
    const cJSON *assets = cJSON_GetObjectItemCaseSensitive(release, "assets");
    version_t tag = {0};
    if (!tag_text || !read_version(&tag_text, &tag, false) || *tag_text ||
        !cJSON_IsFalse(draft) || !cJSON_IsBool(preview) ||
        !cJSON_IsArray(assets))
        return result;

    const cJSON *asset;
    char ota_version[PANEL_UPDATE_VERSION_SIZE] = {0};
    cJSON_ArrayForEach(asset, assets) {
        const char *name = cJSON_GetStringValue(
            cJSON_GetObjectItemCaseSensitive(asset, "name"));
        const char *state = cJSON_GetStringValue(
            cJSON_GetObjectItemCaseSensitive(asset, "state"));
        if (!name || !state || strcmp(state, "uploaded") != 0) continue;
        version_t available = {0};
        const char prefix[] = "EasyIot-Panel_";
        if (strncmp(name, prefix, sizeof(prefix) - 1) == 0) {
            const char *start = name + sizeof(prefix) - 1;
            const char *end = start;
            if (!read_version(&end, &available, true) || strcmp(end, ".ota") != 0)
                continue;
            const char *url = cJSON_GetStringValue(
                cJSON_GetObjectItemCaseSensitive(asset, "browser_download_url"));
            if (*ota_version || (size_t)(end - start) >= sizeof(ota_version) ||
                memcmp(tag.part, available.part, 3 * sizeof(tag.part[0])) ||
                !url || strncmp(url, "https://", 8) || strlen(url) >= sizeof(result.asset_url))
                return (panel_update_result_t){ .state = PANEL_UPDATE_INVALID_RELEASE };
            memcpy(ota_version, start, end - start);
            strcpy(result.asset_url, url);
            continue;
        }
        const size_t length = read_asset_version(name, tag, &available);
        if (!length) continue;
        if (result.version[0])
            return (panel_update_result_t){ .state = PANEL_UPDATE_INVALID_RELEASE };
        memcpy(result.version, name + sizeof(asset_prefix) - 1, length);
        result.state = compare_versions(available, installed);
        result.preview = cJSON_IsTrue(preview);
    }
    if (*ota_version) {
        if (result.version[0] && strcmp(result.version, ota_version))
            return (panel_update_result_t){ .state = PANEL_UPDATE_INVALID_RELEASE };
        strcpy(result.version, ota_version);
        const char *cursor = ota_version;
        version_t available;
        read_version(&cursor, &available, true);
        result.state = compare_versions(available, installed);
        result.preview = cJSON_IsTrue(preview);
    }
    return result;
}

panel_update_result_t panel_update_parse_release(
    const char *response, size_t length, const char *installed)
{
    panel_update_result_t result = { .state = PANEL_UPDATE_INVALID_RELEASE };
    version_t current = {0};
    if (!response || !length || length > PANEL_UPDATE_MAX_RESPONSE ||
        memchr(response, '\0', length) ||
        easyiot_json_check_nesting(response, length) != EASYIOT_PARSE_OK ||
        !installed || !read_version(&installed, &current, true) || *installed)
        return result;

    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(response, length, &end, false);
    if (cJSON_IsArray(root)) {
        while (end < response + length && isspace((unsigned char)*end)) ++end;
        if (end == response + length) {
            const cJSON *release = cJSON_GetArrayItem(root, 0);
            if (!release)
                result.state = PANEL_UPDATE_NO_RELEASE;
            else if (!cJSON_GetArrayItem(root, 1))
                result = parse_release(release, current);
        }
    }
    cJSON_Delete(root);
    return result;
}
