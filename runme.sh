#!/bin/bash

echo "=============================="
echo " Compiling Game Server"
echo "=============================="

gcc -Wall -Wextra -std=c11 gameServer.c -o server

if [ $? -ne 0 ]; then
    echo "Compilation failed"
    exit 1
fi

PORT=5555
SEED=42
PLAYERS=5

echo ""
echo "=============================="
echo " Starting Server"
echo "=============================="
echo "Port: $PORT"
echo "Seed: $SEED"
echo "Max Players: $PLAYERS"
echo ""

./server $PORT $SEED $PLAYERS &
SERVER_PID=$!

sleep 1

echo ""
echo "=============================="
echo " Launching Automated Clients"
echo "=============================="

# Client 1
(
  sleep 2
  printf "10\n20\n30\n" | nc localhost $PORT
) &

# Client 2
(
  sleep 2
  printf "5\n15\n25\n" | nc localhost $PORT
) &

# Client 3
(
  sleep 2
  printf "100\n50\n1\n" | nc localhost $PORT
) &

echo ""
echo "=============================="
echo " Server is running..."
echo " Press CTRL+C to stop"
echo "=============================="

wait $SERVER_PID