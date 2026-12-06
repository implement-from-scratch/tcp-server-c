#!/bin/sh
# Start the server, run the integration client against it, then stop the
# server with SIGINT and require a clean exit.
#
# Usage: tests/integration.sh <server> <client> [wrapper...]
# A wrapper (for example "valgrind --error-exitcode=1") runs the server.
set -u

SERVER=$1
CLIENT=$2
shift 2

LOG=$(mktemp)
SERVER_PID=""
cleanup() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2> /dev/null
        wait "$SERVER_PID" 2> /dev/null
    fi
    rm -f "$LOG"
}
trap cleanup EXIT

# Try a few random ports in case one is already in use.
attempt=0
while [ $attempt -lt 5 ]; do
    attempt=$((attempt + 1))
    PORT=$(( (($$ + attempt * 7919) % 20000) + 20000 ))
    : > "$LOG"
    "$@" "$SERVER" "$PORT" > "$LOG" 2>&1 &
    SERVER_PID=$!

    # Wait up to 20 seconds (valgrind starts slowly) for the listening line.
    i=0
    while [ $i -lt 200 ]; do
        if grep -q "Server listening" "$LOG"; then
            break
        fi
        if ! kill -0 "$SERVER_PID" 2> /dev/null; then
            break
        fi
        sleep 0.1
        i=$((i + 1))
    done

    if grep -q "Server listening" "$LOG"; then
        break
    fi
    # Not listening after the wait: stop it (it may still be running) and retry.
    kill "$SERVER_PID" 2> /dev/null
    wait "$SERVER_PID" 2> /dev/null
    SERVER_PID=""
done

if [ -z "$SERVER_PID" ]; then
    echo "FAIL: server did not start"
    cat "$LOG"
    exit 1
fi
echo "Server started on port $PORT"

"$CLIENT" "$PORT"
client_status=$?

kill -INT "$SERVER_PID"
wait "$SERVER_PID"
server_status=$?
SERVER_PID=""

if [ $server_status -ne 0 ]; then
    echo "FAIL: server exited with status $server_status after SIGINT"
    cat "$LOG"
    exit 1
fi
if ! grep -q "Server shutting down" "$LOG"; then
    echo "FAIL: server did not report a clean shutdown"
    cat "$LOG"
    exit 1
fi
echo "Server shut down cleanly"

if [ $client_status -ne 0 ]; then
    echo "Server log:"
    cat "$LOG"
fi
exit $client_status
