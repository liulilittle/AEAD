


















#        3N negative: a TLS 1.2 session offered to a TLS 1.0 handshake must
#           fall back to a full handshake (version binding of the cache)
set -u
cd "$(dirname "$0")/.." || exit 1
BUILD="${1:-build-deliver}"
DRV="$PWD/$BUILD/tests/cxx/tls12_interop"
[ -x "$DRV" ] || { echo "no driver $DRV"; exit 1; }
openssl version | grep -q 'OpenSSL 3' || echo "warning: not OpenSSL 3"
# Per-run scratch directory.  A fixed /tmp/t1011-extra plus `rm -rf` lets two
# runs (or a re-run after a timeout) delete each other's logs and certificates;
# the symptom is a spurious bind failure or a client that reads a stale session
# file, which looks like a protocol defect (D-118).
WORK=$(mktemp -d /tmp/t1011-extra.XXXXXX)
cd "$WORK" || exit 1
































































































  AEAD_TLS12_LEGACY=$leg AEAD_TLS12_RENEG=1 "$DRV" reneg-server "$port" \
    ec.der ec.scalar "$hex" p256 ec > "renA-$leg.srv.log" 2>&1 &
  spid=$!
  if ! wait_listen_ours "$port" "renA-$leg.srv.log"; then bad "2A $ver server did not listen"; kill $spid 2>/dev/null; continue; fi
  # Wait for the driver to report that it answered request 1 before sending
  # `R`.  A fixed sleep raced: `R` could reach the wire before the client had
  # read the response, so the response then arrived while the client was in
  # RENEGOTIATING and OpenSSL correctly reported fatal unexpected_message.
  # The wait makes the hand-off deterministic without weakening any assertion.
  # A FIFO, not a regular file: `script` opens the schedule before the
  # background writer has produced anything, so a plain file would be at EOF
  # immediately and the client would see EOF before sending anything.
  fifoA="renA-$leg.fifo"
  rm -f "$fifoA"; mkfifo "$fifoA"
  (
    sleep 0.8; printf 'GET / HTTP/1.0\r\n\r\n'
    i=0
    while [ $i -lt 400 ]; do
      grep -q 'PAGE_SENT n=1' "renA-$leg.srv.log" 2>/dev/null && break
      sleep 0.05; i=$((i+1))
    done
    [ $i -ge 400 ] && echo "  warning: 2A $ver never saw PAGE_SENT n=1" >&2
    printf 'R\n'
    i=0
    while [ $i -lt 400 ]; do
      grep -q 'RENEG_DONE n=1' "renA-$leg.srv.log" 2>/dev/null && break
      sleep 0.05; i=$((i+1))
    done
    [ $i -ge 400 ] && echo "  warning: 2A $ver never saw RENEG_DONE n=1" >&2
    printf 'GET / HTTP/1.0\r\n\r\n'
    sleep 1.0; printf 'Q\n'
  ) > "$fifoA" &
  cmds_pid=$!
  run_pty "renA-$leg.cli.log" \
    "openssl s_client -connect 127.0.0.1:$port $opt $s_client_common '$suite:@SECLEVEL=0' -state" \
    "$fifoA"
  crc=$?
  wait $cmds_pid 2>/dev/null
  wait $spid; src=$?
  if [ "$crc" -eq 0 ] && [ "$src" -eq 0 ] \
     && grep -q 'RENEG_SERVER_OK .*renegotiations=1' "renA-$leg.srv.log" \
     && grep -q 'RENEGOTIATING' "renA-$leg.cli.log" \
     && [ "$(grep -ac 'SSL_connect:SSLv3/TLS write client hello' "renA-$leg.cli.log")" -ge 2 ] \
     && ! grep -qa 'fatal\|error in SSLv3/TLS' "renA-$leg.cli.log"; then
    ok "2A $ver client-initiated R renegotiation ($(tail -1 "renA-$leg.srv.log"))"
  else
    bad "2A $ver (srv: $(tail -1 "renA-$leg.srv.log"); cli: $(grep -a 'alert\|error' "renA-$leg.cli.log" | tail -1))"
  fi
done

