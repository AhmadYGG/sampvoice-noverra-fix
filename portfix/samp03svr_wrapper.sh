#!/bin/bash
export PORTFIX_PORT=7778
export LD_PRELOAD="$(dirname "$0")/portfix.so"
exec "$(dirname "$0")/samp03svr_real" "$@"
