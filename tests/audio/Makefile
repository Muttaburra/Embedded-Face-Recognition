CROSS_COMPILER ?= arm-rockchip830-linux-uclibcgnueabihf-
CXX := $(CROSS_COMPILER)g++

TARGET := test
BUILD_DIR := build

SRCS := \
	src/main.c \
	src/audio/madplayer.cpp
OBJS := \
	$(patsubst src/%.c,$(BUILD_DIR)/%.o,$(filter %.c,$(SRCS))) \
	$(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(filter %.cpp,$(SRCS)))
DEPS := $(OBJS:.o=.d)

CPPFLAGS += -Isrc
CXXFLAGS += -O2 -g -std=c++11 -Wall -Wextra

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@

$(BUILD_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CXX) -x c++ $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

install: $(TARGET)
	@mkdir -p install/bin
	cp $(TARGET) install/bin/
	@echo "Supply your own MP3 on the board"

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

-include $(DEPS)
