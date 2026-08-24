#!/bin/sh

set -eu

: "${IDF_PATH:?IDF_PATH is required}"
: "${IDF_PYTHON_ENV_PATH:?IDF_PYTHON_ENV_PATH is required}"

native_path=${NATIVE_PATH:-/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin}
host_python="$native_path"
host_python=${host_python%%:*}/python3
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
            # This short-lived value is useful only to interactive export.sh.
            ;;
        [A-Z_][A-Z0-9_]*)
            export "$name=$value"
            ;;
    esac
done <<EOF
$environment
EOF

exec "$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" "$@"
