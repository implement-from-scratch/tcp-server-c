#!/bin/bash

HOST="${1:-localhost}"
PORT="${2:-8080}"
NUM_CLIENTS=100
MSG="StressTestMessage"

echo "Starting stress test on $HOST:$PORT with $NUM_CLIENTS clients..."

# Function to spawn a client
spawn_client() {
    # Send message, wait 1s, expect echo
    # Using nc (netcat) for simplicity in script
    echo "$MSG" | nc -q 1 $HOST $PORT > /dev/null
}

for i in $(seq 1 $NUM_CLIENTS); do
    spawn_client &
done

wait
echo "Stress test completed."
