#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
D=build/async-usability/examples/async
echo "=== async_echo_server (background) ==="
timeout 8 "$D/async_echo_server" > /tmp/srv.log 2>&1 &
SRV=$!
sleep 2
echo "=== async_echo_client ==="
timeout 8 "$D/async_echo_client" > /tmp/cli.log 2>&1
echo "client rc=$?"
sleep 1
kill $SRV 2>/dev/null
wait $SRV 2>/dev/null
echo "=== client log ==="
cat /tmp/cli.log
echo "=== server log ==="
cat /tmp/srv.log