# ---- 2B: our server HelloRequest -> openssl s_client (server-initiated) --
  AEAD_TLS12_LEGACY=$leg AEAD_TLS12_RENEG=1 AEAD_TLS12_SRV_INIT=1 \
    "$DRV" reneg-server "$port" ec.der ec.scalar "$hex" p256 ec \
  leg=${r%%:*}; r=${r#*:}; hex=${r%%:*}; suite=${r##*:}
  port=$((port + 1))
  if ! wait_listen_ours "$port" "renB-$leg.srv.log"; then bad "2B $ver server did not listen"; kill $spid 2>/dev/null; continue; fi
  AEAD_TLS12_LEGACY=$leg AEAD_TLS12_RENEG=1 AEAD_TLS12_SRV_INIT=1 \
    "$DRV" reneg-server "$port" ec.der ec.scalar "$hex" p256 ec \
    > "renB-$leg.srv.log" 2>&1 &
    sleep 0.8; printf 'GET / HTTP/1.0\r\n\r\n'
  if ! wait_listen_ours "$port" "renB-$leg.srv.log"; then bad "2B $ver server did not listen"; kill $spid 2>/dev/null; continue; fi
    while [ $i -lt 400 ]; do
      grep -q 'PAGE_SENT n=1' "renB-$leg.srv.log" 2>/dev/null && break
      sleep 0.05; i=$((i+1))
    sleep 0.8; printf 'GET / HTTP/1.0\r\n\r\n'
    [ $i -ge 400 ] && echo "  warning: 2B $ver never saw PAGE_SENT n=1" >&2
    while [ $i -lt 400 ]; do
      grep -q 'PAGE_SENT n=1' "renB-$leg.srv.log" 2>/dev/null && break
      grep -q 'RENEG_DONE n=1' "renB-$leg.srv.log" 2>/dev/null && break
      sleep 0.05; i=$((i+1))
    done
    [ $i -ge 400 ] && echo "  warning: 2B $ver never saw RENEG_DONE n=1" >&2
    printf 'GET / HTTP/1.0\r\n\r\n'
    sleep 1.0; printf 'Q\n'
  ) > "$fifoB" &
  cmds_pid=$!
  run_pty "renB-$leg.cli.log" \
    "openssl s_client -connect 127.0.0.1:$port $opt $s_client_common '$suite:@SECLEVEL=0' -state" \
    "$fifoB"
  crc=$?
  wait $cmds_pid 2>/dev/null
  wait $spid; src=$?
  if [ "$crc" -eq 0 ] && [ "$src" -eq 0 ] \
     && grep -q 'RENEG_SERVER_OK .*renegotiations=1' "renB-$leg.srv.log" \
     && grep -qa 'read hello request' "renB-$leg.cli.log" \
     && [ "$(grep -ac 'SSL_connect:SSLv3/TLS write client hello' "renB-$leg.cli.log")" -ge 2 ] \
     && ! grep -qa 'fatal' "renB-$leg.cli.log"; then
    ok "2B $ver server-initiated HelloRequest renegotiation ($(tail -1 "renB-$leg.srv.log"))"
  else
    bad "2B $ver (srv: $(tail -1 "renB-$leg.srv.log"); cli: $(grep -a 'alert\|error' "renB-$leg.cli.log" | tail -1))"
  fi
done
    ok "2B $ver server-initiated HelloRequest renegotiation ($(tail -1 "renB-$leg.srv.log"))"
# ---- 2C: openssl s_server `r` -> our client (server-initiated) -----------
    bad "2B $ver (srv: $(tail -1 "renB-$leg.srv.log"); cli: $(grep -a 'alert\|error' "renB-$leg.cli.log" | tail -1))"
  ver=${spec%%:*}; r=${spec#*:}; opt=${r%%:*}; r=${r#*:}
done

# ---- 2C: openssl s_server `r` -> our client (server-initiated) -----------
for spec in "$v10_spec" "$v11_spec"; do
  ver=${spec%%:*}; r=${spec#*:}; opt=${r%%:*}; r=${r#*:}
  leg=${r%%:*}; r=${r#*:}; hex=${r%%:*}; suite=${r##*:}
  port=$((port + 1))
  fifo="renC-$leg.fifo"
  rm -f "$fifo"; mkfifo "$fifo"
  ( openssl s_server -accept "$port" "$opt" -cert ec.pem -key ec.key -state \
      -cipher "$suite:@SECLEVEL=0" < "$fifo" ) > "renC-$leg.srv.log" 2>&1 &
  spid=$!
  exec 9>"$fifo"
  if ! wait_port "$port"; then bad "2C $ver server did not listen"; exec 9>&-; kill $spid 2>/dev/null; continue; fi
  AEAD_TLS12_LEGACY=$leg AEAD_TLS12_RENEG=1 timeout 25 \
    "$DRV" reneg-client 127.0.0.1 "$port" "$hex" p256 \
    > "renC-$leg.cli.log" 2>&1 &
  cpid=$!
  sleep 1.5
  printf 'r\n' >&9
  wait $cpid; crc=$?
  exec 9>&-
  sleep 1.0
  kill $spid 2>/dev/null; wait $spid 2>/dev/null
  if [ "$crc" -eq 0 ] && grep -q 'reneg=1' "renC-$leg.cli.log" \
     && grep -qa 'write hello request' "renC-$leg.srv.log" \
     && [ "$(grep -ac 'SSL_accept:SSLv3/TLS read client hello' "renC-$leg.srv.log")" -ge 2 ]; then
    ok "2C $ver our client answered s_server HelloRequest ($(grep -o 'reneg=[0-9]*' "renC-$leg.cli.log" | head -1))"
  else
    bad "2C $ver (rc=$crc: $(tail -1 "renC-$leg.cli.log"))"
  fi
done

echo
echo "=== 3. session-id resumption (RFC 2246 s.7.3) ==="
# ---- 3A: openssl s_client -sess_out/-sess_in -> our server ---------------
