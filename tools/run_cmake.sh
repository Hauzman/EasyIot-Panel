#!/bin/sh

# CMake Tools invokes CMake directly instead of through idf.py. Load the same
# pinned ESP-IDF environment used by tools/run_idf.sh before delegating to the
# native CMake executable.
set -eu

project_dir=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
local_config="$project_dir/panel.local.mk"

read_local_value() {
    key=$1
    if [ -f "$local_config" ]; then
        sed -n "s/^${key}[[:space:]]*:=[[:space:]]*//p" "$local_config" | tail -n 1
    fi
}

if [ -z "${IDF_PATH:-}" ]; then
    IDF_PATH=$(read_local_value IDF_PATH)
fi
if [ -z "${IDF_PYTHON_ENV_PATH:-}" ]; then
    IDF_PYTHON_ENV_PATH=$(read_local_value IDF_PYTHON_ENV_PATH)
fi

: "${IDF_PATH:?Set IDF_PATH in panel.local.mk}"
: "${IDF_PYTHON_ENV_PATH:?Set IDF_PYTHON_ENV_PATH in panel.local.mk}"

native_path=${NATIVE_PATH:-/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin}
host_python=${native_path%%:*}/python3
if [ ! -x "$host_python" ]; then
    printf 'Native host Python not found: %s\n' "$host_python" >&2
    exit 1
fi
if [ ! -x "$IDF_PYTHON_ENV_PATH/bin/python" ]; then
    printf 'ESP-IDF Python environment not found: %s\n' \
        "$IDF_PYTHON_ENV_PATH" >&2
    exit 1
fi

PATH=$native_path
export PATH IDF_PATH IDF_PYTHON_ENV_PATH

environment=$(
    "$host_python" "$IDF_PATH/tools/idf_tools.py" export --format key-value
)
while IFS='=' read -r name value; do
    case "$name" in
        PATH)
            value=${value%:\$PATH}
            PATH="$value:$PATH"
            export PATH
            ;;
        IDF_DEACTIVATE_FILE_PATH)
            ;;
        [A-Z_][A-Z0-9_]*)
            export "$name=$value"
            ;;
    esac
done <<EOF
$environment
EOF

native_cmake=$(command -v cmake)
if [ -z "$native_cmake" ]; then
    printf 'Native CMake was not found in PATH\n' >&2
    exit 1
fi

# CMake Tools requests the file API, which makes CMake 4.x report thousands of
# developer-policy warnings for imported targets created by ESP-IDF 5.1. This
# affects configure output only. Suppress CMake developer warnings there while
# retaining all compiler warnings and fatal configuration errors. Append an
# empty desktop build type so a variant cached by CMake Tools cannot override
# the ESP-IDF sdkconfig. Version/capability probes and build commands must pass
# through byte-for-byte. A successful canonical `--build ... --target all`
# invocation also refreshes the Git-ignored firmware export so VS Code's normal
# CMake Build button produces the same packaged artifacts as `make build`.
case " ${*} " in
    *" -S "*)
        exec "$native_cmake" -Wno-dev "$@" -DCMAKE_BUILD_TYPE:STRING=
        ;;
esac

is_build=false
build_dir=
target=all
expect_build_dir=false
expect_target=false
for argument in "$@"; do
    if [ "$expect_build_dir" = true ]; then
        build_dir=$argument
        expect_build_dir=false
        continue
    fi
    if [ "$expect_target" = true ]; then
        target=$argument
        expect_target=false
        continue
    fi
    case "$argument" in
        --build)
            is_build=true
            expect_build_dir=true
            ;;
        --target)
            expect_target=true
            ;;
        --target=*)
            target=${argument#--target=}
            ;;
    esac
done

"$native_cmake" "$@"

if [ "$is_build" = true ] && [ "$target" = all ] && [ -n "$build_dir" ] &&
   [ -d "$build_dir" ]; then
    canonical_build=$(CDPATH= cd -- "$build_dir" && pwd)
    if [ "$canonical_build" = "$project_dir/build" ]; then
        "$host_python" "$project_dir/tools/export_panel_firmware.py" publish \
            --channel firmware --root "$project_dir" \
            --build-dir "$canonical_build"
    fi
fi
