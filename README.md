# Parallel HTTP/1.1 Server

A standards-compliant HTTP/1.1 server written from scratch in C — no third-party libraries.

## Features

- **GET** and **PUT** request handling with correct 200/201/403/404/500/501 status codes
- Full HTTP/1.1 request parsing including headers, `Content-Length`, and `Request-Id`
- Atomic audit logging to stderr in CSV format: `METHOD,URI,STATUS,REQUEST-ID`
- Graceful handling of malformed and adversarial input (truncated headers, bad content-length, etc.)
- Multithreaded architecture with a configurable worker thread pool (`-p` flag)
- Memory-safe: no leaks, no descriptor leaks verified under Valgrind

## Build

```bash
make
```

Requires GCC and a POSIX-compatible system (Linux/macOS).

## Usage

```bash
./httpserver [-p threads] <port>
```

| Argument | Description |
|---|---|
| `<port>` | Port to listen on (1–65535) |
| `-p threads` | Number of worker threads (default: 1) |

**Examples:**

```bash
./httpserver 8080              # single-threaded on port 8080
./httpserver -p 4 8080         # 4 worker threads on port 8080
```

Then in another terminal:

```bash
# Upload a file
curl -X PUT http://localhost:8080/hello.txt -d "Hello, world!"

# Download it back
curl http://localhost:8080/hello.txt
```

## Architecture

| File | Responsibility |
|---|---|
| `httpserver.c` | Entry point, socket setup, accept loop, thread pool |
| `request.c/h` | HTTP request parsing state machine |
| `response.c/h` | Response construction and serialization |
| `handler.c/h` | GET/PUT business logic |
| `audit.c/h` | CSV audit log writer |
| `common.h` | Shared constants and limits |

## Design Highlights

- **Request parsing** reads incrementally and handles partial reads across the header/body boundary
- **Transfer semantics** use `O_CREAT | O_TRUNC` on PUT to ensure atomicity within a single operation
- **Thread pool** uses a bounded circular queue (1024 slots) with a mutex and two condition variables (`not_empty`, `not_full`) — workers block when idle, the accept loop blocks when the queue is full
- **SIGPIPE** is ignored so a dropped client connection does not kill the server process

## Tech Stack

C99 · POSIX Sockets · pthreads · Makefile
