CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -pedantic -Iinclude -pthread
LDFLAGS := -pthread

BUILD_DIR := build
TARGET := $(BUILD_DIR)/oslab
SRC := $(wildcard src/*.c)
OBJ := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SRC))

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) $(LDFLAGS) -o $@

$(BUILD_DIR)/%.o: src/%.c include/oslab.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) fs.img
