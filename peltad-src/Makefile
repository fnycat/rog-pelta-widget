CC := gcc
CFLAGS := -Wall -Wextra -MMD -MP -O3
LDLIBS := $(shell pkg-config --libs hidapi-hidraw)

BUILD = ./build
INCLUDE_DIR = ./include
SRC_DIR = ./src
TARGET = peltad

SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD)/%.o, $(SRCS))

$(BUILD)/%.o: $(SRC_DIR)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS) | $(BUILD)
	$(CC) -o $(TARGET) $(OBJS) $(LDLIBS)

build:
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
	rm -r ./$(TARGET)

-include $(OBJS:.o=.d)

.PHONY: clean