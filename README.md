# Biceps v2 — BEUIP Messaging Shell

**Polytech Sorbonne — OS User TP**

---

## Project structure

```
.
├── biceps.c       Shell (Biceps v2): readline REPL + built-in commands
├── gescom.c/.h    Command-manager library (internal/external dispatch)
├── creme.c/.h     Network library: BEUIP datagram helpers
├── servbeuip.c    BEUIP protocol server (background child process)
└── Makefile
```

### Dependency rule
`creme` is **independent of `biceps`**: it only knows about BEUIP
datagrams. `biceps` may evolve without touching `creme`, and `creme`
may be reused by any other client (e.g. `triceps` LOL good joke).

---

## Build

```bash
make              # produces ./biceps and ./servbeuip
make biceps-trace # enable TRACE printf blocks in biceps
make servbeuip-trace
make clean
```

Compilation flags: `-Wall -Werror` (no warnings allowed).

---

## Usage

```
$ ./biceps
user@host$ beuip start mhido      # launch servbeuip in background
user@host$ mess list               # print known peers
user@host$ mess simo Hello          # private message to peer "simo"
user@host$ mess all Hi everyone    # broadcast to all peers
user@host$ beuip stop              # send SIGTERM → server broadcasts '0' and exits
user@host$ exit                    # save history and quit
```

---

## BEUIP protocol summary

| Code | Direction            | Meaning                              | Restricted to 127.0.0.1 |
|------|----------------------|--------------------------------------|--------------------------|
| `1`  | broadcast (LAN)      | Announce presence (pseudo)           | No                       |
| `2`  | unicast (AR)         | Acknowledge presence (pseudo)        | No                       |
| `3`  | client → server      | List all known peers                 | **Yes**                  |
| `4`  | client → server      | Send private message to a pseudo     | **Yes**                  |
| `5`  | client → server      | Broadcast message to all peers       | **Yes**                  |
| `9`  | server → remote peer | Deliver a message                    | No                       |
| `0`  | broadcast (LAN)      | Announce departure                   | No                       |

Broadcast target: **192.168.88.255** (network TPOSUSER).  
UDP port: **9998**.

### Message payload layout

- Codes `1`, `2`, `9`: `payload = <pseudo or message text>`
- Code `4`: `payload = <dest_pseudo>\0<message_text>`
- Codes `3`, `5`: `payload = <message text>` (code `3` ignores payload)

---

## Security

Commands `3`, `4`, and `5` are only processed when the source IP
is `127.0.0.1` (loopback) or the server's own LAN IP. Any datagram
with those codes from a remote address is silently discarded.

---

## Design constraints (professor requirements)

- Every function is **< 20 lines**.
- Compiles clean with `-Wall -Werror` (zero warnings).
- `creme` evolves independently of `biceps`.
- Clear, explicit names throughout.
- `beuip start` uses `fork`/`execl`; `beuip stop` uses `kill`/`SIGTERM`.
