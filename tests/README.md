# Tests

- `test_*.c`: unit tests. Each file is a standalone program that links against
  the server objects (everything in `src/` except `main.c`) and uses `assert`.
  Sockets bind to port 0, so tests never collide with a running server.
- `integration_client.c` and `integration.sh`: the script starts `tcp_server`
  on a free port, runs the client (24 concurrent connections, messages from
  1 byte to 256 KiB, half of them closing their write side early), checks
  that every echo matches, then stops the server with SIGINT and requires a
  clean exit.

```bash
make test                   # all unit tests
make test-one T=connection  # only tests/test_connection.c
make integration-test       # server plus integration client
make sanitize               # everything under ASan and UBSan
make valgrind               # unit tests and the server under valgrind
```
