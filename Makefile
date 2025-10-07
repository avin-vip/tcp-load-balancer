CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L -pthread -O2 -Isrc
LDFLAGS = -pthread

SRC_DIR = src

all: backend_server load_balancer

backend_server: $(SRC_DIR)/backend_server.o $(SRC_DIR)/utils.o
	$(CC) $(CFLAGS) -o backend_server $(SRC_DIR)/backend_server.o $(SRC_DIR)/utils.o $(LDFLAGS)

load_balancer: $(SRC_DIR)/load_balancer.o $(SRC_DIR)/utils.o
	$(CC) $(CFLAGS) -o load_balancer $(SRC_DIR)/load_balancer.o $(SRC_DIR)/utils.o $(LDFLAGS)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c $(SRC_DIR)/common.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f backend_server load_balancer $(SRC_DIR)/*.o *.log

test: all
	@chmod +x scripts/test.sh
	@./scripts/test.sh

start: all
	@chmod +x scripts/start_all.sh
	@./scripts/start_all.sh

stop:
	@chmod +x scripts/stop_all.sh
	@./scripts/stop_all.sh

.PHONY: all clean test start stop
