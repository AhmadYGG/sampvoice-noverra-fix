# sampvoice-noverra-fix

Fixes for running [CyberMor/sampvoice](https://github.com/CyberMor/sampvoice) reliably
inside a Docker/Pterodactyl environment (game panel hosting), where only specific
ports are forwarded through the container's network — SampVoice's default
random-port UDP bind is unreachable from outside in that setup.

Upstream project: https://github.com/CyberMor/sampvoice (MIT License,
`Copyright (c) 2019 Mor`). This repo is a fork/patch set, not a rewrite —
credit and license terms belong to the original author.

## TL;DR — what actually works (use this)

**`portfix/`** — an `LD_PRELOAD` shim, **not a SampVoice recompile**. It intercepts
the libc `bind()` call and forces any UDP socket bound to port `0` ("let the OS
pick") to bind to a fixed port instead (`7778` by default, configurable via the
`PORTFIX_PORT` env var). It does **not** touch SampVoice's or Pawn.RakNet's binary
at all — both keep running as the original, unmodified, already-proven-stable
releases.

This is the version actually deployed in production. It works because it solves
the problem one layer below the fragile plugin code: instead of getting SampVoice's
internal socket-binding logic to pick a specific port (which requires patching
and recompiling the plugin itself), it patches the OS-level `bind()` syscall that
*any* process loaded with `LD_PRELOAD=portfix.so` will use.

### Deploy

```
gcc -m32 -shared -fPIC -o portfix.so portfix/portfix.c -ldl
```

Then wrap your server binary's invocation, e.g. rename `samp03svr` to
`samp03svr_real` and replace `samp03svr` with:

```bash
#!/bin/bash
export PORTFIX_PORT=7778
export LD_PRELOAD="$(dirname "$0")/portfix.so"
exec "$(dirname "$0")/samp03svr_real" "$@"
```

## `server/` — SampVoice source patch attempt (NOT used in production, kept for reference)

This directory is a clone of the `v3.1` tag with two changes:

1. `structs.h`: add missing `#include <cstdio>` (needed to compile cleanly under
   a modern GCC — the upstream tag doesn't compile as-is with GCC 10+).
2. `Network.cpp` / `Header.h` / `main.cpp`: read a `sv_voice_port` key from
   `server.cfg` at plugin load time and bind to that port instead of a random one.

**This approach was abandoned.** Recompiling from the `v3.1` git tag produces a
binary that is **not compatible with Pawn.RakNet** — loading both together
crashes the server silently, immediately after plugin load, with no useful
crash log. This matches a known, pre-existing incompatibility
(see [CyberMor/sampvoice#43](https://github.com/CyberMor/sampvoice/issues/43))
between Pawn.RakNet and the SampVoice 3.1-era codebase.

The official "3.0-alpha" release binary (downloaded straight from GitHub
Releases, unmodified) does **not** have this problem and is confirmed compatible
with Pawn.RakNet 1.6.0. However, its actual source does not match any tag in
this repository — the `v3.0-alpha` git tag contains an older, structurally
different networking implementation (RPC-tunneled over the existing RakNet
game connection, no separate UDP socket at all) that doesn't match the
release binary's observed behavior (`[sv:dbg:network:bind] : voice server
running on port ####` — a log line that only exists in the `v3.1`-era
`Network.cpp`). In short: the exact source used to build the official
"3.0-alpha" release isn't publicly available, so it can't be safely patched
and recompiled — hence the `portfix/` LD_PRELOAD approach instead, which
doesn't require touching SampVoice's source at all.

The `server/` patch is kept here in case it's useful reference for anyone
building from a toolchain/source tree that actually matches the official
release (in which case the two-line `Network.cpp` port-bind change is all
that's needed).

## License

MIT, same as upstream (`Copyright (c) 2019 Mor`). See `LICENSE`.
