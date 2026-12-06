CC ?= gcc
# CFLAGS and LDFLAGS are for the user (make CFLAGS="-O0 -g"). Required flags
# live in ALL_CFLAGS so that overriding CFLAGS does not drop them.
CFLAGS ?= -O2
LDFLAGS ?=
ALL_CFLAGS := -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -pedantic -Isrc $(CFLAGS)
ALL_LDFLAGS := $(LDFLAGS)
LIBS := -lpthread

# SANITIZE=1 builds everything with AddressSanitizer and UBSan.
ifeq ($(SANITIZE),1)
ALL_CFLAGS += -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
ALL_LDFLAGS += -fsanitize=address,undefined
endif

BUILD_DIR := build
TARGET := tcp_server
LIB_SRCS := src/server.c src/socket_ops.c src/epoll_handler.c src/connection.c
LIB_OBJS := $(LIB_SRCS:src/%.c=$(BUILD_DIR)/%.o)
MAIN_OBJ := $(BUILD_DIR)/main.o
TEST_SRCS := $(wildcard tests/test_*.c)
TEST_BINS := $(TEST_SRCS:tests/%.c=$(BUILD_DIR)/%)
INTEGRATION_CLIENT := $(BUILD_DIR)/integration_client
EXAMPLE_CLIENT := $(BUILD_DIR)/client
FORMAT_FILES := $(wildcard src/*.c src/*.h tests/*.c examples/*.c)
PORT ?= 8080

.PHONY: all build client test test-one integration-test check format format-check lint docker-check \
	sanitize valgrind coverage run clean help

all: build

build: $(TARGET)

client: $(EXAMPLE_CLIENT)

$(TARGET): $(MAIN_OBJ) $(LIB_OBJS)
	$(CC) $(ALL_CFLAGS) -o $@ $^ $(ALL_LDFLAGS) $(LIBS)

$(BUILD_DIR)/%.o: src/%.c $(wildcard src/*.h)
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -c -o $@ $<

$(BUILD_DIR)/test_%: tests/test_%.c $(LIB_OBJS)
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -o $@ $< $(LIB_OBJS) $(ALL_LDFLAGS) $(LIBS)

$(INTEGRATION_CLIENT): tests/integration_client.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -o $@ $< $(ALL_LDFLAGS) $(LIBS)

$(EXAMPLE_CLIENT): examples/client.c
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -o $@ $< $(ALL_LDFLAGS)

# Run every unit test.
test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do echo "== $$t"; ./$$t; done
	@echo "All unit tests passed."

# Run one unit test: make test-one T=connection
test-one: $(BUILD_DIR)/test_$(T)
	./$(BUILD_DIR)/test_$(T)

# Start the server, check echoes from concurrent clients, stop it with SIGINT.
integration-test: $(TARGET) $(INTEGRATION_CLIENT)
	./tests/integration.sh ./$(TARGET) ./$(INTEGRATION_CLIENT)

check: format-check lint test integration-test

format:
	clang-format -i $(FORMAT_FILES)

format-check:
	clang-format --dry-run --Werror $(FORMAT_FILES)

lint:
	cppcheck --enable=warning,performance,portability --error-exitcode=1 --inline-suppr \
		--suppress=missingIncludeSystem -D__linux__ -D_POSIX_C_SOURCE=200809L -Isrc \
		src tests examples

sanitize:
	$(MAKE) clean
	$(MAKE) SANITIZE=1 test integration-test

valgrind: $(TEST_BINS) $(TARGET) $(INTEGRATION_CLIENT)
	@set -e; for t in $(TEST_BINS); do \
		valgrind --leak-check=full --errors-for-leak-kinds=definite --error-exitcode=1 -q ./$$t; \
	done
	./tests/integration.sh ./$(TARGET) ./$(INTEGRATION_CLIENT) \
		valgrind --leak-check=full --errors-for-leak-kinds=definite --error-exitcode=1 -q

coverage:
	$(MAKE) clean
	$(MAKE) CFLAGS="-O0 -g --coverage" LDFLAGS="--coverage" test integration-test
	gcov -o $(BUILD_DIR) $(LIB_SRCS)

run: $(TARGET)
	./$(TARGET) $(PORT)

clean:
	rm -rf $(BUILD_DIR) $(TARGET) *.gcov

# Run `make check` and `make sanitize` inside the Dockerfile's environment
# (Linux, same tools as CI). SYS_PTRACE lets LeakSanitizer run in a container.
DOCKER_IMAGE := ifs-tcp_server-dev
docker-check:
	docker build -t $(DOCKER_IMAGE) .
	docker run --rm --cap-add=SYS_PTRACE -u "$$(id -u):$$(id -g)" -v "$(CURDIR)":/work \
		$(DOCKER_IMAGE) sh -c 'make check && make sanitize'

help:
	@echo "build             Build ./tcp_server"
	@echo "run [PORT=8080]   Build and start the server"
	@echo "client            Build the example client (build/client)"
	@echo "test              Build and run all unit tests"
	@echo "test-one T=name   Run tests/test_<name>.c only"
	@echo "integration-test  Run the server against concurrent echo clients"
	@echo "check             format-check + lint + test + integration-test"
	@echo "sanitize          Run tests under ASan and UBSan"
	@echo "valgrind          Run tests and the server under valgrind"
	@echo "docker-check      Run check and sanitize in the Dockerfile's image"
	@echo "coverage          Build with --coverage, run tests, write .gcov files"
